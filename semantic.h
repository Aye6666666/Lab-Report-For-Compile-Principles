#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "ast.h"

typedef enum
{
    SEM_ERROR,
    SEM_INT,
    SEM_FLOAT,
    SEM_BOOL
} SemanticType;

int semantic_analyze(const AstProgram *program);

int semantic_error_count(void);

#endif