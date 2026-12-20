/*
 * Minimal Bison grammar used only to generate parser.tab.h for lexer tests.
 *
 * The real parser.y uses newer Bison features which are not available in some
 * lab environments.  Keeping this compatibility grammar separate means the
 * lexer can still be tested without pretending that the parser was built.
 */
%{
int yylex(void);
void yyerror(const char *message);
%}

%code provides {
int yylex(void);
}

%locations

%union {
    long long integer;
    double floating;
    const char *text;
}

%token KW_INT KW_FLOAT
%token KW_IF KW_ELSE KW_WHILE
%token KW_ITEM KW_TAX KW_PRINT_BILL
%token <text> IDENT STRING_LIT
%token <integer> INT_LIT
%token <floating> FLOAT_LIT
%token LE GE EQ NE AND OR

%%

input:
    /* empty */
;

%%

void yyerror(const char *message)
{
    (void)message;
}
