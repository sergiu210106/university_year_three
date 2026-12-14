/* Driver and support code for the bison/flex Mini-DSL parser.
 *
 * Same command line and output as tools/oracle.py (Lab 7's main.py):
 *     minidsl [program] [--out DIR] [--grammars DIR] [--productions-only]
 *
 * 1. flex scans the whole program, collecting tokens and lexical errors (minidsl.l)
 * 2. the tokens become the PIF and the Symbol Table (create_pif in Lab 7), written to DIR
 * 3. bison parses the same tokens from memory (PIF.txt is not read back, unlike Lab 7's
 *    PIFReader); each reduction builds a node (minidsl.y)
 * 4. a preorder walk of the tree gives the string of productions, the leftmost derivation
 *    and the father/sibling table
 * Nothing recurses on the input: the bison stack is on the heap and the walks use stacks. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "support.h"
#include "minidsl.tab.h"

/* ---------- small helpers ---------- */

static void *xmalloc(size_t size) {
    void *p = malloc(size ? size : 1);
    if (!p) { fputs("out of memory\n", stderr); exit(3); }
    return p;
}

static void *xrealloc(void *p, size_t size) {
    p = realloc(p, size ? size : 1);
    if (!p) { fputs("out of memory\n", stderr); exit(3); }
    return p;
}

#define GROW(array, count, capacity)                                          \
    do {                                                                      \
        if ((count) == (capacity)) {                                          \
            (capacity) = (capacity) ? 2 * (capacity) : 64;                    \
            (array) = xrealloc((array), (capacity) * sizeof *(array));        \
        }                                                                     \
    } while (0)

static char *copy(const char *text, size_t length) {
    char *s = xmalloc(length + 1);
    memcpy(s, text, length);
    s[length] = '\0';
    return s;
}

/* Python's repr() of a str (ASCII escapes; other bytes are copied). */
static void put_repr(FILE *out, const char *s, size_t length) {
    int has_single = memchr(s, '\'', length) != NULL;
    int has_double = memchr(s, '"', length) != NULL;
    char quote = has_single && !has_double ? '"' : '\'';
    fputc(quote, out);
    for (size_t k = 0; k < length; k++) {
        unsigned char c = (unsigned char)s[k];
        if (c == '\\' || c == (unsigned char)quote) { fputc('\\', out); fputc(c, out); }
        else if (c == '\t') fputs("\\t", out);
        else if (c == '\n') fputs("\\n", out);
        else if (c == '\r') fputs("\\r", out);
        else if (c < 0x20 || c == 0x7f) fprintf(out, "\\x%02x", c);
        else fputc(c, out);
    }
    fputc(quote, out);
}

/* number of code points, like len() of a Python str */
static size_t display_length(const char *s) {
    size_t n = 0;
    for (; *s; s++)
        if (((unsigned char)*s & 0xC0) != 0x80) n++;
    return n;
}

/* ---------- tokens and lexical errors (filled by minidsl.l) ---------- */

typedef struct {
    char *value;   /* the lexeme */
    int type;      /* bison token number */
} Token;

static Token *tokens;
static size_t token_count, token_capacity;

static char **errors;          /* formatted lexical error messages */
static size_t error_count, error_capacity;

static void add_token(const char *text, int length, int type) {
    GROW(tokens, token_count, token_capacity);
    tokens[token_count].value = copy(text, (size_t)length);
    tokens[token_count].type = type;
    token_count++;
}

/* message is an open_memstream on *buffer; *buffer is set by fclose */
static void add_error(FILE *message, char **buffer) {
    fclose(message);
    GROW(errors, error_count, error_capacity);
    errors[error_count++] = *buffer;
}

static const struct { const char *word; int type; } RESERVED[] = {
    {"INPUT", T_INPUT}, {"OUTPUT", T_OUTPUT}, {"DEF", T_DEF}, {"BEGIN", T_BEGIN},
    {"END", T_END}, {"IF", T_IF}, {"THEN", T_THEN}, {"ELSE", T_ELSE}, {"FOR", T_FOR},
    {"IN", T_IN}, {"PUT", T_PUT}, {"ON", T_ON}, {"MINUTES", T_MINUTES}, {"AND", T_AND},
    {"OR", T_OR}, {"SET", T_SET},
    {"PAN", T_PAN}, {"POT", T_POT}, {"OVEN", T_OVEN}, {"TRAY", T_TRAY},
    {"LOW", T_LOW}, {"MEDIUM", T_MEDIUM}, {"HIGH", T_HIGH},
};

void add_word(const char *text, int length, int line) {
    (void)line;
    for (size_t k = 0; k < sizeof RESERVED / sizeof RESERVED[0]; k++)
        if (strcmp(RESERVED[k].word, text) == 0) {
            add_token(text, length, RESERVED[k].type);
            return;
        }
    add_token(text, length, T_IDENTIFIER);
}

void add_constant(const char *text, int length, int line) {
    (void)line;
    add_token(text, length, text[0] == '"' ? T_STRING : T_NUMBER);
}

void add_symbol(const char *text, int length) {
    static const struct { const char *symbol; int type; } SYMBOLS[] = {
        {"==", T_EQ}, {"!=", T_NE}, {">=", T_GE}, {"<=", T_LE}, {">", T_GT}, {"<", T_LT},
        {"=", T_ASSIGN}, {",", T_COMMA},
    };
    for (size_t k = 0; k < sizeof SYMBOLS / sizeof SYMBOLS[0]; k++)
        if (strcmp(SYMBOLS[k].symbol, text) == 0) {
            add_token(text, length, SYMBOLS[k].type);
            return;
        }
}

void error_at(long offset, int line) {
    char *buffer; size_t size;
    FILE *m = open_memstream(&buffer, &size);
    fprintf(m, "Token invalid la pozitia %ld, linia %d", offset, line);
    add_error(m, &buffer);
}

void error_run(const char *text, int length, int line) {
    char *buffer; size_t size;
    FILE *m = open_memstream(&buffer, &size);
    fputs("Token invalid ", m);
    put_repr(m, text, (size_t)length);
    fprintf(m, " la linia %d", line);
    add_error(m, &buffer);
}

void error_char(char c, int line) {
    char *buffer; size_t size;
    FILE *m = open_memstream(&buffer, &size);
    fputs("Caracter invalid ", m);
    put_repr(m, &c, 1);
    fprintf(m, " la linia %d", line);
    add_error(m, &buffer);
}

/* ---------- PIF and Symbol Table (create_pif in Lab 7's main.py) ---------- */

#define ST_BUCKETS 64

/* string -> code, open addressing */
typedef struct { const char *key; int code; } Slot;
static Slot *slots;
static size_t slot_capacity, slot_used;

static size_t hash_string(const char *s) {
    size_t h = 1469598103934665603u;
    for (; *s; s++) h = (h ^ (unsigned char)*s) * 1099511628211u;
    return h;
}

static Slot *find_slot(const char *key) {
    size_t mask = slot_capacity - 1, k = hash_string(key) & mask;
    while (slots[k].key && strcmp(slots[k].key, key) != 0) k = (k + 1) & mask;
    return &slots[k];
}

/* code of value; *is_new tells whether it was seen for the first time */
static int code_of(const char *value, int *is_new) {
    if (2 * (slot_used + 1) > slot_capacity) {
        Slot *old = slots; size_t old_capacity = slot_capacity;
        slot_capacity = slot_capacity ? 2 * slot_capacity : 1024;
        slots = calloc(slot_capacity, sizeof *slots);
        if (!slots) { fputs("out of memory\n", stderr); exit(3); }
        for (size_t k = 0; k < old_capacity; k++)
            if (old[k].key) *find_slot(old[k].key) = old[k];
        free(old);
    }
    Slot *slot = find_slot(value);
    *is_new = slot->key == NULL;
    if (*is_new) {
        slot->key = value;
        slot->code = (int)++slot_used;
    }
    return slot->code;
}

static int in_symbol_table(int type) {
    return type == T_IDENTIFIER || type == T_NUMBER || type == T_STRING;
}

static int st_position(const char *value) {
    unsigned sum = 0;
    for (const unsigned char *p = (const unsigned char *)value; *p; p++) sum += *p;
    return (int)(sum % ST_BUCKETS);
}

static int write_tables(const char *pif_path, const char *st_path) {
    const char **bucket[ST_BUCKETS] = {0};
    size_t bucket_count[ST_BUCKETS] = {0}, bucket_capacity[ST_BUCKETS] = {0};

    FILE *pif = fopen(pif_path, "w");
    if (!pif) return -1;
    fputs("PIF\nCUVANT | POZITIE ST | COD\n", pif);
    for (size_t k = 0; k < token_count; k++) {
        const char *value = tokens[k].value;
        int is_new, code = code_of(value, &is_new);
        if (in_symbol_table(tokens[k].type)) {
            int position = st_position(value);
            if (is_new) {
                GROW(bucket[position], bucket_count[position], bucket_capacity[position]);
                bucket[position][bucket_count[position]++] = value;
            }
            fprintf(pif, "%s | %d | %d\n", value, position, code);
        } else {
            fprintf(pif, "%s | - | %d\n", value, code);
        }
    }
    fclose(pif);

    FILE *st = fopen(st_path, "w");
    if (!st) return -1;
    fputs("SYMBOL TABLE\nHASH | VALORI\n", st);
    for (int position = 0; position < ST_BUCKETS; position++) {
        fprintf(st, "%d | ", position);
        for (size_t k = 0; k < bucket_count[position]; k++)
            fprintf(st, "%s%s", k ? ", " : "", bucket[position][k]);
        fputc('\n', st);
        free(bucket[position]);
    }
    fclose(st);
    return 0;
}

/* ---------- the parse tree (built by the actions in minidsl.y) ---------- */

/* Nonterminal nodes have ids >= 0. A terminal leaf is -(token index + 1). */
typedef struct { int production, first, count; } Node;
static Node *nodes;
static size_t node_count, node_capacity;
static int *children;
static size_t child_count, child_capacity;

int node(int production, int count, const int *kids) {
    GROW(nodes, node_count, node_capacity);
    nodes[node_count] = (Node){production, (int)child_count, count};
    for (int k = 0; k < count; k++) {
        GROW(children, child_count, child_capacity);
        children[child_count++] = kids[k];
    }
    return (int)node_count++;
}

/* the 54 productions of grammars/minidsl_grammar.txt, for the derivation */
static const char *const LEFT[] = {
    "program", "statement_list", "statement_list", "statement", "statement", "statement",
    "statement", "statement", "statement", "statement", "input_st", "output_st",
    "output_value", "output_value", "value", "value", "if_st", "else_pt", "else_pt",
    "conditions", "conditions_rest", "conditions_rest", "condition", "logical", "logical",
    "comparator", "comparator", "comparator", "comparator", "comparator", "comparator",
    "def_st", "for_loop_st", "cook_st", "cookware", "cookware", "cookware", "cookware",
    "heat_level", "heat_level", "heat_level", "put_value", "ass_st", "assign_value",
    "assign_value", "ingredients", "ingredients_rest", "ingredients_rest", "ingredient",
    "amount", "amount", "words", "words_rest", "words_rest",
};
static const char *const RIGHT[][9] = {
    {"statement_list"}, {"statement", "statement_list"}, {0},
    {"input_st"}, {"output_st"}, {"for_loop_st"}, {"if_st"}, {"def_st"}, {"cook_st"}, {"ass_st"},
    {"INPUT", "ingredients"}, {"OUTPUT", "output_value"}, {"value"}, {"STRING"},
    {"IDENTIFIER"}, {"NUMBER"},
    {"IF", "conditions", "THEN", "statement_list", "else_pt", "END"},
    {"ELSE", "statement_list"}, {0}, {"condition", "conditions_rest"},
    {"logical", "conditions"}, {0}, {"value", "comparator", "value"}, {"AND"}, {"OR"},
    {"=="}, {"!="}, {">"}, {"<"}, {">="}, {"<="},
    {"DEF", "IDENTIFIER", "BEGIN", "statement_list", "END"},
    {"FOR", "IDENTIFIER", "IN", "IDENTIFIER", "statement_list", "END"},
    {"PUT", "put_value", "IN", "cookware", "ON", "heat_level", "FOR", "NUMBER", "MINUTES"},
    {"PAN"}, {"POT"}, {"OVEN"}, {"TRAY"}, {"LOW"}, {"MEDIUM"}, {"HIGH"}, {"ingredient"},
    {"SET", "IDENTIFIER", "=", "assign_value"}, {"NUMBER"}, {"ingredients"},
    {"ingredient", "ingredients_rest"}, {",", "ingredients"}, {0}, {"words", "amount"},
    {"NUMBER"}, {0}, {"IDENTIFIER", "words_rest"}, {"IDENTIFIER", "words_rest"}, {0},
};
#define PRODUCTIONS ((int)(sizeof LEFT / sizeof LEFT[0]))

static int right_length(int production) {
    int n = 0;
    while (n < 9 && RIGHT[production - 1][n]) n++;
    return n;
}

static int is_nonterminal(const char *symbol) {
    for (int k = 0; k < PRODUCTIONS; k++)
        if (strcmp(LEFT[k], symbol) == 0) return 1;
    return 0;
}

/* the productions in preorder = the LL(1) string of productions */
static int *preorder_productions(size_t *count) {
    int *out = xmalloc(node_count * sizeof *out);
    int *stack = xmalloc((node_count + 1) * sizeof *stack);
    size_t top = 0, n = 0;
    stack[top++] = (int)node_count - 1;          /* the root is reduced last */
    while (top) {
        Node *x = &nodes[stack[--top]];
        out[n++] = x->production;
        for (int k = x->count - 1; k >= 0; k--)
            if (children[x->first + k] >= 0) stack[top++] = children[x->first + k];
    }
    free(stack);
    *count = n;
    return out;
}

/* Derivation.build(): replace the leftmost nonterminal, print every sentential form.
 * The form is kept as (terminals already fixed) + (stack of the remaining symbols). */
static void print_derivation(const int *productions, size_t count) {
    const char **fixed = xmalloc((child_count + 1) * sizeof *fixed);
    const char **rest = xmalloc((child_count + 2) * sizeof *rest);
    char *nonterminal = xmalloc(child_count + 2);
    size_t fixed_n = 0, rest_n = 0;
    rest[rest_n] = "program"; nonterminal[rest_n++] = 1;

    fputs("Derivation: program", stdout);
    for (size_t k = 0; k < count; k++) {
        int p = productions[k];
        while (rest_n && !nonterminal[rest_n - 1]) fixed[fixed_n++] = rest[--rest_n];
        rest_n--;                                    /* the leftmost nonterminal, LEFT[p-1] */
        for (int j = right_length(p) - 1; j >= 0; j--) {
            rest[rest_n] = RIGHT[p - 1][j];
            nonterminal[rest_n++] = (char)is_nonterminal(RIGHT[p - 1][j]);
        }
        printf(" =(%d)=> ", p);
        if (fixed_n + rest_n == 0) fputs("ε", stdout);
        for (size_t j = 0; j < fixed_n; j++) printf(j ? " %s" : "%s", fixed[j]);
        for (size_t j = rest_n; j-- > 0;) printf(fixed_n || j + 1 < rest_n ? " %s" : "%s", rest[j]);
    }
    fputc('\n', stdout);
    free(fixed); free(rest); free(nonterminal);
}

/* ParseTree: number the nodes in preorder, print index | info | father | sibling */
typedef struct { const char *info; long father, sibling; } Row;

static void print_tree(void) {
    size_t total = node_count + child_count + 1;     /* nodes + leaves + ε leaves bound */
    Row *rows = xmalloc((total + 1) * sizeof *rows);
    long *last_child = xmalloc((total + 1) * sizeof *last_child);
    struct Entry { int id; int epsilon; long father; } *stack = xmalloc((total + 1) * sizeof *stack);
    size_t top = 0, n = 0;
    stack[top++] = (struct Entry){(int)node_count - 1, 0, 0};

    while (top) {
        struct Entry e = stack[--top];
        long row = (long)++n;
        rows[row].father = e.father;
        rows[row].sibling = 0;
        last_child[row] = 0;
        if (e.father) {
            if (last_child[e.father]) rows[last_child[e.father]].sibling = row;
            last_child[e.father] = row;
        }
        if (e.epsilon) { rows[row].info = "ε"; continue; }
        if (e.id < 0) { rows[row].info = tokens[-e.id - 1].value; continue; }
        Node *x = &nodes[e.id];
        rows[row].info = LEFT[x->production - 1];
        if (x->count == 0) stack[top++] = (struct Entry){0, 1, row};
        for (int k = x->count - 1; k >= 0; k--)
            stack[top++] = (struct Entry){children[x->first + k], 0, row};
    }

    size_t w_index = strlen("index"), w_info = strlen("info"), w_father = strlen("father");
    char digits[32];
    for (size_t r = 1; r <= n; r++) {
        size_t len;
        len = (size_t)snprintf(digits, sizeof digits, "%zu", r);
        if (len > w_index) w_index = len;
        len = display_length(rows[r].info);
        if (len > w_info) w_info = len;
        len = rows[r].father ? (size_t)snprintf(digits, sizeof digits, "%ld", rows[r].father) : 1;
        if (len > w_father) w_father = len;
    }
    size_t w_sibling = strlen("sibling");
    for (size_t r = 1; r <= n; r++) {
        size_t len = rows[r].sibling ? (size_t)snprintf(digits, sizeof digits, "%ld", rows[r].sibling) : 1;
        if (len > w_sibling) w_sibling = len;
    }

    #define PAD(text, width) printf("%s%*s", (text), (int)((width) - display_length(text)), "")
    fputs("Parse tree:\n", stdout);
    PAD("index", w_index); fputs(" | ", stdout); PAD("info", w_info); fputs(" | ", stdout);
    PAD("father", w_father); fputs(" | sibling\n", stdout);
    for (size_t k = 0; k < w_index; k++) putchar('-');
    fputs("-+-", stdout);
    for (size_t k = 0; k < w_info; k++) putchar('-');
    fputs("-+-", stdout);
    for (size_t k = 0; k < w_father; k++) putchar('-');
    fputs("-+-", stdout);
    for (size_t k = 0; k < w_sibling; k++) putchar('-');
    putchar('\n');
    for (size_t r = 1; r <= n; r++) {
        char index[32], father[32];
        snprintf(index, sizeof index, "%zu", r);
        if (rows[r].father) snprintf(father, sizeof father, "%ld", rows[r].father);
        else strcpy(father, "-");
        PAD(index, w_index); fputs(" | ", stdout);
        PAD(rows[r].info, w_info); fputs(" | ", stdout);
        PAD(father, w_father); fputs(" | ", stdout);
        if (rows[r].sibling) printf("%ld\n", rows[r].sibling);
        else fputs("-\n", stdout);
    }
    #undef PAD
    free(rows); free(last_child); free(stack);
}

/* ---------- the parser's view of the PIF ---------- */

static size_t next_token;           /* tokens given to bison so far */
static int ended;                   /* bison asked for a token after the last one */
static char *syntax_error;

int yylex(void) {
    if (next_token == token_count) { ended = 1; return 0; }
    yylval = -(int)(next_token + 1);
    return tokens[next_token++].type;
}

void yyerror(const char *message) {
    char *buffer; size_t size;
    FILE *m = open_memstream(&buffer, &size);
    if (strstr(message, "memory exhausted"))
        fputs("syntax error: parser stack exhausted", m);
    else if (ended)
        fputs("syntax error: the sequence ended unexpectedly", m);
    else {
        const Token *t = &tokens[next_token - 1];   /* the lookahead that failed */
        fprintf(m, "syntax error at token %zu: ", next_token);
        put_repr(m, t->value, strlen(t->value));
    }
    fclose(m);
    free(syntax_error);
    syntax_error = buffer;
}

int yyparse(void);

/* ---------- driver ---------- */

typedef struct yy_buffer_state *YY_BUFFER_STATE;
YY_BUFFER_STATE yy_scan_bytes(const char *bytes, int length);
void yy_delete_buffer(YY_BUFFER_STATE buffer);
int yylex_destroy(void);
int flex_lex(void);

static char *join(const char *dir, const char *name) {
    size_t n = strlen(dir);
    char *path = xmalloc(n + strlen(name) + 2);
    if (n == 0) strcpy(path, name);
    else sprintf(path, "%s%s%s", dir, dir[n - 1] == '/' ? "" : "/", name);
    return path;
}

static void make_dirs(const char *dir) {      /* os.makedirs(dir, exist_ok=True) */
    char *path = copy(dir, strlen(dir));
    for (char *p = path + 1; *p; p++)
        if (*p == '/') { *p = '\0'; mkdir(path, 0777); *p = '/'; }
    mkdir(path, 0777);
    free(path);
}

/* the message Python prints for an OSError on open() */
static int print_if_unreadable(const char *path) {
    FILE *f = fopen(path, "r");
    if (f) { fclose(f); return 0; }
    printf("[Errno %d] %s: ", errno, strerror(errno));
    put_repr(stdout, path, strlen(path));
    putchar('\n');
    return 1;
}

/* open(..., encoding="utf-8").read(): universal newlines, UTF-8 checked */
static char *read_source(const char *path, size_t *length) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    size_t capacity = 1 << 16, n = 0, got;
    char *data = xmalloc(capacity);
    while ((got = fread(data + n, 1, capacity - n, f)) > 0) {
        n += got;
        if (n == capacity) data = xrealloc(data, capacity *= 2);
    }
    fclose(f);

    for (size_t k = 0; k < n;) {                 /* reject invalid UTF-8 like Python */
        unsigned char c = (unsigned char)data[k];
        size_t extra = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : 9;
        int valid = extra != 9;
        for (size_t j = 1; valid && j <= extra; j++)
            valid = k + j < n && ((unsigned char)data[k + j] & 0xC0) == 0x80;
        if (!valid) { free(data); return NULL; }
        k += extra + 1;
    }

    size_t out = 0;                              /* \r\n and \r become \n */
    for (size_t k = 0; k < n; k++) {
        if (data[k] == '\r') {
            data[out++] = '\n';
            if (k + 1 < n && data[k + 1] == '\n') k++;
        } else {
            data[out++] = data[k];
        }
    }
    *length = out;
    return data;
}

static void free_all(void) {
    for (size_t k = 0; k < token_count; k++) free(tokens[k].value);
    for (size_t k = 0; k < error_count; k++) free(errors[k]);
    free(tokens); free(errors); free(slots); free(nodes); free(children); free(syntax_error);
}

int main(int argc, char **argv) {
    const char *program = "inputs/lab2.txt", *out_dir = "output", *grammars = "grammars";
    int productions_only = 0, have_program = 0;
    for (int k = 1; k < argc; k++) {
        if (strcmp(argv[k], "--out") == 0 && k + 1 < argc) out_dir = argv[++k];
        else if (strcmp(argv[k], "--grammars") == 0 && k + 1 < argc) grammars = argv[++k];
        else if (strcmp(argv[k], "--productions-only") == 0) productions_only = 1;
        else if (argv[k][0] != '-' && !have_program) { program = argv[k]; have_program = 1; }
        else {
            fprintf(stderr, "usage: minidsl [program] [--out DIR] [--grammars DIR] [--productions-only]\n");
            return 2;
        }
    }
    static char buffer[1 << 20];
    setvbuf(stdout, buffer, _IOFBF, sizeof buffer);

    /* the bison parser has the grammars compiled in; their files are only checked,
       so that a missing file gives the same message as Lab 7 */
    char *scanner_grammar = join(grammars, "grammar.txt");
    int unreadable = print_if_unreadable(scanner_grammar);
    free(scanner_grammar);
    if (unreadable) return 0;

    size_t length;
    char *source = read_source(program, &length);
    if (!source) {
        fflush(stdout);
        fprintf(stderr, "error: cannot read %s\n", program);
        return 2;
    }

    YY_BUFFER_STATE scan_buffer = yy_scan_bytes(source, (int)length);
    flex_lex();
    yy_delete_buffer(scan_buffer);
    yylex_destroy();
    free(source);

    if (error_count) {
        puts("Lexical analysis failed!");
        for (size_t k = 0; k < error_count; k++) puts(errors[k]);
        free_all();
        return 0;
    }

    make_dirs(out_dir);
    char *pif_path = join(out_dir, "PIF.txt"), *st_path = join(out_dir, "ST.txt");
    if (write_tables(pif_path, st_path) != 0) {
        fflush(stdout);
        fprintf(stderr, "error: cannot write %s\n", out_dir);
        return 2;
    }
    printf("Lexical analysis successful!\nPIF generated: %s\nSymbol Table generated: %s\n",
           pif_path, st_path);
    free(pif_path); free(st_path);

    char *parser_grammar = join(grammars, "minidsl_grammar.txt");
    unreadable = print_if_unreadable(parser_grammar);
    free(parser_grammar);
    if (unreadable) { free_all(); return 0; }

    putchar('\n');
    if (yyparse() != 0) {
        printf("REJECTED: %s\n", syntax_error);
        free_all();
        return 0;
    }

    size_t count;
    int *productions = preorder_productions(&count);
    puts("ACCEPTED\n");
    fputs("Productions:", stdout);
    for (size_t k = 0; k < count; k++) printf(" %d", productions[k]);
    putchar('\n');
    if (!productions_only) {
        putchar('\n');
        print_derivation(productions, count);
        putchar('\n');
        print_tree();
    }
    free(productions);
    free_all();
    return 0;
}
