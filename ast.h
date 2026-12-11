#ifndef CST302_AST_H
#define CST302_AST_H

#include <stdint.h>
#include <stdio.h>

typedef struct {
    int first_line;
    int first_column;
    int last_line;
    int last_column;
} SourceSpan;

typedef struct AstAllocation AstAllocation;

typedef struct {
    AstAllocation *allocations;
} AstContext;

typedef enum {
    AST_TYPE_INT,
    AST_TYPE_FLOAT
} AstType;

typedef enum {
    AST_OP_POS, AST_OP_NEG, AST_OP_NOT,
    AST_OP_MUL, AST_OP_DIV, AST_OP_MOD, AST_OP_ADD, AST_OP_SUB,
    AST_OP_LT, AST_OP_LE, AST_OP_GT, AST_OP_GE, AST_OP_EQ, AST_OP_NE,
    AST_OP_AND, AST_OP_OR
} AstOperator;

typedef enum {
    AST_INT_LITERAL, AST_FLOAT_LITERAL, AST_VAR_REF, AST_UNARY, AST_BINARY
} AstExprKind;

typedef struct AstExpr AstExpr;

struct AstExpr {
    AstExprKind kind;
    SourceSpan span;
    union {
        int64_t integer;
        double floating;
        const char *name;
        struct { AstOperator op; AstExpr *operand; } unary;
        struct { AstOperator op; AstExpr *left; AstExpr *right; } binary;
    } as;
};

typedef enum {
    AST_DECL, AST_ASSIGN, AST_IF, AST_WHILE, AST_ITEM, AST_TAX, AST_PRINT_BILL
} AstStmtKind;

typedef struct AstStmt AstStmt;

typedef struct {
    AstStmt *first;
    AstStmt *last;
} AstStmtList;

typedef struct {
    SourceSpan span;
    AstStmtList statements;
} AstBlock;

typedef struct {
    SourceSpan span;
    AstStmtList statements;
} AstProgram;

struct AstStmt {
    AstStmtKind kind;
    SourceSpan span;
    AstStmt *next;
    union {
        struct { AstType type; const char *name; AstExpr *value; } decl;
        struct { const char *name; AstExpr *value; } assign;
        struct {
            AstExpr *condition;
            AstBlock *then_block;
            AstBlock *else_block;
        } if_stmt;
        struct { AstExpr *condition; AstBlock *body; } while_stmt;
        struct {
            const char *name;
            AstExpr *price;
            AstExpr *quantity;
            AstExpr *discount;
        } item;
        AstExpr *tax_rate;
    } as;
};

/* Initialize the context to zero. Destroy it once all borrowed nodes and
   strings are no longer needed, including after a failed parse. */
void ast_context_destroy(AstContext *ast);
/* Copy a NUL-terminated string into the context. Allocators return NULL
   on failure. */
const char *ast_copy_text(AstContext *ast, const char *text);
AstExpr *ast_new_expr(AstContext *ast, AstExpr value);
AstStmt *ast_new_stmt(AstContext *ast, AstStmt value);
AstBlock *ast_new_block(AstContext *ast, AstBlock value);
/* Append a detached node with next == NULL to a zero-initialized or
   previously returned list. Keep the returned list descriptor. */
AstStmtList ast_append_stmt(AstStmtList list, AstStmt *stmt);
void ast_print(FILE *out, const AstProgram *program);

#endif
