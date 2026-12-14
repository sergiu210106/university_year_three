#ifndef SUPPORT_H
#define SUPPORT_H

/* Scanner callbacks (minidsl.l) */
void add_word(const char *text, int length, int line);      /* identifier or reserved word */
void add_constant(const char *text, int length, int line);  /* NUMBER or STRING */
void add_symbol(const char *text, int length);              /* comparator, = or , */
void error_at(long offset, int line);                       /* automaton rejected the first char */
void error_run(const char *text, int length, int line);     /* token not followed by a separator */
void error_char(char c, int line);                          /* character that starts no token */

/* Parser callbacks (minidsl.y) */
int yylex(void);
void yyerror(const char *message);
int node(int production, int count, const int *children);  /* returns the node id */
int terminal_value(void);                                   /* value of the current token */

#endif
