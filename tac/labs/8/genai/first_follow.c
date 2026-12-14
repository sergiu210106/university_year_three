#include "first_follow.h"

#include <stdlib.h>
#include <string.h>

int bitset_has(const uint64_t *set, size_t bit)
{
    return (int)((set[bit / 64] >> (bit % 64)) & 1u);
}

void bitset_add(uint64_t *set, size_t bit)
{
    set[bit / 64] |= (uint64_t)1 << (bit % 64);
}

static void bitset_remove(uint64_t *set, size_t bit)
{
    set[bit / 64] &= ~((uint64_t)1 << (bit % 64));
}

static size_t column_words(const FirstFollow *ff)
{
    return ff->grammar->nonterminal_count * ff->words;
}

const uint64_t *ff_set(const FirstFollow *ff, const uint64_t *column, size_t nonterminal)
{
    return column + ff->grammar->nonterminal_index[nonterminal] * ff->words;
}

static uint64_t *set_of(const FirstFollow *ff, uint64_t *column, size_t nonterminal)
{
    return column + ff->grammar->nonterminal_index[nonterminal] * ff->words;
}

static uint64_t *column_copy(const FirstFollow *ff, const uint64_t *column)
{
    uint64_t *copy = xcalloc(column_words(ff), sizeof *copy);
    if (column)
        memcpy(copy, column, column_words(ff) * sizeof *copy);
    return copy;
}

static void push_column(uint64_t ***columns, size_t *count, size_t *cap, uint64_t *column)
{
    if (*count == *cap)
        *columns = vec_grow(*columns, cap, sizeof **columns);
    (*columns)[(*count)++] = column;
}

static int is_empty(const FirstFollow *ff, const uint64_t *set)
{
    for (size_t w = 0; w < ff->words; w++)
        if (set[w])
            return 0;
    return 1;
}

/* FirstFollow._concatenate of _first_of_symbol(x, column) for x in symbols. */
static void concatenate(const FirstFollow *ff, const uint64_t *column, const size_t *symbols,
                        size_t count, uint64_t *out)
{
    const Cfg *g = ff->grammar;
    memset(out, 0, ff->words * sizeof *out);
    for (size_t i = 0; i < count; i++) {
        size_t x = symbols[i];
        int has_epsilon;
        if (cfg_is_nonterminal(g, x)) {
            const uint64_t *set = ff_set(ff, column, x);
            for (size_t w = 0; w < ff->words; w++)
                out[w] |= set[w];
            bitset_remove(out, g->epsilon);
            has_epsilon = bitset_has(set, g->epsilon);
        } else {
            if (x != g->epsilon)
                bitset_add(out, x);
            has_epsilon = x == g->epsilon;
        }
        if (!has_epsilon)
            return;
    }
    bitset_add(out, g->epsilon);
}

void ff_first_of(const FirstFollow *ff, const size_t *symbols, size_t count, uint64_t *out)
{
    concatenate(ff, ff->first, symbols, count, out);
}

static void compute_first(FirstFollow *ff, uint64_t *scratch)
{
    const Cfg *g = ff->grammar;
    size_t cap = 0;
    uint64_t *column = column_copy(ff, NULL);

    for (size_t i = 0; i < g->production_count; i++) {
        const CfgProduction *p = &g->productions[i];
        if (p->count == 0)
            bitset_add(set_of(ff, column, p->left), g->epsilon);
        else if (!cfg_is_nonterminal(g, p->right[0]))
            bitset_add(set_of(ff, column, p->left), p->right[0]);
    }
    push_column(&ff->first_columns, &ff->first_count, &cap, column);

    for (;;) {
        const uint64_t *previous = ff->first_columns[ff->first_count - 1];
        uint64_t *current = column_copy(ff, previous);
        for (size_t i = 0; i < g->production_count; i++) {
            const CfgProduction *p = &g->productions[i];
            int skip = 0;
            for (size_t k = 0; k < p->count && !skip; k++)
                if (cfg_is_nonterminal(g, p->right[k])
                    && is_empty(ff, ff_set(ff, previous, p->right[k])))
                    skip = 1;
            if (skip)
                continue;
            concatenate(ff, previous, p->right, p->count, scratch);
            uint64_t *target = set_of(ff, current, p->left);
            for (size_t w = 0; w < ff->words; w++)
                target[w] |= scratch[w];
        }
        push_column(&ff->first_columns, &ff->first_count, &cap, current);
        if (memcmp(current, previous, column_words(ff) * sizeof *current) == 0)
            break;
    }
    ff->first = ff->first_columns[ff->first_count - 1];
}

static void compute_follow(FirstFollow *ff, uint64_t *scratch)
{
    const Cfg *g = ff->grammar;
    size_t cap = 0;
    uint64_t *column = column_copy(ff, NULL);
    bitset_add(set_of(ff, column, g->start), g->epsilon);
    push_column(&ff->follow_columns, &ff->follow_count, &cap, column);

    for (;;) {
        const uint64_t *previous = ff->follow_columns[ff->follow_count - 1];
        uint64_t *current = column_copy(ff, previous);
        for (size_t i = 0; i < g->production_count; i++) {
            const CfgProduction *p = &g->productions[i];
            for (size_t k = 0; k < p->count; k++) {
                size_t symbol = p->right[k];
                if (!cfg_is_nonterminal(g, symbol))
                    continue;
                ff_first_of(ff, p->right + k + 1, p->count - k - 1, scratch);
                uint64_t *target = set_of(ff, current, symbol);
                for (size_t a = 0; a < g->symbol_count; a++) {
                    if (!bitset_has(scratch, a))
                        continue;
                    if (a == g->epsilon) {
                        const uint64_t *source = ff_set(ff, previous, p->left);
                        for (size_t w = 0; w < ff->words; w++)
                            target[w] |= source[w];
                    } else {
                        bitset_add(target, a);
                    }
                }
            }
        }
        push_column(&ff->follow_columns, &ff->follow_count, &cap, current);
        if (memcmp(current, previous, column_words(ff) * sizeof *current) == 0)
            break;
    }
    ff->follow = ff->follow_columns[ff->follow_count - 1];
}

void ff_compute(FirstFollow *ff, const Cfg *grammar)
{
    memset(ff, 0, sizeof *ff);
    ff->grammar = grammar;
    ff->words = (grammar->symbol_count + 63) / 64;
    uint64_t *scratch = xcalloc(ff->words, sizeof *scratch);
    compute_first(ff, scratch);
    compute_follow(ff, scratch);
    free(scratch);
}

void ff_free(FirstFollow *ff)
{
    for (size_t i = 0; i < ff->first_count; i++)
        free(ff->first_columns[i]);
    free(ff->first_columns);
    for (size_t i = 0; i < ff->follow_count; i++)
        free(ff->follow_columns[i]);
    free(ff->follow_columns);
    memset(ff, 0, sizeof *ff);
}
