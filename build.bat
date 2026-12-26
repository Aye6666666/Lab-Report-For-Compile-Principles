@echo off
rem Build the Shopping Bill Compiler (compiler.exe) on Windows.
rem Requires WinFlexBison (win_bison, win_flex) and MSYS2 UCRT64 gcc.
cd /d "%~dp0"
set PATH=C:\msys64\ucrt64\bin;%PATH%

echo [1/3] Generating parser with Bison...
win_bison -d -o parser.tab.c parser.y || goto error

echo [2/3] Generating lexer with Flex...
win_flex --outfile=lex.yy.c lexer.l || goto error

echo [3/3] Compiling with gcc...
gcc -std=gnu11 -static parser.tab.c lex.yy.c ast.c semantic.c symtab.c executor.c main.c -o compiler.exe -lm || goto error

echo.
echo Build succeeded: compiler.exe
pause
exit /b 0

:error
echo.
echo Build failed.
pause
exit /b 1
