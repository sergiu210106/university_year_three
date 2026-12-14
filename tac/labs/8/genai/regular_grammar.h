#ifndef MINIDSL_REGULAR_GRAMMAR_H
#define MINIDSL_REGULAR_GRAMMAR_H

#include <stddef.h>
#include <stdint.h>

#include "util.h"

/* A regular grammar section of grammar.txt, e.g. [identifier]. */

typedef struct {
    char *name;
    uint32_t *chars;
    size_t count;
} CharClass;

typedef struct {
    char *left;
    uint32_t symbol;
    char *right; /* NULL for A -> a */
} RgProduction;

typedef struct {
    char *name;
    char *start;
    struct { CharClass *data; size_t len, cap; } classes;
    struct { RgProduction *data; size_t len, cap; } productions;
} RegularGrammar;

typedef struct {
    RegularGrammar **data; /* in dict insertion order */
    size_t len, cap;
} RegularGrammarSet;

/* RegularGrammar.load: returns 0, or 1 with *error set to str(exception). */
int rg_load(const char *path, RegularGrammarSet *out, char **error);
RegularGrammar *rg_find(const RegularGrammarSet *set, const char *name);
void rg_set_free(RegularGrammarSet *set);

/* FiniteAutomaton.from_grammar: an NFA over code points. */

typedef struct {
    size_t from;
    uint32_t symbol;
    size_t to;
} Transition;

typedef struct {
    char **states;
    size_t state_count, state_cap;
    StrMap ids;
    size_t initial;
    size_t final_state; /* the state "F" */
    Transition *delta;  /* sorted by (from, symbol, to), without duplicates */
    size_t delta_count;
    size_t *first;      /* transitions of state s: delta[first[s] .. first[s+1]) */
    size_t *current, *next, *mark;
    size_t stamp;
} FiniteAutomaton;

void fa_from_grammar(FiniteAutomaton *fa, const RegularGrammar *grammar);
/* Scanner.longest_prefix: returns 1 and the end (byte offset and number of
   code points read) of the longest accepted prefix starting at byte start. */
int fa_longest_prefix(FiniteAutomaton *fa, const char *source, size_t n, size_t start,
                      size_t *end, size_t *end_chars);
void fa_free(FiniteAutomaton *fa);

#endif
