#include "pif.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef EIO
#define EIO 5
#endif

/* ---- create_pif -------------------------------------------------------- */

static size_t hash_function(const char *value, size_t length)
{
    size_t sum = 0;
    uint32_t cp;
    for (size_t i = 0; i < length;) {
        i += utf8_decode_at(value, length, i, &cp);
        sum += cp;
    }
    return sum % SYMBOL_TABLE_SIZE;
}

void create_pif(const char *source, const TokenVec *tokens, Pif *pif, SymbolTable *table)
{
    StrMap codes, stored;
    map_init(&codes);
    map_init(&stored);
    memset(table, 0, sizeof *table);
    pif->data = NULL;
    pif->len = pif->cap = 0;

    for (size_t t = 0; t < tokens->len; t++) {
        const ScanToken *token = &tokens->data[t];
        const char *value = source + token->offset;
        size_t length = token->length;
        size_t position = NO_POSITION;

        if (token->type == TOKEN_IDENTIFIER || token->type == TOKEN_NUMBER
            || token->type == TOKEN_STRING) {
            int inserted;
            position = hash_function(value, length);
            map_insert(&stored, value, length, 0, &inserted);
            if (inserted) {
                Slice slice = {.offset = token->offset, .length = length};
                VEC_PUSH(table->buckets[position], slice);
            }
        }

        size_t code = *map_insert(&codes, value, length, codes.count + 1, NULL);
        PifEntry entry = {.offset = token->offset, .length = length,
                          .position = position, .code = code};
        VEC_PUSH(*pif, entry);
    }
    map_free(&codes);
    map_free(&stored);
}

static int finish_file(FILE *file)
{
    int error = ferror(file) ? (errno ? errno : EIO) : 0;
    if (fclose(file) != 0 && !error)
        error = errno ? errno : EIO;
    return error;
}

int write_pif(const char *source, const Pif *pif, const char *path)
{
    errno = 0;
    FILE *file = fopen(path, "w");
    if (!file)
        return errno ? errno : EIO;
    fputs("PIF\n", file);
    fputs("CUVANT | POZITIE ST | COD\n", file);
    for (size_t i = 0; i < pif->len; i++) {
        const PifEntry *e = &pif->data[i];
        fwrite(source + e->offset, 1, e->length, file);
        if (e->position == NO_POSITION)
            fprintf(file, " | - | %zu\n", e->code);
        else
            fprintf(file, " | %zu | %zu\n", e->position, e->code);
    }
    return finish_file(file);
}

int write_symbol_table(const char *source, const SymbolTable *table, const char *path)
{
    errno = 0;
    FILE *file = fopen(path, "w");
    if (!file)
        return errno ? errno : EIO;
    fputs("SYMBOL TABLE\n", file);
    fputs("HASH | VALORI\n", file);
    for (size_t position = 0; position < SYMBOL_TABLE_SIZE; position++) {
        fprintf(file, "%zu | ", position);
        for (size_t i = 0; i < table->buckets[position].len; i++) {
            const Slice *s = &table->buckets[position].data[i];
            if (i)
                fputs(", ", file);
            fwrite(source + s->offset, 1, s->length, file);
        }
        fputc('\n', file);
    }
    return finish_file(file);
}

void pif_free(Pif *pif)
{
    free(pif->data);
    pif->data = NULL;
    pif->len = pif->cap = 0;
}

void symbol_table_free(SymbolTable *table)
{
    for (size_t i = 0; i < SYMBOL_TABLE_SIZE; i++)
        free(table->buckets[i].data);
    memset(table, 0, sizeof *table);
}

/* ---- PIFReader ----------------------------------------------------------- */

/* int(text) for the strings PIF.txt contains; returns 0 if Python raises. */
static int is_int_literal(const char *text, size_t n)
{
    size_t i = 0;
    if (i < n && (text[i] == '+' || text[i] == '-'))
        i++;
    if (i == n)
        return 0;
    for (; i < n; i++)
        if (text[i] < '0' || text[i] > '9')
            return 0;
    return 1;
}

static char *int_error(const char *text, size_t n)
{
    StrBuf b;
    sb_init(&b);
    sb_puts(&b, "invalid literal for int() with base 10: ");
    sb_repr(&b, text, n);
    return sb_take(&b);
}

int pif_read_tokens(const char *path, PifTokens *tokens, char **error)
{
    char *data;
    size_t n;

    tokens->buffer = NULL;
    tokens->data = NULL;
    tokens->len = tokens->cap = 0;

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
    tokens->buffer = data;

    int header_found = 0;
    size_t line_number = 0, position = 0;
    while (position < n) {
        size_t end = position;
        while (end < n && data[end] != '\n')
            end++;
        size_t next = end < n ? end + 1 : end;
        line_number++;

        size_t b, e;
        utf8_strip(data + position, end - position, &b, &e);
        const char *line = data + position + b;
        size_t length = e - b;
        position = next;

        if (length == 0)
            continue;
        if (length >= 6 && memcmp(line, "CUVANT", 6) == 0) {
            header_found = 1;
            continue;
        }
        if (!header_found)
            continue;

        size_t bars[2] = {0, 0}, bar_count = 0;
        for (size_t i = 0; i < length; i++) {
            if (line[i] == '|') {
                if (bar_count < 2)
                    bars[bar_count] = i;
                bar_count++;
            }
        }
        if (bar_count != 2) {
            StrBuf m;
            sb_init(&m);
            sb_puts(&m, "Linie invalida in ");
            sb_puts(&m, path);
            sb_puts(&m, " la linia ");
            sb_put_size(&m, line_number);
            sb_puts(&m, ": ");
            sb_append(&m, line, length);
            *error = sb_take(&m);
            pif_tokens_free(tokens);
            return 1;
        }

        size_t starts[3] = {0, bars[0] + 1, bars[1] + 1};
        size_t ends[3] = {bars[0], bars[1], length};
        const char *part[3];
        size_t part_length[3];
        for (size_t k = 0; k < 3; k++) {
            size_t pb, pe;
            utf8_strip(line + starts[k], ends[k] - starts[k], &pb, &pe);
            part[k] = line + starts[k] + pb;
            part_length[k] = pe - pb;
        }

        int no_position = part_length[1] == 1 && part[1][0] == '-';
        if (!no_position && !is_int_literal(part[1], part_length[1])) {
            *error = int_error(part[1], part_length[1]);
            pif_tokens_free(tokens);
            return 1;
        }
        if (!is_int_literal(part[2], part_length[2])) {
            *error = int_error(part[2], part_length[2]);
            pif_tokens_free(tokens);
            return 1;
        }

        char *word = (char *)part[0];
        size_t word_length = part_length[0];
        word[word_length] = '\0'; /* overwrites a '|' or whitespace */

        PifToken token;
        token.lexeme = word;
        if (no_position)
            token.symbol = word;
        else if (word[0] == '"')
            token.symbol = "STRING";
        else if (py_str_isdigit(word, word_length))
            token.symbol = "NUMBER";
        else
            token.symbol = "IDENTIFIER";
        VEC_PUSH(*tokens, token);
    }

    if (!header_found) {
        StrBuf m;
        sb_init(&m);
        sb_puts(&m, "Nu a fost gasit antetul PIF in ");
        sb_puts(&m, path);
        sb_putc(&m, '.');
        *error = sb_take(&m);
        pif_tokens_free(tokens);
        return 1;
    }
    return 0;
}

void pif_tokens_free(PifTokens *tokens)
{
    free(tokens->buffer);
    free(tokens->data);
    tokens->buffer = NULL;
    tokens->data = NULL;
    tokens->len = tokens->cap = 0;
}
