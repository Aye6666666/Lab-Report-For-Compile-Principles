#ifndef EXECUTOR_H
#define EXECUTOR_H

#include "ast.h"

/* Run once after successful semantic analysis. The symbol table must still
   contain its declarations, with all runtime values uninitialized.
   Return 0 on success and 1 on a runtime error. */
int execute_program(const AstProgram *program);

#endif
