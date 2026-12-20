#include "semantic.h"
#include <stdarg.h>
#include <stdio.h>
#include "symtab.h"

static int errors;

static VarType ast_type_to_var_type(AstType type)
{
    return type == AST_TYPE_INT ? TYPE_INT : TYPE_FLOAT;
}

static SemanticType var_type_to_semantic_type(VarType type)
{
    switch (type)
    {
    case TYPE_INT:
        return SEM_INT;
    case TYPE_FLOAT:
        return SEM_FLOAT;
    default:
        return SEM_ERROR;
    }
}

static const char *type_name(SemanticType type)
{
    switch (type)
    {
    case SEM_INT:
        return "int";
    case SEM_FLOAT:
        return "float";
    case SEM_BOOL:
        return "bool";
    case SEM_ERROR:
        return "error";
    }

    return "unknown";
}

static int is_numeric(SemanticType type)
{
    return type == SEM_INT || type == SEM_FLOAT;
}

static int is_assignable(SemanticType target, SemanticType source)
{
    return target == source ||
           (target == SEM_FLOAT && source == SEM_INT);
}

static int evaluate_constant_number(const AstExpr *expr,
                                    long double *value)
{
    long double left;
    long double right;

    if (!expr || !value)
        return 0;

    switch (expr->kind)
    {
    case AST_INT_LITERAL:
        *value = (long double)expr->as.integer;
        return 1;

    case AST_FLOAT_LITERAL:
        *value = (long double)expr->as.floating;
        return 1;

    case AST_UNARY:
        if (!evaluate_constant_number(expr->as.unary.operand,
                                      &left))
        {
            return 0;
        }

        switch (expr->as.unary.op)
        {
        case AST_OP_POS:
            *value = left;
            return 1;

        case AST_OP_NEG:
            *value = -left;
            return 1;

        default:
            return 0;
        }

    case AST_BINARY:
        if (!evaluate_constant_number(expr->as.binary.left,
                                      &left) ||
            !evaluate_constant_number(expr->as.binary.right,
                                      &right))
        {
            return 0;
        }

        switch (expr->as.binary.op)
        {
        case AST_OP_ADD:
            *value = left + right;
            return 1;

        case AST_OP_SUB:
            *value = left - right;
            return 1;

        case AST_OP_MUL:
            *value = left * right;
            return 1;

        case AST_OP_DIV:
            if (right == 0.0L)
                return 0;

            *value = left / right;
            return 1;

        default:
            return 0;
        }

    case AST_VAR_REF:
        return 0;
    }

    return 0;
}

static void report_error(SourceSpan span,
                         const char *format,
                         ...)
{
    va_list args;

    fprintf(stderr,
            "Semantic error at line %d, column %d: ",
            span.first_line,
            span.first_column);

    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);

    fputc('\n', stderr);
    errors++;
}

static SemanticType check_expression(const AstExpr *expr);
static void check_statement(const AstStmt *stmt);
static void check_statement_list(AstStmtList list);
static void check_block(const AstBlock *block);

static SemanticType check_expression(const AstExpr *expr)
{
    SemanticType left;
    SemanticType right;

    if (!expr)
        return SEM_ERROR;

    switch (expr->kind)
    {
    case AST_INT_LITERAL:
        return SEM_INT;

    case AST_FLOAT_LITERAL:
        return SEM_FLOAT;

    case AST_VAR_REF:
    {
        const Symbol *symbol =
            st_get_symbol(expr->as.name);

        if (!symbol)
        {
            report_error(expr->span,
                         "undeclared variable '%s'",
                         expr->as.name);
            return SEM_ERROR;
        }

        return var_type_to_semantic_type(symbol->type);
    }

    case AST_UNARY:
        left =
            check_expression(expr->as.unary.operand);

        if (left == SEM_ERROR)
            return SEM_ERROR;

        if (expr->as.unary.op == AST_OP_NOT)
        {
            if (left != SEM_BOOL)
            {
                report_error(expr->span,
                             "operator '!' requires bool, got %s",
                             type_name(left));
                return SEM_ERROR;
            }

            return SEM_BOOL;
        }

        if (expr->as.unary.op == AST_OP_POS ||
            expr->as.unary.op == AST_OP_NEG)
        {
            if (is_numeric(left))
                return left;

            report_error(expr->span,
                         "unary arithmetic operator requires a number, got %s",
                         type_name(left));
            return SEM_ERROR;
        }

        report_error(expr->span,
                     "unknown unary operator");
        return SEM_ERROR;

    case AST_BINARY:
        left =
            check_expression(expr->as.binary.left);

        right =
            check_expression(expr->as.binary.right);

        if (left == SEM_ERROR ||
            right == SEM_ERROR)
        {
            return SEM_ERROR;
        }

        switch (expr->as.binary.op)
        {
        case AST_OP_ADD:
        case AST_OP_SUB:
        case AST_OP_MUL:
        case AST_OP_DIV:
            if (is_numeric(left) &&
                is_numeric(right))
            {
                return left == SEM_FLOAT ||
                               right == SEM_FLOAT
                           ? SEM_FLOAT
                           : SEM_INT;
            }
            break;

        case AST_OP_MOD:
            if (left == SEM_INT &&
                right == SEM_INT)
            {
                return SEM_INT;
            }

            report_error(expr->span,
                         "operator '%%' requires int operands, got %s and %s",
                         type_name(left),
                         type_name(right));
            return SEM_ERROR;

        case AST_OP_LT:
        case AST_OP_LE:
        case AST_OP_GT:
        case AST_OP_GE:
            if (is_numeric(left) &&
                is_numeric(right))
            {
                return SEM_BOOL;
            }
            break;

        case AST_OP_EQ:
        case AST_OP_NE:
            if (is_numeric(left) &&
                is_numeric(right))
            {
                return SEM_BOOL;
            }
            break;

        case AST_OP_AND:
        case AST_OP_OR:
            if (left == SEM_BOOL &&
                right == SEM_BOOL)
            {
                return SEM_BOOL;
            }

            report_error(expr->span,
                         "logical operator requires bool operands, got %s and %s",
                         type_name(left),
                         type_name(right));
            return SEM_ERROR;

        default:
            report_error(expr->span,
                         "unknown binary operator");
            return SEM_ERROR;
        }

        report_error(expr->span,
                     "operator operands must be numeric, got %s and %s",
                     type_name(left),
                     type_name(right));
        return SEM_ERROR;
    }

    report_error(expr->span,
                 "unknown expression kind");
    return SEM_ERROR;
}

static void check_statement_list(AstStmtList list)
{
    const AstStmt *current = list.first;

    while (current != NULL)
    {
        check_statement(current);
        current = current->next;
    }
}

static void check_block(const AstBlock *block)
{
    if (block)
        check_statement_list(block->statements);
}

static void check_statement(const AstStmt *stmt)
{
    SemanticType value_type;
    SemanticType target_type;
    StStatus status;
    long double constant_value;

    if (!stmt)
        return;

    switch (stmt->kind)
    {
    case AST_DECL:
        value_type =
            check_expression(stmt->as.decl.value);

        target_type =
            var_type_to_semantic_type(
                ast_type_to_var_type(
                    stmt->as.decl.type));

        status =
            st_insert(
                stmt->as.decl.name,
                ast_type_to_var_type(
                    stmt->as.decl.type),
                stmt->span.first_line);

        if (status == ST_DUPLICATE)
        {
            report_error(stmt->span,
                         "duplicate declaration of '%s'",
                         stmt->as.decl.name);
        }
        else if (status == ST_NAME_TOO_LONG)
        {
            report_error(stmt->span,
                         "variable name '%s' is too long",
                         stmt->as.decl.name);
        }
        else if (status == ST_TABLE_FULL)
        {
            report_error(stmt->span,
                         "symbol table is full; cannot declare '%s'",
                         stmt->as.decl.name);
        }

        if (value_type != SEM_ERROR &&
            !is_assignable(target_type,
                           value_type))
        {
            report_error(
                stmt->as.decl.value->span,
                "cannot initialize %s variable '%s' with %s value",
                type_name(target_type),
                stmt->as.decl.name,
                type_name(value_type));
        }
        break;

    case AST_ASSIGN:
    {
        const Symbol *symbol =
            st_get_symbol(
                stmt->as.assign.name);

        if (!symbol)
        {
            report_error(stmt->span,
                         "undeclared variable '%s'",
                         stmt->as.assign.name);
        }

        value_type =
            check_expression(
                stmt->as.assign.value);

        if (symbol &&
            value_type != SEM_ERROR)
        {
            target_type =
                var_type_to_semantic_type(
                    symbol->type);

            if (!is_assignable(target_type,
                               value_type))
            {
                report_error(
                    stmt->as.assign.value->span,
                    "cannot assign %s to %s variable '%s'",
                    type_name(value_type),
                    type_name(target_type),
                    stmt->as.assign.name);
            }
        }
        break;
    }

    case AST_IF:
        value_type =
            check_expression(
                stmt->as.if_stmt.condition);

        if (value_type != SEM_ERROR &&
            value_type != SEM_BOOL)
        {
            report_error(
                stmt->as.if_stmt.condition->span,
                "if condition must be bool, got %s",
                type_name(value_type));
        }

        check_block(
            stmt->as.if_stmt.then_block);

        check_block(
            stmt->as.if_stmt.else_block);
        break;

    case AST_WHILE:
        value_type =
            check_expression(
                stmt->as.while_stmt.condition);

        if (value_type != SEM_ERROR &&
            value_type != SEM_BOOL)
        {
            report_error(
                stmt->as.while_stmt.condition->span,
                "while condition must be bool, got %s",
                type_name(value_type));
        }

        check_block(
            stmt->as.while_stmt.body);
        break;

    case AST_ITEM:
        value_type =
            check_expression(
                stmt->as.item.price);

        if (value_type != SEM_ERROR &&
            !is_numeric(value_type))
        {
            report_error(
                stmt->as.item.price->span,
                "item price must be numeric");
        }
        else if (value_type != SEM_ERROR &&
                 evaluate_constant_number(
                     stmt->as.item.price,
                     &constant_value) &&
                 constant_value < 0.0L)
        {
            report_error(
                stmt->as.item.price->span,
                "item price cannot be negative");
        }

        value_type =
            check_expression(
                stmt->as.item.quantity);

        if (value_type != SEM_ERROR &&
            value_type != SEM_INT)
        {
            report_error(
                stmt->as.item.quantity->span,
                "item quantity must be int");
        }
        else if (value_type == SEM_INT &&
                 evaluate_constant_number(
                     stmt->as.item.quantity,
                     &constant_value) &&
                 constant_value <= 0.0L)
        {
            report_error(
                stmt->as.item.quantity->span,
                "item quantity must be greater than zero");
        }

        value_type =
            check_expression(
                stmt->as.item.discount);

        if (value_type != SEM_ERROR &&
            !is_numeric(value_type))
        {
            report_error(
                stmt->as.item.discount->span,
                "item discount must be numeric");
        }
        else if (value_type != SEM_ERROR &&
                 evaluate_constant_number(
                     stmt->as.item.discount,
                     &constant_value) &&
                 (constant_value < 0.0L ||
                  constant_value > 1.0L))
        {
            report_error(
                stmt->as.item.discount->span,
                "item discount must be between 0 and 1");
        }
        break;

    case AST_TAX:
        value_type =
            check_expression(
                stmt->as.tax_rate);

        if (value_type != SEM_ERROR &&
            !is_numeric(value_type))
        {
            report_error(
                stmt->as.tax_rate->span,
                "tax rate must be numeric");
        }
        else if (value_type != SEM_ERROR &&
                 evaluate_constant_number(
                     stmt->as.tax_rate,
                     &constant_value) &&
                 (constant_value < 0.0L ||
                  constant_value > 1.0L))
        {
            report_error(
                stmt->as.tax_rate->span,
                "tax rate must be between 0 and 1");
        }
        break;

    case AST_PRINT_BILL:
        break;
    }
}

int semantic_analyze(const AstProgram *program)
{
    errors = 0;
    st_init();

    if (program)
        check_statement_list(
            program->statements);

    return errors;
}

int semantic_error_count(void)
{
    return errors;
}