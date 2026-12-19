#include "executor.h"

#include <float.h>
#include <inttypes.h>
#include <math.h>
#include <stdlib.h>

#include "semantic.h"
#include "symtab.h"

typedef struct {
    SemanticType type;
    union {
        int64_t integer;
        double floating;
        int boolean;
    } as;
} Value;

typedef struct BillItem {
    const char *name;
    Value price;
    int64_t quantity;
    double discount;
    int64_t cents;
    struct BillItem *next;
} BillItem;

typedef struct {
    BillItem *first;
    BillItem *last;
    int64_t subtotal;
    double tax_rate;
} Bill;

static int runtime_error(SourceSpan span, const char *message)
{
    fprintf(stderr, "Runtime error at line %d, column %d: %s\n",
            span.first_line, span.first_column, message);
    return 1;
}

static Value value_error(SourceSpan span, const char *message)
{
    runtime_error(span, message);
    return (Value){ .type = SEM_ERROR };
}

static Value integer(int64_t value)
{
    return (Value){ .type = SEM_INT, .as.integer = value };
}

static Value floating(double value, SourceSpan span)
{
    if (!isfinite(value))
        return value_error(span, "non-finite floating-point result");
    return (Value){ .type = SEM_FLOAT, .as.floating = value };
}

static Value boolean(int value)
{
    return (Value){ .type = SEM_BOOL, .as.boolean = value };
}

static double as_double(Value value)
{
    return value.type == SEM_INT ? (double)value.as.integer : value.as.floating;
}

static Value read_variable(const AstExpr *expr)
{
    const char *name = expr->as.name;
    double real;
    int64_t whole;
    if (st_get_type(name) == TYPE_FLOAT) {
        if (st_get_float(name, &real) == ST_OK)
            return floating(real, expr->span);
    } else if (st_get_int(name, &whole) == ST_OK) {
        return integer(whole);
    }
    return value_error(expr->span, "variable has not been initialized");
}

/* Call with the original integer operands to preserve 64-bit precision. */
static Value integer_binary(AstOperator op, int64_t a, int64_t b, SourceSpan span)
{
    int64_t result;
    switch (op) {
    case AST_OP_ADD:
        if (!__builtin_add_overflow(a, b, &result))
            return integer(result);
        break;
    case AST_OP_SUB:
        if (!__builtin_sub_overflow(a, b, &result))
            return integer(result);
        break;
    case AST_OP_MUL:
        if (!__builtin_mul_overflow(a, b, &result))
            return integer(result);
        break;
    case AST_OP_DIV:
    case AST_OP_MOD:
        if (b == 0)
            return value_error(span, "division or remainder by zero");
        if (a == INT64_MIN && b == -1)
            break;
        return integer(op == AST_OP_DIV ? a / b : a % b);
    case AST_OP_LT: return boolean(a < b);
    case AST_OP_LE: return boolean(a <= b);
    case AST_OP_GT: return boolean(a > b);
    case AST_OP_GE: return boolean(a >= b);
    case AST_OP_EQ: return boolean(a == b);
    case AST_OP_NE: return boolean(a != b);
    default: return value_error(span, "invalid integer operator");
    }
    return value_error(span, "integer overflow");
}

static Value float_binary(AstOperator op, double a, double b, SourceSpan span)
{
    switch (op) {
    case AST_OP_ADD: return floating(a + b, span);
    case AST_OP_SUB: return floating(a - b, span);
    case AST_OP_MUL: return floating(a * b, span);
    case AST_OP_DIV:
        if (b == 0.0)
            return value_error(span, "division by zero");
        return floating(a / b, span);
    case AST_OP_LT: return boolean(a < b);
    case AST_OP_LE: return boolean(a <= b);
    case AST_OP_GT: return boolean(a > b);
    case AST_OP_GE: return boolean(a >= b);
    case AST_OP_EQ: return boolean(a == b);
    case AST_OP_NE: return boolean(a != b);
    default: return value_error(span, "invalid floating-point operator");
    }
}

static Value evaluate(const AstExpr *expr)
{
    switch (expr->kind) {
    case AST_INT_LITERAL:
        return integer(expr->as.integer);
    case AST_FLOAT_LITERAL:
        return floating(expr->as.floating, expr->span);
    case AST_VAR_REF:
        return read_variable(expr);
    case AST_UNARY: {
        Value operand = evaluate(expr->as.unary.operand);
        if (operand.type == SEM_ERROR || expr->as.unary.op == AST_OP_POS)
            return operand;
        if (expr->as.unary.op == AST_OP_NOT)
            return boolean(!operand.as.boolean);
        if (operand.type == SEM_INT)
            return integer_binary(AST_OP_SUB, 0, operand.as.integer, expr->span);
        return floating(-operand.as.floating, expr->span);
    }
    case AST_BINARY: {
        AstOperator op = expr->as.binary.op;
        Value left = evaluate(expr->as.binary.left);
        if (left.type == SEM_ERROR)
            return left;
        if ((op == AST_OP_AND && !left.as.boolean) ||
            (op == AST_OP_OR && left.as.boolean))
            return left;

        Value right = evaluate(expr->as.binary.right);
        if (right.type == SEM_ERROR || op == AST_OP_AND || op == AST_OP_OR)
            return right;
        if (left.type == SEM_INT && right.type == SEM_INT)
            return integer_binary(op, left.as.integer, right.as.integer, expr->span);
        return float_binary(op, as_double(left), as_double(right), expr->span);
    }
    }
    return value_error(expr->span, "invalid expression");
}

static int store(const char *name, const AstExpr *expr)
{
    Value value = evaluate(expr);
    if (value.type == SEM_ERROR)
        return 1;
    StStatus status = value.type == SEM_INT
        ? st_set_int(name, value.as.integer)
        : st_set_float(name, value.as.floating);
    if (status != ST_OK)
        return runtime_error(expr->span, st_status_message(status));
    return 0;
}

static int valid_rate(double rate)
{
    return rate >= 0.0 && rate <= 1.0;
}

/* Round nonnegative amounts to integer cents. Allow for the tiny binary
   representation error near half-cent ties in double-valued source inputs. */
static int to_cents(long double scaled, int64_t *out, SourceSpan span)
{
    long double whole = floorl(scaled);
    long double tolerance = fminl(1e-9L, 4 * DBL_EPSILON * scaled);
    if (scaled - whole >= 0.5L - tolerance)
        whole += 1.0L;
    if (!isfinite(whole) || whole >= 0x1p63L)
        return runtime_error(span, "bill amount is out of range");
    *out = (int64_t)whole;
    return 0;
}

static int add_item(Bill *bill, const AstStmt *stmt)
{
    Value price = evaluate(stmt->as.item.price);
    if (price.type == SEM_ERROR)
        return 1;
    Value quantity = evaluate(stmt->as.item.quantity);
    if (quantity.type == SEM_ERROR)
        return 1;
    Value discount = evaluate(stmt->as.item.discount);
    if (discount.type == SEM_ERROR)
        return 1;

    double unit_price = as_double(price);
    int64_t count = quantity.as.integer;
    double rate = as_double(discount);
    if (unit_price < 0.0)
        return runtime_error(stmt->as.item.price->span, "price must be nonnegative");
    if (count <= 0)
        return runtime_error(stmt->as.item.quantity->span, "quantity must be positive");
    if (!valid_rate(rate))
        return runtime_error(stmt->as.item.discount->span, "discount must be between 0 and 1");

    long double amount = price.type == SEM_INT
        ? (long double)price.as.integer : (long double)unit_price;
    int64_t line_cents;
    if (to_cents(amount * count * (1.0L - rate) * 100.0L, &line_cents, stmt->span))
        return 1;
    int64_t subtotal;
    if (__builtin_add_overflow(bill->subtotal, line_cents, &subtotal))
        return runtime_error(stmt->span, "bill subtotal is out of range");

    BillItem *item = malloc(sizeof(*item));
    if (!item)
        return runtime_error(stmt->span, "cannot allocate bill item");
    *item = (BillItem){ stmt->as.item.name, price, count, rate, line_cents, NULL };
    if (bill->last)
        bill->last->next = item;
    else
        bill->first = item;
    bill->last = item;
    bill->subtotal = subtotal;
    return 0;
}

static int set_tax(Bill *bill, const AstExpr *expr)
{
    Value value = evaluate(expr);
    if (value.type == SEM_ERROR)
        return 1;
    double rate = as_double(value);
    if (!valid_rate(rate))
        return runtime_error(expr->span, "tax rate must be between 0 and 1");
    bill->tax_rate = rate;
    return 0;
}

static void print_money(int64_t cents)
{
    printf("%" PRId64 ".%02" PRId64 "\n", cents / 100, cents % 100);
}

static int print_bill(const Bill *bill, SourceSpan span)
{
    int64_t tax;
    int64_t total;
    if (to_cents((long double)bill->subtotal * bill->tax_rate, &tax, span))
        return 1;
    if (__builtin_add_overflow(bill->subtotal, tax, &total))
        return runtime_error(span, "bill total is out of range");

    puts("Shopping bill");
    for (const BillItem *item = bill->first; item; item = item->next) {
        printf("%s | unit ", item->name);
        if (item->price.type == SEM_INT)
            printf("%" PRId64, item->price.as.integer);
        else
            printf("%.15g", item->price.as.floating);
        printf(" | qty %" PRId64 " | discount %.15g%% | line ",
               item->quantity, item->discount * 100.0);
        print_money(item->cents);
    }
    printf("Subtotal: ");
    print_money(bill->subtotal);
    printf("Tax (%g%%): ", bill->tax_rate * 100.0);
    print_money(tax);
    printf("Total: ");
    print_money(total);
    return 0;
}

static int execute_list(AstStmtList list, Bill *bill);

static int execute_statement(const AstStmt *stmt, Bill *bill)
{
    switch (stmt->kind) {
    case AST_DECL:
        /* Semantic analysis inserted the declaration. Every execution of
           this statement evaluates the initializer and stores a new value. */
        return store(stmt->as.decl.name, stmt->as.decl.value);
    case AST_ASSIGN:
        if (!st_is_initialized(stmt->as.assign.name))
            return runtime_error(stmt->span, "assignment before declaration was executed");
        return store(stmt->as.assign.name, stmt->as.assign.value);
    case AST_IF: {
        Value condition = evaluate(stmt->as.if_stmt.condition);
        if (condition.type == SEM_ERROR)
            return 1;
        const AstBlock *block = condition.as.boolean
            ? stmt->as.if_stmt.then_block : stmt->as.if_stmt.else_block;
        return block ? execute_list(block->statements, bill) : 0;
    }
    case AST_WHILE:
        for (;;) {
            Value condition = evaluate(stmt->as.while_stmt.condition);
            if (condition.type == SEM_ERROR)
                return 1;
            if (!condition.as.boolean)
                return 0;
            if (execute_list(stmt->as.while_stmt.body->statements, bill))
                return 1;
        }
    case AST_ITEM:
        return add_item(bill, stmt);
    case AST_TAX:
        return set_tax(bill, stmt->as.tax_rate);
    case AST_PRINT_BILL:
        return print_bill(bill, stmt->span);
    }
    return runtime_error(stmt->span, "invalid statement");
}

static int execute_list(AstStmtList list, Bill *bill)
{
    for (const AstStmt *stmt = list.first; stmt; stmt = stmt->next) {
        if (execute_statement(stmt, bill))
            return 1;
    }
    return 0;
}

int execute_program(const AstProgram *program)
{
    Bill bill = {0};
    int status = execute_list(program->statements, &bill);
    while (bill.first) {
        BillItem *item = bill.first;
        bill.first = item->next;
        free(item);
    }
    return status;
}
