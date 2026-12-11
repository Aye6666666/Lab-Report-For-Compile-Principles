#include "ast.h"

#include <float.h>
#include <inttypes.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

struct AstAllocation {
    AstAllocation *next;
    max_align_t alignment;
};

static void *ast_allocate(AstContext *ast, size_t size)
{
    if (size > SIZE_MAX - sizeof(AstAllocation)) {
        return NULL;
    }
    AstAllocation *entry = malloc(sizeof(*entry) + size);
    if (!entry) {
        return NULL;
    }
    entry->next = ast->allocations;
    ast->allocations = entry;
    return entry + 1;
}

void ast_context_destroy(AstContext *ast)
{
    while (ast->allocations) {
        AstAllocation *entry = ast->allocations;
        ast->allocations = entry->next;
        free(entry);
    }
}

const char *ast_copy_text(AstContext *ast, const char *text)
{
    size_t size = strlen(text) + 1;
    char *copy = ast_allocate(ast, size);
    return copy ? memcpy(copy, text, size) : NULL;
}

AstExpr *ast_new_expr(AstContext *ast, AstExpr value)
{
    AstExpr *node = ast_allocate(ast, sizeof(*node));
    if (node) {
        *node = value;
    }
    return node;
}

AstStmt *ast_new_stmt(AstContext *ast, AstStmt value)
{
    AstStmt *node = ast_allocate(ast, sizeof(*node));
    if (node) {
        *node = value;
    }
    return node;
}

AstBlock *ast_new_block(AstContext *ast, AstBlock value)
{
    AstBlock *node = ast_allocate(ast, sizeof(*node));
    if (node) {
        *node = value;
    }
    return node;
}

AstStmtList ast_append_stmt(AstStmtList list, AstStmt *stmt)
{
    if (list.last) {
        list.last->next = stmt;
    } else {
        list.first = stmt;
    }
    list.last = stmt;
    return list;
}

static const char *operator_name(AstOperator op)
{
    static const char *const names[] = {
        [AST_OP_POS] = "+", [AST_OP_NEG] = "-", [AST_OP_NOT] = "!",
        [AST_OP_MUL] = "*", [AST_OP_DIV] = "/", [AST_OP_MOD] = "%",
        [AST_OP_ADD] = "+", [AST_OP_SUB] = "-", [AST_OP_LT] = "<",
        [AST_OP_LE] = "<=", [AST_OP_GT] = ">", [AST_OP_GE] = ">=",
        [AST_OP_EQ] = "==", [AST_OP_NE] = "!=", [AST_OP_AND] = "&&",
        [AST_OP_OR] = "||"
    };
    return names[op];
}

static void print_expr(FILE *out, const AstExpr *expr)
{
    switch (expr->kind) {
    case AST_INT_LITERAL:
        fprintf(out, "(int %" PRId64 ")", expr->as.integer);
        break;
    case AST_FLOAT_LITERAL:
        fprintf(out, "(float %.*g)", DBL_DECIMAL_DIG, expr->as.floating);
        break;
    case AST_VAR_REF:
        fprintf(out, "(ref %s)", expr->as.name);
        break;
    case AST_UNARY:
        fprintf(out, "(%s ", operator_name(expr->as.unary.op));
        print_expr(out, expr->as.unary.operand);
        fputc(')', out);
        break;
    case AST_BINARY:
        fprintf(out, "(%s ", operator_name(expr->as.binary.op));
        print_expr(out, expr->as.binary.left);
        fputc(' ', out);
        print_expr(out, expr->as.binary.right);
        fputc(')', out);
        break;
    }
}

static void print_list(FILE *out, AstStmtList list, unsigned depth);

static void print_block(FILE *out, const AstBlock *block, unsigned depth)
{
    fputs(" (block\n", out);
    print_list(out, block->statements, depth + 1);
    for (unsigned i = 0; i < depth; ++i) {
        fputs("  ", out);
    }
    fputc(')', out);
}

static void print_string(FILE *out, const char *value)
{
    fputc('"', out);
    for (; *value; ++value) {
        if (*value == '"' || *value == '\\') {
            fputc('\\', out);
        }
        fputc((unsigned char)*value, out);
    }
    fputc('"', out);
}

static void print_list(FILE *out, AstStmtList list, unsigned depth)
{
    for (const AstStmt *stmt = list.first; stmt; stmt = stmt->next) {
        for (unsigned i = 0; i < depth; ++i) {
            fputs("  ", out);
        }
        switch (stmt->kind) {
        case AST_DECL:
            fprintf(out, "(decl %s %s ",
                    stmt->as.decl.type == AST_TYPE_INT ? "int" : "float",
                    stmt->as.decl.name);
            print_expr(out, stmt->as.decl.value);
            break;
        case AST_ASSIGN:
            fprintf(out, "(assign %s ", stmt->as.assign.name);
            print_expr(out, stmt->as.assign.value);
            break;
        case AST_IF:
            fputs("(if ", out);
            print_expr(out, stmt->as.if_stmt.condition);
            print_block(out, stmt->as.if_stmt.then_block, depth);
            if (stmt->as.if_stmt.else_block) {
                print_block(out, stmt->as.if_stmt.else_block, depth);
            }
            break;
        case AST_WHILE:
            fputs("(while ", out);
            print_expr(out, stmt->as.while_stmt.condition);
            print_block(out, stmt->as.while_stmt.body, depth);
            break;
        case AST_ITEM:
            fputs("(item ", out);
            print_string(out, stmt->as.item.name);
            fputc(' ', out);
            print_expr(out, stmt->as.item.price);
            fputc(' ', out);
            print_expr(out, stmt->as.item.quantity);
            fputc(' ', out);
            print_expr(out, stmt->as.item.discount);
            break;
        case AST_TAX:
            fputs("(tax ", out);
            print_expr(out, stmt->as.tax_rate);
            break;
        case AST_PRINT_BILL:
            fputs("(print_bill", out);
            break;
        }
        fputs(")\n", out);
    }
}

void ast_print(FILE *out, const AstProgram *program)
{
    fputs("(program\n", out);
    print_list(out, program->statements, 1);
    fputs(")\n", out);
}
