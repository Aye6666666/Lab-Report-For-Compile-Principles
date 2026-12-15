# Symbol Table: How to Use It

Stores every variable: name, type (int = 64-bit `int64_t` / float = `double`), declaration line, and value.
(A string type also exists in symtab but our language does not use it.)

## Setup

```c
#include "symtab.h"
```

```
gcc lex.yy.c y.tab.c symtab.c ... -o compiler.exe
```

```c
int main(void)
{
    st_init();          /* start  */
    yyparse();
    st_print(stdout);   /* print the table */
    st_free();          /* end    */
    return 0;
}
```

## Main calls

```c
/* int qty = 3;   (declaration always has a value) */
st_insert("qty", TYPE_INT, line);
st_set_int("qty", 3);

st_get_type("qty");                   /* TYPE_NONE = not declared */
st_set_int("qty", 5);                 /* qty = 5;            */
st_get_int("qty", &value);            /* read (int64_t value) */
```

Also: `st_set_float`, `st_get_float`.

Every function returns a status (`ST_OK` = success) and **never prints**. To report an error:

```c
StStatus s = st_insert(name, TYPE_INT, line);
if (s != ST_OK)
    printf("Line %d: Semantic error: '%s' %s\n", line, name, st_status_message(s));
```

## Status codes

| Code | Meaning |
|---|---|
| `ST_DUPLICATE` | declared twice |
| `ST_NOT_FOUND` | not declared |
| `ST_TYPE_MISMATCH` | wrong type (int → float is allowed and converted) |
| `ST_NOT_INITIALIZED` | used before assignment (cannot happen in our language) |
