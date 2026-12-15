/*
 * Design rule: these functions never print error messages.
 * They return a status code (StStatus); the caller (parser / semantic
 * checker) decides how to report the error, so all messages share one format.
 */

#ifndef SYMTAB_H
#define SYMTAB_H

#include <stdio.h>
#include <stdint.h>

#define MAX_SYMBOLS   200
#define MAX_NAME_LEN  32

// Data types supported 
typedef enum {
    TYPE_NONE = 0,      // not a variable / variable not found 
    TYPE_INT,
    TYPE_FLOAT,
    TYPE_STRING
} VarType;

// Result of a symbol table operation
typedef enum {
    ST_OK = 0,
    ST_DUPLICATE,        
    ST_NOT_FOUND,                     
    ST_TYPE_MISMATCH,    
    ST_NOT_INITIALIZED,  // variable used before assignment
    ST_TABLE_FULL,       // more than MAX_SYMBOLS variables     
    ST_NAME_TOO_LONG     // name has MAX_NAME_LEN chars or more
} StStatus;

// One row of the table
typedef struct {
    char    name[MAX_NAME_LEN];
    VarType type;
    int     declLine;       // line where it was declared 
    int     initialized;    // 1: already assignment
    int64_t ival;           // value if TYPE_INT   
    double  fval;           // value if TYPE_FLOAT  
    char   *sval;           // value if TYPE_STRING 
} Symbol;

// Set up
void      st_init(void);                    
void      st_free(void);                    
int       st_count(void);                   

// Declare and find
StStatus  st_insert(const char *name, VarType type, int line);
int       st_lookup(const char *name);      // index, or -1 if not declared 
const Symbol *st_get_symbol(const char *name);  // NULL if not declared     
VarType   st_get_type(const char *name);    // TYPE_NONE if not declared   
int       st_is_initialized(const char *name);

// Assign values
StStatus  st_set_int(const char *name, int64_t value);
StStatus  st_set_float(const char *name, double value);
StStatus  st_set_string(const char *name, const char *value);

// Read values
StStatus  st_get_int(const char *name, int64_t *out);
StStatus  st_get_float(const char *name, double *out);
StStatus  st_get_string(const char *name, const char **out);

// Helpers for messages and the report
const char *st_type_name(VarType type);      
const char *st_status_message(StStatus s);   // short English description 
void        st_print(FILE *out);             // print the whole table 

#endif
