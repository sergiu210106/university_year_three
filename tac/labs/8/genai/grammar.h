#ifndef MINIDSL_GRAMMAR_H
#define MINIDSL_GRAMMAR_H

#include <stddef.h>

#include "util.h"

#define NOT_A_NONTERMINAL ((size_t)-1)

/* Symbols are interned strings; "ε" and "$" are interned as well, so the
   sets below behave like the Python sets of strings. */

typedef struct {
    size_t number; /* 1-based */
    size_t left;
    size_t *right;
    size_t count;  /* 0 for an ε-production */
} CfgProduction;

typedef struct {
    char **symbols;
    size_t symbol_count, symbol_cap;
    StrMap ids;
    size_t *nonterminal_index; /* per symbol; NOT_A_NONTERMINAL for others */

    CfgProduction *productions;
    size_t production_count;

    size_t start;
    size_t *nonterminals;
    size_t nonterminal_count;
    size_t *terminals;
    size_t terminal_count;

    size_t epsilon; /* "ε" */
    size_t end;     /* "$" */
} Cfg;

/* ContextFreeGrammar.load: returns 0, or 1 with *error = str(exception). */
int cfg_load(const char *path, Cfg *g, char **error);
void cfg_free(Cfg *g);

int cfg_is_nonterminal(const Cfg *g, size_t symbol);
/* Looks up a symbol by name; returns 0 if the string is not a grammar symbol. */
int cfg_lookup(const Cfg *g, const char *name, size_t *symbol);
/* str(Production): "(n) A -> X Y" or "(n) A -> ε" */
void cfg_production_string(const Cfg *g, const CfgProduction *p, StrBuf *out);

#endif
