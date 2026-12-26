## Shopping Bill Compiler

A compiler for the Shopping Bill Language (SBL), built with Flex and Bison. It performs lexical, syntax and semantic analysis on an SBL program and can execute valid programs to print the shopping bill.

## Quick start

The pre-built `compiler.exe` runs directly in PowerShell, with no tools installed:

    .\compiler.exe --run tests\full\cases\T04-valid-bill-statements.txt

## Usage

    .\compiler.exe tests\full\cases\T04-valid-bill-statements.txt          analyse only
    .\compiler.exe --ast tests\full\cases\T04-valid-bill-statements.txt    analyse and print the syntax tree
    .\compiler.exe --run tests\full\cases\T04-valid-bill-statements.txt    analyse and execute (prints the bill)

## Building from source

Requirements: WinFlexBison and MSYS2 UCRT64 gcc.

    winget install WinFlexBison.win_flex_bison
    winget install MSYS2.MSYS2

Then open the "MSYS2 UCRT64" terminal and install gcc:

    pacman -S mingw-w64-ucrt-x86_64-gcc

To build, double-click `build.bat` (or run it in a terminal). It produces `compiler.exe` in the project folder.

## Running the tests

    powershell -ExecutionPolicy Bypass -File tests\run-full-tests.ps1

The 27 test programs are in `tests\full\cases`. Results are written to `tests\results\full-test-report.md`.

## Source files

| File | Purpose |
|---|---|
| `lexer.l` | Lexical analyser (Flex) |
| `parser.y` | Syntax analyser and AST construction (Bison) |
| `ast.c`, `ast.h` | Abstract syntax tree |
| `symtab.c`, `symtab.h` | Symbol table |
| `semantic.c`, `semantic.h` | Semantic analyser |
| `executor.c`, `executor.h` | Program execution and bill calculation |
| `main.c` | Program entry point |
