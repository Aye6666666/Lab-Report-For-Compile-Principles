# Lexer Test Report

Generated: 2026-12-21 23:20:03

Result: **18 passed, 0 failed, 18 total**

> Scope: lexical analysis only. A PASS does not mean parser or semantic analysis passed.

| ID | Test | Input | Expected | Actual | Result |
|---|---|---|---|---|---|
| T01 | simple integer declaration | `int qty = 3;` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T02 | floating-point declaration | `float price = 2.50;` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T03 | arithmetic and parentheses | `float total = (3 + 2) * 1.5;` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T04 | item statement and string | `item("Apple", 2.50, 3, 0.10);` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T05 | tax and print keywords | `tax(0.06); print_bill();` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T06 | comparison and logical AND | `if (qty > 0 && qty != 2) { qty = qty - 1; }` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T07 | while loop | `while (qty > 0) { qty = qty - 1; }` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T08 | nested control flow | `if (qty >= 1) { while (qty <= 3) { qty = qty + 1; } }` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T09 | single-line comment | `// ignored comment\\nint rest = 1;` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T10 | identifier forms | `int _qty2 = 10; float price2 = 1.0;` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T11 | all two-character operators | `a <= b >= c == d != e && f \|\| g;` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T12 | unary and remainder operators | `int rest = -10 % +3; if (!rest) { rest = 0; }` | 0 lexical errors | 0 lexical error(s) (exit 0) | **PASS** |
| T13 | invalid at sign | `int qty = 3 @ 2;` | 1 lexical error(s); contains 'invalid character' | 1 lexical error(s) (exit 0) | **PASS** |
| T14 | unterminated string | `item("Apple, 2.50, 3, 0.10);` | 1 lexical error(s); contains 'unterminated string' | 1 lexical error(s) (exit 0) | **PASS** |
| T15 | identifier beginning with digits | `int 2abc = 5;` | 1 lexical error(s); contains 'invalid identifier' | 1 lexical error(s) (exit 0) | **PASS** |
| T16 | integer literal out of range | `int big = 99999999999999999999;` | 1 lexical error(s); contains 'integer literal out of range' | 1 lexical error(s) (exit 0) | **PASS** |
| T17 | invalid hash sign | `float price = 1.5 # 2;` | 1 lexical error(s); contains 'invalid character' | 1 lexical error(s) (exit 0) | **PASS** |
| T18 | multiple lexical errors | `int 9abc = 1 @ 2 # 3;` | 3 lexical error(s); contains 'invalid identifier' | 3 lexical error(s) (exit 0) | **PASS** |

Full lexer output is available in lexer-report.csv.
