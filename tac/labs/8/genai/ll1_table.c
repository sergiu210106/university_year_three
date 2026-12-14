#include "ll1_table.h"

#include <stdlib.h>
#include <string.h>

static void add(LL1Table *table, size_t row, size_t column, size_t entry)
{
    size_t key = row * table->size + column;
    Cell *cell = &table->cells[key];
    if (cell->cap == 0) {
        /* defaultdict creates the cell here */
        VEC_PUSH(*cell, entry);
        if (table->order_len == table->order_cap)
            table->order = vec_grow(table->order, &table->order_cap, sizeof *table->order);
        table->order[table->order_len++] = key;
        return;
    }
    for (size_t i = 0; i < cell->len; i++)
        if (cell->data[i] == entry)
            return;
    VEC_PUSH(*cell, entry);
}

void ll1_build(LL1Table *table, const Cfg *grammar, const FirstFollow *ff)
{
    memset(table, 0, sizeof *table);
    table->grammar = grammar;
    table->size = grammar->symbol_count;
    table->cells = xcalloc(table->size * table->size, sizeof *table->cells);

    uint64_t *first = xcalloc(ff->words, sizeof *first);
    for (size_t i = 0; i < grammar->production_count; i++) {
        const CfgProduction *p = &grammar->productions[i];
        ff_first_of(ff, p->right, p->count, first);
        for (size_t a = 0; a < grammar->symbol_count; a++)
            if (a != grammar->epsilon && bitset_has(first, a))
                add(table, p->left, a, i);
        if (bitset_has(first, grammar->epsilon)) {
            const uint64_t *follow = ff_set(ff, ff->follow, p->left);
            for (size_t b = 0; b < grammar->symbol_count; b++)
                if (bitset_has(follow, b))
                    add(table, p->left, b == grammar->epsilon ? grammar->end : b, i);
        }
    }
    free(first);

    for (size_t t = 0; t < grammar->terminal_count; t++)
        add(table, grammar->terminals[t], grammar->terminals[t], ENTRY_POP);
    add(table, grammar->end, grammar->end, ENTRY_ACCEPT);
}

void ll1_free(LL1Table *table)
{
    for (size_t i = 0; i < table->size * table->size; i++)
        free(table->cells[i].data);
    free(table->cells);
    free(table->order);
    memset(table, 0, sizeof *table);
}

size_t ll1_get(const LL1Table *table, size_t row, size_t column)
{
    const Cell *cell = &table->cells[row * table->size + column];
    return cell->len ? cell->data[0] : ENTRY_NONE;
}

int ll1_conflicts(const LL1Table *table, char **message)
{
    const Cfg *g = table->grammar;
    StrBuf b;
    int found = 0;
    sb_init(&b);
    sb_puts(&b, "the grammar is not LL(1), conflicts:\n");
    for (size_t k = 0; k < table->order_len; k++) {
        size_t key = table->order[k];
        const Cell *cell = &table->cells[key];
        if (cell->len < 2)
            continue;
        if (found)
            sb_putc(&b, '\n');
        found = 1;
        sb_puts(&b, "M(");
        sb_puts(&b, g->symbols[key / table->size]);
        sb_puts(&b, ", ");
        sb_puts(&b, g->symbols[key % table->size]);
        sb_puts(&b, ") = ");
        for (size_t i = 0; i < cell->len; i++) {
            if (i)
                sb_puts(&b, " / ");
            if (cell->data[i] == ENTRY_POP)
                sb_puts(&b, "pop");
            else if (cell->data[i] == ENTRY_ACCEPT)
                sb_puts(&b, "acc");
            else
                cfg_production_string(g, &g->productions[cell->data[i]], &b);
        }
    }
    if (!found) {
        sb_free(&b);
        return 0;
    }
    *message = sb_take(&b);
    return 1;
}
