#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "executor.h"
#include "parser.tab.h"
#include "semantic.h"
#include "symtab.h"

extern FILE *yyin;
extern int lex_error_count;
int yylex_destroy(void);

int main(int argc, char *argv[])
{
    int show_ast = argc == 3 && strcmp(argv[1], "--ast") == 0;
    int run = argc == 3 && strcmp(argv[1], "--run") == 0;
    if ((argc != 2 && !show_ast && !run) ||
        (argc == 2 && (strcmp(argv[1], "--ast") == 0 || strcmp(argv[1], "--run") == 0))) {
        fprintf(stderr, "Usage: %s [--ast | --run] <source file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *path = argv[argc - 1];
    FILE *input = fopen(path, "r");
    if (input == NULL) {
        perror(path);
        return EXIT_FAILURE;
    }

    AstContext ast = {0};
    AstProgram program = {0};
    yyin = input;
    int parse_status = yyparse(&ast, &program);
    yylex_destroy();
    fclose(input);

    int status = EXIT_FAILURE;
    if (parse_status == 0 && lex_error_count == 0) {
        if (semantic_analyze(&program) == 0) {
            if (show_ast) {
                ast_print(stdout, &program);
            }
            if (!run) {
                puts("Analysis successful.");
                status = EXIT_SUCCESS;
            } else if (execute_program(&program) == 0) {
                status = EXIT_SUCCESS;
            }
        }
        st_free();
    }

    ast_context_destroy(&ast);
    return status;
}
