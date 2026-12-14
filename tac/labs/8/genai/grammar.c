#include "grammar.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    size_t begin, end;
} Span;

typedef struct {
    Span *data;
    size_t len, cap;
} SpanVec;

typedef struct {
    char *left;
    char **right;
    size_t count;
} Rule;

typedef struct {
    Rule *data;
    size_t len, cap;
} RuleVec;

/* str.split() of text[begin, end): spans relative to text. */
static void split_whitespace(const char *text, size_t begin, size_t end, SpanVec *out)
{
    size_t i = begin;
    uint32_t cp;
    out->len = 0;
    while (i < end) {
        size_t len = utf8_decode_at(text, end, i, &cp);
        if (py_isspace(cp)) {
            i += len;
            continue;
        }
        Span span = {.begin = i, .end = i};
        while (i < end) {
            len = utf8_decode_at(text, end, i, &cp);
            if (py_isspace(cp))
                break;
            i += len;
        }
        span.end = i;
        VEC_PUSH(*out, span);
    }
}

static int is_line_break(uint32_t cp)
{
    return cp == '\n' || cp == '\r' || cp == 0x0B || cp == 0x0C || cp == 0x1C || cp == 0x1D
           || cp == 0x1E || cp == 0x85 || cp == 0x2028 || cp == 0x2029;
}

static int starts_with(const char *text, size_t n, size_t at, const char *prefix)
{
    size_t k = strlen(prefix);
    return at + k <= n && memcmp(text + at, prefix, k) == 0;
}

/* _RULE_SEPARATOR = \s(?:->|::=)\s : leftmost match in padded[0, n). */
static int find_separator(const char *padded, size_t n, size_t *match_begin, size_t *match_end)
{
    uint32_t cp;
    for (size_t k = 0; k < n;) {
        size_t len = utf8_decode_at(padded, n, k, &cp);
        if (py_isspace(cp)) {
            size_t after = k + len, arrow = 0;
            if (starts_with(padded, n, after, "->"))
                arrow = 2;
            else if (starts_with(padded, n, after, "::="))
                arrow = 3;
            if (arrow && after + arrow < n) {
                uint32_t next;
                size_t next_len = utf8_decode_at(padded, n, after + arrow, &next);
                if (py_isspace(next)) {
                    *match_begin = k;
                    *match_end = after + arrow + next_len;
                    return 1;
                }
            }
        }
        k += len;
    }
    return 0;
}

static int span_equals(const char *text, Span s, const char *word)
{
    size_t k = strlen(word);
    return s.end - s.begin == k && memcmp(text + s.begin, word, k) == 0;
}

static char *line_error(size_t number, const char *what)
{
    StrBuf b;
    sb_init(&b);
    sb_puts(&b, "line ");
    sb_put_size(&b, number);
    sb_puts(&b, ": ");
    sb_puts(&b, what);
    return sb_take(&b);
}

/* One line of ContextFreeGrammar.parse; returns an error message or NULL. */
static char *parse_line(const char *line, size_t n, size_t number, RuleVec *rules, SpanVec *words)
{
    StrBuf padded;
    sb_init(&padded);
    sb_putc(&padded, ' ');
    sb_append(&padded, line, n);
    sb_putc(&padded, ' ');
    const char *p = padded.data;
    size_t length = padded.len;

    size_t match_begin = 0, match_end = 0;
    char *error = NULL;
    if (!find_separator(p, length, &match_begin, &match_end)) {
        error = line_error(number, "expected 'A -> alternatives'");
        goto done;
    }
    split_whitespace(p, 0, match_begin, words);
    if (words->len != 1) {
        error = line_error(number, "expected 'A -> alternatives'");
        goto done;
    }
    Span left_span = words->data[0];

    size_t alternative = match_end;
    for (size_t i = match_end; i <= length; i++) {
        if (i < length && p[i] != '|')
            continue;
        split_whitespace(p, alternative, i, words);
        alternative = i + 1;
        if (words->len == 0) {
            error = line_error(number, "empty alternative (use epsilon)");
            goto done;
        }
        int has_epsilon = 0;
        for (size_t k = 0; k < words->len; k++)
            if (span_equals(p, words->data[k], EPSILON_TEXT)
                || span_equals(p, words->data[k], "epsilon"))
                has_epsilon = 1;
        if (has_epsilon && words->len > 1) {
            error = line_error(number, "epsilon cannot be mixed with symbols");
            goto done;
        }

        Rule rule;
        rule.left = xstrndup(p + left_span.begin, left_span.end - left_span.begin);
        rule.count = has_epsilon ? 0 : words->len;
        rule.right = xmalloc((rule.count ? rule.count : 1) * sizeof *rule.right);
        for (size_t k = 0; k < rule.count; k++)
            rule.right[k] = xstrndup(p + words->data[k].begin,
                                     words->data[k].end - words->data[k].begin);
        VEC_PUSH(*rules, rule);
    }

done:
    sb_free(&padded);
    return error;
}

static void rules_free(RuleVec *rules)
{
    for (size_t i = 0; i < rules->len; i++) {
        free(rules->data[i].left);
        for (size_t k = 0; k < rules->data[i].count; k++)
            free(rules->data[i].right[k]);
        free(rules->data[i].right);
    }
    free(rules->data);
}

static size_t intern(Cfg *g, const char *name)
{
    size_t *found = map_find(&g->ids, name, strlen(name));
    if (found)
        return *found;
    char *copy = xstrdup(name);
    if (g->symbol_count == g->symbol_cap)
        g->symbols = vec_grow(g->symbols, &g->symbol_cap, sizeof *g->symbols);
    g->symbols[g->symbol_count] = copy;
    map_insert(&g->ids, copy, strlen(copy), g->symbol_count, NULL);
    return g->symbol_count++;
}

/* ContextFreeGrammar.__init__ */
static void build(Cfg *g, const RuleVec *rules)
{
    g->epsilon = intern(g, EPSILON_TEXT);
    g->end = intern(g, END_MARKER_TEXT);

    g->production_count = rules->len;
    g->productions = xmalloc(rules->len * sizeof *g->productions);
    for (size_t i = 0; i < rules->len; i++) {
        CfgProduction *p = &g->productions[i];
        p->number = i + 1;
        p->left = intern(g, rules->data[i].left);
        p->count = rules->data[i].count;
        p->right = NULL;
    }
    for (size_t i = 0; i < rules->len; i++) {
        CfgProduction *p = &g->productions[i];
        p->right = xmalloc((p->count ? p->count : 1) * sizeof *p->right);
        for (size_t k = 0; k < p->count; k++)
            p->right[k] = intern(g, rules->data[i].right[k]);
    }
    g->start = g->productions[0].left;

    size_t symbols = g->symbol_count;
    g->nonterminal_index = xmalloc(symbols * sizeof *g->nonterminal_index);
    for (size_t s = 0; s < symbols; s++)
        g->nonterminal_index[s] = NOT_A_NONTERMINAL;
    g->nonterminals = xmalloc(symbols * sizeof *g->nonterminals);
    g->terminals = xmalloc(symbols * sizeof *g->terminals);
    g->nonterminal_count = g->terminal_count = 0;

    for (size_t i = 0; i < g->production_count; i++) {
        size_t left = g->productions[i].left;
        if (g->nonterminal_index[left] == NOT_A_NONTERMINAL) {
            g->nonterminal_index[left] = g->nonterminal_count;
            g->nonterminals[g->nonterminal_count++] = left;
        }
    }
    unsigned char *seen = xcalloc(symbols, 1);
    for (size_t i = 0; i < g->production_count; i++) {
        const CfgProduction *p = &g->productions[i];
        for (size_t k = 0; k < p->count; k++) {
            size_t s = p->right[k];
            if (g->nonterminal_index[s] == NOT_A_NONTERMINAL && !seen[s]) {
                seen[s] = 1;
                g->terminals[g->terminal_count++] = s;
            }
        }
    }
    free(seen);
}

static char *prefixed(const char *path, const char *message)
{
    StrBuf b;
    sb_init(&b);
    sb_puts(&b, path);
    sb_puts(&b, ": ");
    sb_puts(&b, message);
    return sb_take(&b);
}

int cfg_load(const char *path, Cfg *g, char **error)
{
    char *text;
    size_t n;

    memset(g, 0, sizeof *g);
    map_init(&g->ids);

    int status = read_file(path, &text, &n);
    if (status) {
        *error = os_error(status, path);
        return 1;
    }
    if (!utf8_check(text, n, error)) {
        free(text);
        return 1;
    }
    n = universal_newlines(text, n);

    RuleVec rules = {.data = NULL, .len = 0, .cap = 0};
    SpanVec words = {.data = NULL, .len = 0, .cap = 0};
    char *message = NULL;
    size_t number = 0, position = 0;

    /* str.splitlines() */
    while (position < n && !message) {
        size_t end = position, next = n;
        uint32_t cp;
        while (end < n) {
            size_t len = utf8_decode_at(text, n, end, &cp);
            if (is_line_break(cp)) {
                next = end + len;
                if (cp == '\r' && next < n && text[next] == '\n')
                    next++;
                break;
            }
            end += len;
        }
        number++;

        size_t b, e;
        utf8_strip(text + position, end - position, &b, &e);
        const char *line = text + position + b;
        if (e > b && line[0] != '#')
            message = parse_line(line, e - b, number, &rules, &words);
        position = next;
    }
    free(text);
    free(words.data);

    if (!message && rules.len == 0)
        message = xstrdup("the grammar has no productions");
    if (message) {
        *error = prefixed(path, message);
        free(message);
        rules_free(&rules);
        map_free(&g->ids);
        return 1;
    }
    build(g, &rules);
    rules_free(&rules);
    return 0;
}

void cfg_free(Cfg *g)
{
    for (size_t i = 0; i < g->symbol_count; i++)
        free(g->symbols[i]);
    free(g->symbols);
    map_free(&g->ids);
    free(g->nonterminal_index);
    for (size_t i = 0; i < g->production_count; i++)
        free(g->productions[i].right);
    free(g->productions);
    free(g->nonterminals);
    free(g->terminals);
    memset(g, 0, sizeof *g);
}

int cfg_is_nonterminal(const Cfg *g, size_t symbol)
{
    return g->nonterminal_index[symbol] != NOT_A_NONTERMINAL;
}

int cfg_lookup(const Cfg *g, const char *name, size_t *symbol)
{
    const size_t *found = map_find(&g->ids, name, strlen(name));
    if (!found)
        return 0;
    *symbol = *found;
    return 1;
}

void cfg_production_string(const Cfg *g, const CfgProduction *p, StrBuf *out)
{
    sb_putc(out, '(');
    sb_put_size(out, p->number);
    sb_puts(out, ") ");
    sb_puts(out, g->symbols[p->left]);
    sb_puts(out, " -> ");
    if (p->count == 0)
        sb_puts(out, EPSILON_TEXT);
    for (size_t k = 0; k < p->count; k++) {
        if (k)
            sb_putc(out, ' ');
        sb_puts(out, g->symbols[p->right[k]]);
    }
}
