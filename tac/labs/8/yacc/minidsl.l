%{
/* Scanner for the recipe Mini-DSL (flex). Mirrors labs/7/lexer/scanner.py:
 * longest prefix of the identifier / number / string automata, then the separator check
 * (whitespace, end of input or one of , = < > !). All lexical errors are collected. The
 * tokens are kept in memory: support.c writes them to PIF.txt and hands the same in-memory
 * list to bison (it does not read PIF.txt back, unlike Lab 7). */
#include "support.h"

/* bison's yylex() is in support.c and returns the stored tokens; this is the scanner proper */
#define YY_DECL int flex_lex(void)
int flex_lex(void);

static long offset = 0;   /* character offset of the current lexeme, like i in scanner.py */
static int line = 1;

#define YY_USER_ACTION { offset_of_match = offset; offset += yyleng; }
static long offset_of_match;

static void count_lines(void) {
    for (int k = 0; k < yyleng; k++)
        if (yytext[k] == '\n') line++;
}
%}

%option noyywrap nounput noinput never-interactive 8bit

/* Python str.isspace() on ASCII */
WS       [ \t\n\v\f\r\x1c-\x1f]
NONSEP   [^ \t\n\v\f\r\x1c-\x1f,=<>!]
LETTER   [A-Za-z]
ALNUM    [A-Za-z0-9]
STRING   \"{ALNUM}+(" "{ALNUM}+)*\"

%%

{WS}+                   { count_lines(); }

{LETTER}+               { add_word(yytext, yyleng, line); }
{LETTER}+{NONSEP}+      { error_run(yytext, yyleng, line); }

[1-9][0-9]*             { add_constant(yytext, yyleng, line); }
[1-9][0-9]*{NONSEP}+    { error_run(yytext, yyleng, line); }
0                       { error_at(offset_of_match, line); }

{STRING}                { add_constant(yytext, yyleng, line); }
{STRING}{NONSEP}+       { error_run(yytext, yyleng, line); }
\"                      { error_at(offset_of_match, line); }

"=="|"!="|">="|"<="|">"|"<"|"="|","   { add_symbol(yytext, yyleng); }

.                       { error_char(yytext[0], line); }

%%
