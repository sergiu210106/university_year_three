#ifndef MINIDSL_FIRST_FOLLOW_H
#define MINIDSL_FIRST_FOLLOW_H

#include <stddef.h>
#include <stdint.h>

#include "grammar.h"

/* Sets of symbols are bitsets of `words` 64-bit words over the symbol ids.
   A column holds one set per nonterminal (indexed by nonterminal_index). */

typedef struct {
    const Cfg *grammar;
    size_t words;

    uint64_t **first_columns; /* F0, F1, ... (the last two are equal) */
    size_t first_count;
    uint64_t **follow_columns; /* L0, L1, ... */
    size_t follow_count;

    const uint64_t *first;  /* the last FIRST column */
    const uint64_t *follow; /* the last FOLLOW column */
} FirstFollow;

void ff_compute(FirstFollow *ff, const Cfg *grammar);
void ff_free(FirstFollow *ff);

/* FIRST of a sequence of symbols (FirstFollow.first_of) into out. */
void ff_first_of(const FirstFollow *ff, const size_t *symbols, size_t count, uint64_t *out);
/* The set of nonterminal A inside a column. */
const uint64_t *ff_set(const FirstFollow *ff, const uint64_t *column, size_t nonterminal);

int bitset_has(const uint64_t *set, size_t bit);
void bitset_add(uint64_t *set, size_t bit);

#endif
