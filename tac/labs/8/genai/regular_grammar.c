#include "regular_grammar.h"

#include <stdlib.h>
#include <string.h>

/* ---- words (str.split() of one line) --------------------------------- */

typedef struct {
    char *text;
    uint32_t *cps;
    size_t count; /* len() of the word */
} Word;

typedef struct {
    Word *data;
    size_t len, cap;
} WordVec;

typedef struct {
    uint32_t *data;
    size_t len, cap;
} CpVec;

static void split_words(const char *line, size_t n, WordVec *words)
{
    size_t i = 0;
    uint32_t cp;
    while (i < n) {
        size_t len = utf8_decode_at(line, n, i, &cp);
        if (py_isspace(cp)) {
            i += len;
            continue;
        }
        size_t start = i;
        CpVec cps = {.data = NULL, .len = 0, .cap = 0};
        while (i < n) {
            len = utf8_decode_at(line, n, i, &cp);
            if (py_isspace(cp))
                break;
            VEC_PUSH(cps, cp);
            i += len;
        }
        Word word;
        word.text = xstrndup(line + start, i - start);
        word.cps = cps.data;
        word.count = cps.len;
        VEC_PUSH(*words, word);
    }
}

static void words_free(WordVec *words)
{
    for (size_t i = 0; i < words->len; i++) {
        free(words->data[i].text);
        free(words->data[i].cps);
    }
    free(words->data);
}

/* ---- grammar objects ------------------------------------------------- */

static RegularGrammar *rg_new(char *name)
{
    RegularGrammar *g = xcalloc(1, sizeof *g);
    g->name = name;
    return g;
}

static void rg_free(RegularGrammar *g)
{
    for (size_t i = 0; i < g->classes.len; i++) {
        free(g->classes.data[i].name);
        free(g->classes.data[i].chars);
    }
    free(g->classes.data);
    for (size_t i = 0; i < g->productions.len; i++) {
        free(g->productions.data[i].left);
        free(g->productions.data[i].right);
    }
    free(g->productions.data);
    free(g->name);
    free(g->start);
    free(g);
}

void rg_set_free(RegularGrammarSet *set)
{
    for (size_t i = 0; i < set->len; i++)
        rg_free(set->data[i]);
    free(set->data);
    set->data = NULL;
    set->len = set->cap = 0;
}

RegularGrammar *rg_find(const RegularGrammarSet *set, const char *name)
{
    for (size_t i = 0; i < set->len; i++)
        if (strcmp(set->data[i]->name, name) == 0)
            return set->data[i];
    return NULL;
}

static CharClass *find_class(RegularGrammar *g, const char *name)
{
    for (size_t i = 0; i < g->classes.len; i++)
        if (strcmp(g->classes.data[i].name, name) == 0)
            return &g->classes.data[i];
    return NULL;
}

static char *message_with_repr(const char *prefix, const char *text)
{
    StrBuf b;
    sb_init(&b);
    sb_puts(&b, prefix);
    sb_repr(&b, text, strlen(text));
    return sb_take(&b);
}

/* RegularGrammar.add_class */
static char *add_class(RegularGrammar *g, const Word *name, const Word *items, size_t count)
{
    CpVec chars = {.data = NULL, .len = 0, .cap = 0};
    for (size_t i = 0; i < count; i++) {
        const Word *item = &items[i];
        if (strcmp(item->text, "space") == 0) {
            VEC_PUSH(chars, (uint32_t)' ');
        } else if (item->count == 4 && item->cps[1] == '.' && item->cps[2] == '.') {
            for (uint32_t c = item->cps[0]; c <= item->cps[3]; c++)
                VEC_PUSH(chars, c);
        } else if (item->count == 1) {
            VEC_PUSH(chars, item->cps[0]);
        } else {
            free(chars.data);
            return message_with_repr("bad class item ", item->text);
        }
    }
    CharClass *existing = find_class(g, name->text);
    if (existing) {
        free(existing->chars);
        existing->chars = chars.data;
        existing->count = chars.len;
    } else {
        CharClass cls;
        cls.name = xstrdup(name->text);
        cls.chars = chars.data;
        cls.count = chars.len;
        VEC_PUSH(g->classes, cls);
    }
    return NULL;
}

static void add_production(RegularGrammar *g, const char *left, uint32_t symbol, const char *right)
{
    RgProduction p;
    p.left = xstrdup(left);
    p.symbol = symbol;
    p.right = right ? xstrdup(right) : NULL;
    VEC_PUSH(g->productions, p);
}

/* RegularGrammar.add_rule */
static char *add_rule(RegularGrammar *g, const char *left, const Word *alternative, size_t count)
{
    if (count == 0 || count > 2) {
        StrBuf b;
        sb_init(&b);
        sb_puts(&b, "bad alternative [");
        for (size_t i = 0; i < count; i++) {
            if (i)
                sb_puts(&b, ", ");
            sb_repr(&b, alternative[i].text, strlen(alternative[i].text));
        }
        sb_putc(&b, ']');
        return sb_take(&b);
    }
    const Word *symbol = &alternative[0];
    const char *right = count == 2 ? alternative[1].text : NULL;
    CharClass *cls = find_class(g, symbol->text);
    if (!cls && symbol->count != 1)
        return message_with_repr("unknown symbol ", symbol->text);
    if (cls) {
        for (size_t i = 0; i < cls->count; i++)
            add_production(g, left, cls->chars[i], right);
    } else {
        add_production(g, left, symbol->cps[0], right);
    }
    return NULL;
}

static int is_bracket(char c)
{
    return c == '[' || c == ']';
}

/* The body of the try block of RegularGrammar.load for one non-empty line. */
static char *process_line(RegularGrammarSet *set, RegularGrammar **current,
                          const WordVec *wordvec, const char *line, size_t n)
{
    const Word *words = wordvec->data;
    size_t count = wordvec->len;

    if (words[0].text[0] == '[') {
        const char *t = words[0].text;
        size_t b = 0, e = strlen(t);
        while (b < e && is_bracket(t[b]))
            b++;
        while (e > b && is_bracket(t[e - 1]))
            e--;
        RegularGrammar *g = rg_new(xstrndup(t + b, e - b));
        int replaced = 0;
        for (size_t i = 0; i < set->len; i++) {
            if (strcmp(set->data[i]->name, g->name) == 0) {
                rg_free(set->data[i]);
                set->data[i] = g;
                replaced = 1;
                break;
            }
        }
        if (!replaced)
            VEC_PUSH(*set, g);
        *current = g;
        return NULL;
    }
    if (!*current)
        return xstrdup("line outside a [section]");

    RegularGrammar *g = *current;
    if (strcmp(words[0].text, "start") == 0 && count == 2) {
        free(g->start);
        g->start = xstrdup(words[1].text);
        return NULL;
    }
    if (count > 2 && strcmp(words[1].text, "=") == 0)
        return add_class(g, &words[0], words + 2, count - 2);
    if (count > 2 && strcmp(words[1].text, "->") == 0) {
        size_t alternative = 2;
        for (size_t i = 2; i <= count; i++) {
            if (i == count || strcmp(words[i].text, "|") == 0) {
                char *error = add_rule(g, words[0].text, words + alternative, i - alternative);
                if (error)
                    return error;
                alternative = i + 1;
            }
        }
        return NULL;
    }

    size_t b, e;
    utf8_strip(line, n, &b, &e);
    StrBuf message;
    sb_init(&message);
    sb_puts(&message, "cannot parse ");
    sb_repr(&message, line + b, e - b);
    return sb_take(&message);
}

int rg_load(const char *path, RegularGrammarSet *out, char **error)
{
    char *data;
    size_t n;

    out->data = NULL;
    out->len = out->cap = 0;

    int status = read_file(path, &data, &n);
    if (status) {
        *error = os_error(status, path);
        return 1;
    }
    if (!utf8_check(data, n, error)) {
        free(data);
        return 1;
    }
    n = universal_newlines(data, n);

    RegularGrammar *current = NULL;
    StrBuf message;
    sb_init(&message);
    size_t number = 0, position = 0;
    int failed = 0;

    while (position < n && !failed) {
        size_t end = position;
        while (end < n && data[end] != '\n')
            end++;
        if (end < n)
            end++; /* the line keeps its "\n" */
        number++;

        WordVec words = {.data = NULL, .len = 0, .cap = 0};
        split_words(data + position, end - position, &words);
        char *inner = NULL;
        if (words.len)
            inner = process_line(out, &current, &words, data + position, end - position);
        words_free(&words);

        if (inner) {
            sb_puts(&message, path);
            sb_putc(&message, ':');
            sb_put_size(&message, number);
            sb_puts(&message, ": ");
            sb_puts(&message, inner);
            free(inner);
            failed = 1;
        }
        position = end;
    }
    free(data);

    for (size_t i = 0; i < out->len && !failed; i++) {
        if (!out->data[i]->start) {
            sb_puts(&message, path);
            sb_puts(&message, ": [");
            sb_puts(&message, out->data[i]->name);
            sb_puts(&message, "] has no start symbol");
            failed = 1;
        }
    }

    if (failed) {
        rg_set_free(out);
        *error = sb_take(&message);
        return 1;
    }
    sb_free(&message);
    return 0;
}

/* ---- finite automaton -------------------------------------------------- */

static size_t intern_state(FiniteAutomaton *fa, const char *name)
{
    size_t *found = map_find(&fa->ids, name, strlen(name));
    if (found)
        return *found;
    char *copy = xstrdup(name);
    if (fa->state_count == fa->state_cap)
        fa->states = vec_grow(fa->states, &fa->state_cap, sizeof *fa->states);
    fa->states[fa->state_count] = copy;
    map_insert(&fa->ids, copy, strlen(copy), fa->state_count, NULL);
    return fa->state_count++;
}

static int compare_transitions(const void *a, const void *b)
{
    const Transition *x = a, *y = b;
    if (x->from != y->from)
        return x->from < y->from ? -1 : 1;
    if (x->symbol != y->symbol)
        return x->symbol < y->symbol ? -1 : 1;
    if (x->to != y->to)
        return x->to < y->to ? -1 : 1;
    return 0;
}

void fa_from_grammar(FiniteAutomaton *fa, const RegularGrammar *grammar)
{
    memset(fa, 0, sizeof *fa);
    map_init(&fa->ids);
    fa->initial = intern_state(fa, grammar->start);
    fa->final_state = intern_state(fa, "F");

    size_t count = grammar->productions.len;
    fa->delta = xmalloc((count ? count : 1) * sizeof *fa->delta);
    for (size_t i = 0; i < count; i++) {
        const RgProduction *p = &grammar->productions.data[i];
        fa->delta[i].from = intern_state(fa, p->left);
        fa->delta[i].symbol = p->symbol;
        fa->delta[i].to = p->right ? intern_state(fa, p->right) : fa->final_state;
    }
    qsort(fa->delta, count, sizeof *fa->delta, compare_transitions);

    size_t unique = 0;
    for (size_t i = 0; i < count; i++)
        if (unique == 0 || compare_transitions(&fa->delta[unique - 1], &fa->delta[i]) != 0)
            fa->delta[unique++] = fa->delta[i];
    fa->delta_count = unique;

    size_t states = fa->state_count;
    fa->first = xcalloc(states + 1, sizeof *fa->first);
    for (size_t i = 0; i < unique; i++)
        fa->first[fa->delta[i].from + 1]++;
    for (size_t s = 0; s < states; s++)
        fa->first[s + 1] += fa->first[s];

    fa->current = xmalloc(states * sizeof *fa->current);
    fa->next = xmalloc(states * sizeof *fa->next);
    fa->mark = xcalloc(states, sizeof *fa->mark);
    fa->stamp = 0;
}

int fa_longest_prefix(FiniteAutomaton *fa, const char *source, size_t n, size_t start,
                      size_t *end, size_t *end_chars)
{
    size_t live = 1, chars = 0, position = start;
    int found = 0;
    fa->current[0] = fa->initial;

    while (position < n) {
        uint32_t cp;
        size_t len = utf8_decode_at(source, n, position, &cp);
        size_t count = 0;
        fa->stamp++;

        for (size_t k = 0; k < live; k++) {
            size_t state = fa->current[k];
            size_t lo = fa->first[state], hi = fa->first[state + 1];
            size_t limit = hi;
            while (lo < hi) {
                size_t mid = lo + (hi - lo) / 2;
                if (fa->delta[mid].symbol < cp)
                    lo = mid + 1;
                else
                    hi = mid;
            }
            for (size_t j = lo; j < limit && fa->delta[j].symbol == cp; j++) {
                size_t target = fa->delta[j].to;
                if (fa->mark[target] != fa->stamp) {
                    fa->mark[target] = fa->stamp;
                    fa->next[count++] = target;
                }
            }
        }
        if (count == 0)
            break;

        size_t *swap = fa->current;
        fa->current = fa->next;
        fa->next = swap;
        live = count;
        position += len;
        chars++;

        if (fa->mark[fa->final_state] == fa->stamp) {
            found = 1;
            *end = position;
            *end_chars = chars;
        }
    }
    return found;
}

void fa_free(FiniteAutomaton *fa)
{
    for (size_t i = 0; i < fa->state_count; i++)
        free(fa->states[i]);
    free(fa->states);
    map_free(&fa->ids);
    free(fa->delta);
    free(fa->first);
    free(fa->current);
    free(fa->next);
    free(fa->mark);
    memset(fa, 0, sizeof *fa);
}
