#ifndef MINIDSL_LL1_TABLE_H
#define MINIDSL_LL1_TABLE_H

#include <stddef.h>

#include "first_follow.h"
#include "grammar.h"

/* A cell entry: a production index (0-based) or one of these. */
#define ENTRY_POP ((size_t)-1)
#define ENTRY_ACCEPT ((size_t)-2)
#define ENTRY_NONE ((size_t)-3)

typedef struct {
    size_t *data; /* the entries, in insertion order */
    size_t len, cap;
} Cell;

typedef struct {
    const Cfg *grammar;
    size_t size;  /* number of symbols; cells are indexed [row * size + column] */
    Cell *cells;
    size_t *order; /* cell keys in creation order (dict order of _cells) */
    size_t order_len, order_cap;
} LL1Table;

void ll1_build(LL1Table *table, const Cfg *grammar, const FirstFollow *ff);
void ll1_free(LL1Table *table);
/* LL1Table.get: the first entry of M(row, column) or ENTRY_NONE. */
size_t ll1_get(const LL1Table *table, size_t row, size_t column);
/* str(NotLL1Error(table)) if the table has conflicts (returns 1), else 0. */
int ll1_conflicts(const LL1Table *table, char **message);

#endif
