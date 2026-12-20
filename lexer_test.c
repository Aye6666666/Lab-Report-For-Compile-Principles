/* lexer_test.c - runs the lexer on its own and prints every token.
 * Build: bison -d parser.y && flex lexer.l && gcc lex.yy.c lexer_test.c -o lexer_test
 * Run:   ./lexer_test tests/lexer/valid.txt */
#include <stdio.h>
#include "parser.tab.h"

extern FILE *yyin;
extern char *yytext;
extern int   lex_error_count;

/* In the full compiler these two are defined by the Bison parser. */
YYSTYPE yylval;
YYLTYPE yylloc;

static const char *token_name(int token)
{
    switch (token) {
    case KW_INT:        return "KW_INT";
    case KW_FLOAT:      return "KW_FLOAT";
    case KW_IF:         return "KW_IF";
    case KW_ELSE:       return "KW_ELSE";
    case KW_WHILE:      return "KW_WHILE";
    case KW_ITEM:       return "KW_ITEM";
    case KW_TAX:        return "KW_TAX";
    case KW_PRINT_BILL: return "KW_PRINT_BILL";
    case IDENT:         return "IDENT";
    case STRING_LIT:    return "STRING_LIT";
    case INT_LIT:       return "INT_LIT";
    case FLOAT_LIT:     return "FLOAT_LIT";
    case LE:            return "LE";
    case GE:            return "GE";
    case EQ:            return "EQ";
    case NE:            return "NE";
    case AND:           return "AND";
    case OR:            return "OR";
    default:            return "SYMBOL";   /* single characters such as ; ( + */
    }
}

int main(int argc, char *argv[])
{
    /* print immediately so tokens and error messages stay in order */
    setvbuf(stdout, NULL, _IONBF, 0);

    if (argc < 2) {
        printf("Usage: %s <source file>\n", argv[0]);
        return 1;
    }
    yyin = fopen(argv[1], "r");
    if (yyin == NULL) {
        printf("Error: cannot open file %s\n", argv[1]);
        return 1;
    }

    printf("%-10s %-15s %s\n", "LINE:COL", "TOKEN", "LEXEME");
    printf("----------------------------------------\n");

    int token;
    while ((token = yylex()) != 0) {
        char position[32];
        snprintf(position, sizeof position, "%d:%d", yylloc.first_line, yylloc.first_column);
        printf("%-10s %-15s %s\n", position, token_name(token), yytext);
    }

    printf("----------------------------------------\n");
    printf("Lexical analysis finished: %d error(s) found.\n", lex_error_count);
    fclose(yyin);
    return 0;
}
