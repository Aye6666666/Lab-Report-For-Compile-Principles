#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "symtab.h"

static Symbol table[MAX_SYMBOLS];
static int    symbolCount = 0;

// Copy a string into new memory 
static char *copy_string(const char *s)
{
    char *p = (char *)malloc(strlen(s) + 1);
    if (p != NULL)
        strcpy(p, s);
    return p;
}

// Set up

void st_init(void)
{
    symbolCount = 0;
}

void st_free(void)
{
    int i;
    for (i = 0; i < symbolCount; i++) {
        free(table[i].sval);
        table[i].sval = NULL;
    }
    symbolCount = 0;
}

int st_count(void)
{
    return symbolCount;
}

// Declare and find 

int st_lookup(const char *name)
{
    int i;
    for (i = 0; i < symbolCount; i++) {
        if (strcmp(table[i].name, name) == 0)
            return i;
    }
    return -1;
}

StStatus st_insert(const char *name, VarType type, int line)
{
    Symbol *s;

    if (strlen(name) >= MAX_NAME_LEN)
        return ST_NAME_TOO_LONG;
    if (st_lookup(name) != -1)
        return ST_DUPLICATE;
    if (symbolCount == MAX_SYMBOLS)
        return ST_TABLE_FULL;

    s = &table[symbolCount++];
    strcpy(s->name, name);
    s->type        = type;
    s->declLine    = line;
    s->initialized = 0;
    s->ival        = 0;
    s->fval        = 0.0;
    s->sval        = NULL;
    return ST_OK;
}

const Symbol *st_get_symbol(const char *name)
{
    int i = st_lookup(name);
    return (i == -1) ? NULL : &table[i];
}

VarType st_get_type(const char *name)
{
    int i = st_lookup(name);
    return (i == -1) ? TYPE_NONE : table[i].type;
}

int st_is_initialized(const char *name)
{
    int i = st_lookup(name);
    return (i == -1) ? 0 : table[i].initialized;
}

// Assign values

static StStatus find_typed(const char *name, VarType expected, int *index)
{
    int i = st_lookup(name);
    if (i == -1)
        return ST_NOT_FOUND;
    if (table[i].type != expected)
        return ST_TYPE_MISMATCH;
    *index = i;
    return ST_OK;
}

StStatus st_set_int(const char *name, int64_t value)
{
    int i = st_lookup(name);
    if (i == -1)
        return ST_NOT_FOUND;

    if (table[i].type == TYPE_INT)
        table[i].ival = value;
    else if (table[i].type == TYPE_FLOAT)
        table[i].fval = (double)value;   // int -> float conversion
    else
        return ST_TYPE_MISMATCH;

    table[i].initialized = 1;
    return ST_OK;
}

StStatus st_set_float(const char *name, double value)
{
    int i;
    StStatus r = find_typed(name, TYPE_FLOAT, &i);
    if (r != ST_OK)
        return r;
    table[i].fval = value;
    table[i].initialized = 1;
    return ST_OK;
}

StStatus st_set_string(const char *name, const char *value)
{
    int i;
    StStatus r = find_typed(name, TYPE_STRING, &i);
    if (r != ST_OK)
        return r;
    free(table[i].sval);                 
    table[i].sval = copy_string(value);
    table[i].initialized = 1;
    return ST_OK;
}

// Read values
static StStatus find_readable(const char *name, VarType expected, int *index)
{
    StStatus r = find_typed(name, expected, index);
    if (r != ST_OK)
        return r;
    if (!table[*index].initialized)
        return ST_NOT_INITIALIZED;
    return ST_OK;
}

StStatus st_get_int(const char *name, int64_t *out)
{
    int i;
    StStatus r = find_readable(name, TYPE_INT, &i);
    if (r == ST_OK)
        *out = table[i].ival;
    return r;
}

StStatus st_get_float(const char *name, double *out)
{
    int i;
    StStatus r = find_readable(name, TYPE_FLOAT, &i);
    if (r == ST_OK)
        *out = table[i].fval;
    return r;
}

StStatus st_get_string(const char *name, const char **out)
{
    int i;
    StStatus r = find_readable(name, TYPE_STRING, &i);
    if (r == ST_OK)
        *out = table[i].sval;
    return r;
}

// Helpers

const char *st_type_name(VarType type)
{
    switch (type) {
    case TYPE_INT:    return "int";
    case TYPE_FLOAT:  return "float";
    case TYPE_STRING: return "string";
    default:          return "none";
    }
}

const char *st_status_message(StStatus s)
{
    switch (s) {
    case ST_OK:              return "OK";
    case ST_DUPLICATE:       return "variable already declared";
    case ST_NOT_FOUND:       return "variable not declared";
    case ST_TYPE_MISMATCH:   return "type mismatch";
    case ST_NOT_INITIALIZED: return "variable used before assignment";
    case ST_TABLE_FULL:      return "symbol table is full";
    case ST_NAME_TOO_LONG:   return "variable name too long";
    default:                 return "unknown error";
    }
}

void st_print(FILE *out)
{
    int i;
    fprintf(out, "\n================ SYMBOL TABLE ================\n");
    fprintf(out, "%-4s %-15s %-8s %-6s %s\n", "No.", "Name", "Type", "Line", "Value");
    fprintf(out, "----------------------------------------------\n");
    for (i = 0; i < symbolCount; i++) {
        Symbol *s = &table[i];
        fprintf(out, "%-4d %-15s %-8s %-6d ", i + 1, s->name, st_type_name(s->type), s->declLine);
        if (!s->initialized)
            fprintf(out, "(unassigned)\n");
        else if (s->type == TYPE_INT)
            fprintf(out, "%" PRId64 "\n", s->ival);
        else if (s->type == TYPE_FLOAT)
            fprintf(out, "%.2f\n", s->fval);
        else
            fprintf(out, "\"%s\"\n", s->sval);
    }
    if (symbolCount == 0)
        fprintf(out, "(empty)\n");
    fprintf(out, "==============================================\n");
}
