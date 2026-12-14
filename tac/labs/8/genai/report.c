#include "report.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t node;
    uint32_t father; /* preorder index of the father, 0 for the root */
    int last;        /* no next sibling */
} Visit;

typedef struct {
    Visit *data;
    size_t len, cap;
} VisitVec;

static void put_text(FILE *out, const char *text)
{
    fputs(text, out);
}

static void put_size(FILE *out, size_t value)
{
    char digits[24];
    size_t n = sizeof digits;
    do {
        digits[--n] = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    fwrite(digits + n, 1, sizeof digits - n, out);
}

static size_t digit_count(size_t value)
{
    size_t n = 1;
    while (value >= 10) {
        value /= 10;
        n++;
    }
    return n;
}

static void put_repeat(FILE *out, char c, size_t count)
{
    for (size_t i = 0; i < count; i++)
        fputc(c, out);
}

static void put_productions(FILE *out, const ParseResult *result)
{
    put_text(out, "Productions: ");
    if (result->production_count == 0)
        put_text(out, EPSILON_TEXT);
    for (size_t i = 0; i < result->production_count; i++) {
        if (i)
            fputc(' ', out);
        put_size(out, result->productions[i]);
    }
}

/* Derivation.build: the sentential form is the already derived terminal
   prefix followed by a stack whose top is form[cursor]. */
static void put_derivation(FILE *out, const Cfg *g, const ParseResult *result)
{
    StrBuf prefix;
    size_t prefix_count = 0;
    struct { size_t *data; size_t len, cap; } stack = {.data = NULL, .len = 0, .cap = 0};

    sb_init(&prefix);
    VEC_PUSH(stack, g->start);
    put_text(out, "Derivation: ");
    put_text(out, g->symbols[g->start]);

    for (size_t i = 0; i < result->production_count; i++) {
        size_t number = result->productions[i];
        const CfgProduction *p = &g->productions[number - 1];

        while (stack.len && !cfg_is_nonterminal(g, stack.data[stack.len - 1])) {
            if (prefix_count++)
                sb_putc(&prefix, ' ');
            sb_puts(&prefix, g->symbols[stack.data[--stack.len]]);
        }
        if (stack.len == 0)
            break; /* cannot happen for an accepted sequence */
        stack.len--;
        for (size_t k = p->count; k-- > 0;)
            VEC_PUSH(stack, p->right[k]);

        put_text(out, " =(");
        put_size(out, number);
        put_text(out, ")=> ");
        if (prefix_count == 0 && stack.len == 0) {
            put_text(out, EPSILON_TEXT);
            continue;
        }
        if (prefix.len)
            fwrite(prefix.data, 1, prefix.len, out);
        int separate = prefix_count > 0;
        for (size_t k = stack.len; k-- > 0;) {
            if (separate)
                fputc(' ', out);
            put_text(out, g->symbols[stack.data[k]]);
            separate = 1;
        }
    }
    free(stack.data);
    sb_free(&prefix);
}

/* ---- parse tree (ParseTree.format through format_grid) ----------------- */

typedef struct {
    size_t index, info, father, sibling;
} Widths;

static const char *node_info(const Cfg *g, const ParseResult *result, const PifTokens *tokens,
                             uint32_t node)
{
    const Node *n = &result->nodes[node];
    if (n->lexeme != NO_LEXEME)
        return token_lexeme(tokens, n->lexeme);
    return g->symbols[n->symbol];
}

/* Walks the tree in preorder; mode 0 measures the columns, mode 1 prints. */
static void walk_tree(FILE *out, const Cfg *g, const ParseResult *result,
                      const PifTokens *tokens, const uint32_t *index, int mode, Widths *w)
{
    VisitVec stack = {.data = NULL, .len = 0, .cap = 0};
    Visit root = {.node = result->root, .father = 0, .last = 1};
    VEC_PUSH(stack, root);

    while (stack.len) {
        Visit v = stack.data[--stack.len];
        const Node *n = &result->nodes[v.node];
        const char *info = node_info(g, result, tokens, v.node);
        size_t info_length = utf8_length(info, strlen(info));
        size_t sibling = v.last ? 0 : index[v.node + 1];

        if (mode == 0) {
            if (info_length > w->info)
                w->info = info_length;
            if (v.father && digit_count(v.father) > w->father)
                w->father = digit_count(v.father);
            if (sibling && digit_count(sibling) > w->sibling)
                w->sibling = digit_count(sibling);
        } else {
            size_t own = index[v.node];
            put_size(out, own);
            put_repeat(out, ' ', w->index - digit_count(own));
            put_text(out, " | ");
            put_text(out, info);
            put_repeat(out, ' ', w->info - info_length);
            put_text(out, " | ");
            if (v.father) {
                put_size(out, v.father);
                put_repeat(out, ' ', w->father - digit_count(v.father));
            } else {
                fputc('-', out);
                put_repeat(out, ' ', w->father - 1);
            }
            put_text(out, " | ");
            if (sibling)
                put_size(out, sibling);
            else
                fputc('-', out);
            fputc('\n', out);
        }

        for (size_t k = n->child_count; k-- > 0;) {
            Visit child = {.node = n->first_child + (uint32_t)k, .father = index[v.node],
                           .last = k + 1 == n->child_count};
            VEC_PUSH(stack, child);
        }
    }
    free(stack.data);
}

static void put_tree(FILE *out, const Cfg *g, const ParseResult *result, const PifTokens *tokens)
{
    uint32_t *index = xcalloc(result->node_count, sizeof *index);
    struct { uint32_t *data; size_t len, cap; } stack = {.data = NULL, .len = 0, .cap = 0};
    uint32_t counter = 0;

    /* ParseTree._number */
    VEC_PUSH(stack, result->root);
    while (stack.len) {
        uint32_t node = stack.data[--stack.len];
        index[node] = ++counter;
        const Node *n = &result->nodes[node];
        for (uint32_t k = n->child_count; k-- > 0;)
            VEC_PUSH(stack, n->first_child + k);
    }
    free(stack.data);

    Widths w = {.index = 5, .info = 4, .father = 6, .sibling = 7};
    if (digit_count(counter) > w.index)
        w.index = digit_count(counter);
    walk_tree(out, g, result, tokens, index, 0, &w);

    put_text(out, "index");
    put_repeat(out, ' ', w.index - 5);
    put_text(out, " | info");
    put_repeat(out, ' ', w.info - 4);
    put_text(out, " | father");
    put_repeat(out, ' ', w.father - 6);
    put_text(out, " | sibling\n");
    put_repeat(out, '-', w.index);
    put_text(out, "-+-");
    put_repeat(out, '-', w.info);
    put_text(out, "-+-");
    put_repeat(out, '-', w.father);
    put_text(out, "-+-");
    put_repeat(out, '-', w.sibling);
    fputc('\n', out);

    walk_tree(out, g, result, tokens, index, 1, &w);
    free(index);
}

void print_result(FILE *out, const Cfg *grammar, const ParseResult *result,
                  const PifTokens *tokens, int productions_only)
{
    if (!result->accepted) {
        put_text(out, "REJECTED: ");
        put_text(out, result->error);
        fputc('\n', out);
        return;
    }
    put_text(out, "ACCEPTED\n\n");
    put_productions(out, result);
    fputc('\n', out);
    if (productions_only)
        return;
    fputc('\n', out);
    put_derivation(out, grammar, result);
    put_text(out, "\n\nParse tree:\n");
    put_tree(out, grammar, result, tokens);
}
