%code requires {
#include "ast.h"
}

%code provides {
int yylex(void);
void yyerror(AstContext *ast, AstProgram *program, const char *message);
}

%code {
static int syntax_failed;

#define NEW_STMT(result, ...)                                      \
    do {                                                           \
        (result) = ast_new_stmt(ast, (AstStmt){__VA_ARGS__});       \
        if (!(result)) YYNOMEM;                                    \
    } while (0)

#define NEW_EXPR(result, ...)                                      \
    do {                                                           \
        (result) = ast_new_expr(ast, (AstExpr){__VA_ARGS__});       \
        if (!(result)) YYNOMEM;                                    \
    } while (0)
}

%define parse.error detailed
%define parse.lac full
%define api.location.type {SourceSpan}
/* Reduce the start rule only on EOF in the state that can shift statements. */
%define lr.default-reduction consistent
%locations
%parse-param {AstContext *ast} {AstProgram *program}
%initial-action {
    syntax_failed = 0;
    @$ = (SourceSpan){1, 1, 1, 1};
    *program = (AstProgram){0};
}

%union {
    int64_t integer;
    double floating;
    const char *text;
    AstType type;
    AstOperator op;
    AstExpr *expr;
    AstStmt *stmt;
    AstBlock *block;
    AstStmtList list;
}

%token KW_INT "int" KW_FLOAT "float"
%token KW_IF "if" KW_ELSE "else" KW_WHILE "while"
%token KW_ITEM "item" KW_TAX "tax" KW_PRINT_BILL "print_bill"
%token <text> IDENT "identifier" STRING_LIT "string literal"
%token <integer> INT_LIT "integer literal"
%token <floating> FLOAT_LIT "floating-point literal"
%token LE "<=" GE ">=" EQ "==" NE "!=" AND "&&" OR "||"

%type <list> statements
%type <stmt> statement
%type <type> type
%type <block> block optional_else
%type <expr> expression logical_or logical_and equality relation
%type <expr> additive multiplicative unary primary
%type <op> equality_op relation_op additive_op multiplicative_op unary_op

%start program

%%

program:
    statements
    {
        if (syntax_failed) YYABORT;
        *program = (AstProgram){ .span = @$, .statements = $1 };
    }
;

statements:
    %empty               { $$ = (AstStmtList){0}; }
  | statements statement { $$ = ast_append_stmt($1, $2); }
  | statements error ';' { $$ = $1; yyerrok; }
;

statement:
    type IDENT '=' expression ';'
    {
        NEW_STMT($$, .kind = AST_DECL, .span = @$,
                 .as.decl = { $1, $2, $4 });
    }
  | IDENT '=' expression ';'
    {
        NEW_STMT($$, .kind = AST_ASSIGN, .span = @$,
                 .as.assign = { $1, $3 });
    }
  | KW_IF '(' expression ')' block optional_else
    {
        NEW_STMT($$, .kind = AST_IF, .span = @$,
                 .as.if_stmt = { $3, $5, $6 });
    }
  | KW_WHILE '(' expression ')' block
    {
        NEW_STMT($$, .kind = AST_WHILE, .span = @$,
                 .as.while_stmt = { $3, $5 });
    }
  | KW_ITEM '(' STRING_LIT ',' expression ',' expression ',' expression ')' ';'
    {
        NEW_STMT($$, .kind = AST_ITEM, .span = @$,
                 .as.item = { $3, $5, $7, $9 });
    }
  | KW_TAX '(' expression ')' ';'
    {
        NEW_STMT($$, .kind = AST_TAX, .span = @$, .as.tax_rate = $3);
    }
  | KW_PRINT_BILL '(' ')' ';'
    {
        NEW_STMT($$, .kind = AST_PRINT_BILL, .span = @$);
    }
;

type:
    KW_INT   { $$ = AST_TYPE_INT; }
  | KW_FLOAT { $$ = AST_TYPE_FLOAT; }
;

block:
    '{' statements '}'
    {
        $$ = ast_new_block(ast, (AstBlock){ .span = @$, .statements = $2 });
        if (!$$) YYNOMEM;
    }
;

optional_else:
    %empty        { $$ = NULL; }
  | KW_ELSE block { $$ = $2; }
;

expression:
    logical_or
;

logical_or:
    logical_and
  | logical_or OR logical_and
    {
        NEW_EXPR($$, .kind = AST_BINARY, .span = @$,
                 .as.binary = { AST_OP_OR, $1, $3 });
    }
;

logical_and:
    equality
  | logical_and AND equality
    {
        NEW_EXPR($$, .kind = AST_BINARY, .span = @$,
                 .as.binary = { AST_OP_AND, $1, $3 });
    }
;

equality:
    relation
  | relation equality_op relation
    {
        NEW_EXPR($$, .kind = AST_BINARY, .span = @$,
                 .as.binary = { $2, $1, $3 });
    }
;

equality_op:
    EQ { $$ = AST_OP_EQ; }
  | NE { $$ = AST_OP_NE; }
;

relation:
    additive
  | additive relation_op additive
    {
        NEW_EXPR($$, .kind = AST_BINARY, .span = @$,
                 .as.binary = { $2, $1, $3 });
    }
;

relation_op:
    '<' { $$ = AST_OP_LT; }
  | LE  { $$ = AST_OP_LE; }
  | '>' { $$ = AST_OP_GT; }
  | GE  { $$ = AST_OP_GE; }
;

additive:
    multiplicative
  | additive additive_op multiplicative
    {
        NEW_EXPR($$, .kind = AST_BINARY, .span = @$,
                 .as.binary = { $2, $1, $3 });
    }
;

additive_op:
    '+' { $$ = AST_OP_ADD; }
  | '-' { $$ = AST_OP_SUB; }
;

multiplicative:
    unary
  | multiplicative multiplicative_op unary
    {
        NEW_EXPR($$, .kind = AST_BINARY, .span = @$,
                 .as.binary = { $2, $1, $3 });
    }
;

multiplicative_op:
    '*' { $$ = AST_OP_MUL; }
  | '/' { $$ = AST_OP_DIV; }
  | '%' { $$ = AST_OP_MOD; }
;

unary:
    primary
  | unary_op unary
    {
        NEW_EXPR($$, .kind = AST_UNARY, .span = @$,
                 .as.unary = { $1, $2 });
    }
;

unary_op:
    '+' { $$ = AST_OP_POS; }
  | '-' { $$ = AST_OP_NEG; }
  | '!' { $$ = AST_OP_NOT; }
;

primary:
    INT_LIT
    {
        NEW_EXPR($$, .kind = AST_INT_LITERAL, .span = @$, .as.integer = $1);
    }
  | FLOAT_LIT
    {
        NEW_EXPR($$, .kind = AST_FLOAT_LITERAL, .span = @$, .as.floating = $1);
    }
  | IDENT
    {
        NEW_EXPR($$, .kind = AST_VAR_REF, .span = @$, .as.name = $1);
    }
  | '(' expression ')'
    {
        $$ = $2;
        $$->span = @$;
    }
;

%%

void yyerror(AstContext *ast, AstProgram *program, const char *message)
{
    (void)ast;
    (void)program;
    syntax_failed = 1;
    if (yychar == YYEOF)
        fprintf(stderr, "At end of input: %s\n", message);
    else
        fprintf(stderr, "Line %d, column %d: %s\n",
                yylloc.first_line, yylloc.first_column, message);
}
