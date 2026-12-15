%{
/* lexer.l - lexical analyser for the Shopping Bill language.
 * Token names come from parser.y (through parser.tab.h). */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "parser.tab.h"

int lex_error_count = 0;      /* number of lexical errors found */

static int current_line = 1;    /* position of the next character */
static int current_column = 1;

/* Record where the current token starts and ends (used by %locations). */
static void update_location(void)
{
    yylloc.first_line = current_line;
    yylloc.first_column = current_column;
    for (int i = 0; i < yyleng; i++) {
        if (yytext[i] == '\n') {
            current_line++;
            current_column = 1;
        } else {
            current_column++;
        }
    }
    yylloc.last_line = current_line;
    yylloc.last_column = current_column - 1;
}

#define YY_USER_ACTION update_location();

static void lexical_error(const char *message)
{
    printf("Lexical error at line %d, column %d: %s '%s'\n",
           yylloc.first_line, yylloc.first_column, message, yytext);
    lex_error_count++;
}
%}

%option noyywrap nounput noinput

DIGIT    [0-9]
LETTER   [a-zA-Z_]

%%

"//".*                  { /* skip single-line comment */ }
[ \t\r\n]+              { /* skip whitespace */ }

"int"                   { return KW_INT; }
"float"                 { return KW_FLOAT; }
"if"                    { return KW_IF; }
"else"                  { return KW_ELSE; }
"while"                 { return KW_WHILE; }
"item"                  { return KW_ITEM; }
"tax"                   { return KW_TAX; }
"print_bill"            { return KW_PRINT_BILL; }

{DIGIT}+"."{DIGIT}+     { yylval.floating = strtod(yytext, NULL); return FLOAT_LIT; }

{DIGIT}+{LETTER}({LETTER}|{DIGIT})*  { lexical_error("invalid identifier"); }

{DIGIT}+                {
                            errno = 0;
                            long long value = strtoll(yytext, NULL, 10);
                            if (errno == ERANGE) {
                                lexical_error("integer literal out of range");
                            } else {
                                yylval.integer = value;
                                return INT_LIT;
                            }
                        }

{LETTER}({LETTER}|{DIGIT})*  { yylval.text = strdup(yytext); return IDENT; }

\"[^\"\n]*\"            {
                            /* store the text without the surrounding quotes */
                            yylval.text = strndup(yytext + 1, yyleng - 2);
                            return STRING_LIT;
                        }
\"[^\"\n]*              { lexical_error("unterminated string"); }

"<="                    { return LE; }
">="                    { return GE; }
"=="                    { return EQ; }
"!="                    { return NE; }
"&&"                    { return AND; }
"||"                    { return OR; }

[-+*/%!<>=;(){},]       { return yytext[0]; }

.                       { lexical_error("invalid character"); }

%%
