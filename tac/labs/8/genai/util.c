#include "util.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "unicode_tables.h"

#ifndef EIO
#define EIO 5
#endif

/* ---- memory ---------------------------------------------------------- */

static void out_of_memory(void)
{
    fputs("error: out of memory\n", stderr);
    exit(1);
}

void *xmalloc(size_t size)
{
    void *p = malloc(size ? size : 1);
    if (!p)
        out_of_memory();
    return p;
}

void *xcalloc(size_t count, size_t size)
{
    void *p = calloc(count ? count : 1, size ? size : 1);
    if (!p)
        out_of_memory();
    return p;
}

void *xrealloc(void *pointer, size_t size)
{
    void *p = realloc(pointer, size ? size : 1);
    if (!p)
        out_of_memory();
    return p;
}

char *xstrndup(const char *text, size_t length)
{
    char *copy = xmalloc(length + 1);
    if (length)
        memcpy(copy, text, length);
    copy[length] = '\0';
    return copy;
}

char *xstrdup(const char *text)
{
    return xstrndup(text, strlen(text));
}

void *vec_grow(void *data, size_t *capacity, size_t element_size)
{
    size_t cap = *capacity ? *capacity * 2 : 8;
    if (cap > SIZE_MAX / element_size)
        out_of_memory();
    *capacity = cap;
    return xrealloc(data, cap * element_size);
}

/* ---- growable strings ------------------------------------------------ */

void sb_init(StrBuf *b)
{
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

static void sb_reserve(StrBuf *b, size_t extra)
{
    if (b->len + extra + 1 > b->cap) {
        size_t cap = b->cap ? b->cap : 64;
        while (cap < b->len + extra + 1)
            cap *= 2;
        b->data = xrealloc(b->data, cap);
        b->cap = cap;
    }
}

void sb_append(StrBuf *b, const char *text, size_t length)
{
    sb_reserve(b, length);
    if (length)
        memcpy(b->data + b->len, text, length);
    b->len += length;
    b->data[b->len] = '\0';
}

void sb_puts(StrBuf *b, const char *text)
{
    sb_append(b, text, strlen(text));
}

void sb_putc(StrBuf *b, char c)
{
    sb_append(b, &c, 1);
}

void sb_put_size(StrBuf *b, size_t value)
{
    char digits[24];
    size_t n = 0;
    do {
        digits[n++] = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    while (n)
        sb_putc(b, digits[--n]);
}

void sb_put_cp(StrBuf *b, uint32_t cp)
{
    char out[4];
    size_t n;
    if (cp < 0x80) {
        out[0] = (char)cp;
        n = 1;
    } else if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        n = 2;
    } else if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        n = 3;
    } else {
        out[0] = (char)(0xF0 | (cp >> 18));
        out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[3] = (char)(0x80 | (cp & 0x3F));
        n = 4;
    }
    sb_append(b, out, n);
}

char *sb_take(StrBuf *b)
{
    char *result = b->data ? b->data : xstrdup("");
    sb_init(b);
    return result;
}

void sb_free(StrBuf *b)
{
    free(b->data);
    sb_init(b);
}

/* ---- hash map ---------------------------------------------------------- */

static size_t hash_bytes(const char *key, size_t len)
{
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < len; i++) {
        h ^= (unsigned char)key[i];
        h *= 1099511628211ULL;
    }
    return (size_t)(h ^ (h >> 29));
}

void map_init(StrMap *m)
{
    m->slots = NULL;
    m->cap = 0;
    m->count = 0;
}

void map_free(StrMap *m)
{
    free(m->slots);
    map_init(m);
}

size_t *map_find(const StrMap *m, const char *key, size_t len)
{
    if (!m->cap)
        return NULL;
    size_t h = hash_bytes(key, len);
    size_t mask = m->cap - 1;
    for (size_t i = h & mask; m->slots[i].used; i = (i + 1) & mask) {
        MapSlot *s = &m->slots[i];
        if (s->hash == h && s->len == len && memcmp(s->key, key, len) == 0)
            return &s->value;
    }
    return NULL;
}

static void map_grow(StrMap *m)
{
    size_t cap = m->cap ? m->cap * 2 : 16;
    MapSlot *slots = xcalloc(cap, sizeof *slots);
    for (size_t j = 0; j < m->cap; j++) {
        if (!m->slots[j].used)
            continue;
        size_t i = m->slots[j].hash & (cap - 1);
        while (slots[i].used)
            i = (i + 1) & (cap - 1);
        slots[i] = m->slots[j];
    }
    free(m->slots);
    m->slots = slots;
    m->cap = cap;
}

size_t *map_insert(StrMap *m, const char *key, size_t len, size_t value, int *inserted)
{
    if ((m->count + 1) * 2 > m->cap)
        map_grow(m);
    size_t h = hash_bytes(key, len);
    size_t mask = m->cap - 1;
    size_t i = h & mask;
    for (; m->slots[i].used; i = (i + 1) & mask) {
        MapSlot *s = &m->slots[i];
        if (s->hash == h && s->len == len && memcmp(s->key, key, len) == 0) {
            if (inserted)
                *inserted = 0;
            return &s->value;
        }
    }
    m->slots[i].key = key;
    m->slots[i].len = len;
    m->slots[i].value = value;
    m->slots[i].hash = h;
    m->slots[i].used = 1;
    m->count++;
    if (inserted)
        *inserted = 1;
    return &m->slots[i].value;
}

/* ---- UTF-8 ------------------------------------------------------------- */

size_t utf8_decode_at(const char *text, size_t n, size_t i, uint32_t *cp)
{
    const unsigned char *s = (const unsigned char *)text + i;
    size_t avail = n - i;
    uint32_t c = s[0];

    if (c < 0x80) {
        *cp = c;
        return 1;
    }
    if (c >= 0xC2 && c <= 0xDF) {
        if (avail >= 2 && (s[1] & 0xC0) == 0x80) {
            *cp = ((c & 0x1Fu) << 6) | (s[1] & 0x3Fu);
            return 2;
        }
    } else if (c >= 0xE0 && c <= 0xEF) {
        if (avail >= 3 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
            uint32_t v = ((c & 0x0Fu) << 12) | ((s[1] & 0x3Fu) << 6) | (s[2] & 0x3Fu);
            if (v >= 0x800 && (v < 0xD800 || v > 0xDFFF)) {
                *cp = v;
                return 3;
            }
        }
    } else if (c >= 0xF0 && c <= 0xF4) {
        if (avail >= 4 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80
            && (s[3] & 0xC0) == 0x80) {
            uint32_t v = ((c & 0x07u) << 18) | ((s[1] & 0x3Fu) << 12)
                         | ((s[2] & 0x3Fu) << 6) | (s[3] & 0x3Fu);
            if (v >= 0x10000 && v <= 0x10FFFF) {
                *cp = v;
                return 4;
            }
        }
    }
    *cp = 0xDC00 + c; /* surrogateescape */
    return 1;
}

size_t utf8_length(const char *text, size_t n)
{
    size_t count = 0;
    uint32_t cp;
    for (size_t i = 0; i < n; i += utf8_decode_at(text, n, i, &cp))
        count++;
    return count;
}

/* Mirrors CPython's UTF-8 decoder: returns 0 and the sequence length when
   the sequence at i is valid, otherwise 1 with the error range end/reason. */
static int utf8_sequence(const unsigned char *s, size_t n, size_t i, size_t *length,
                         size_t *end, const char **reason)
{
    unsigned c = s[i];
    if (c < 0x80) {
        *length = 1;
        return 0;
    }
    if (c < 0xC2 || c > 0xF4) {
        *reason = "invalid start byte";
        *end = i + 1;
        return 1;
    }
    size_t need = c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    for (size_t k = 1; k < need; k++) {
        if (i + k >= n) {
            *reason = "unexpected end of data";
            *end = n;
            return 1;
        }
        unsigned b = s[i + k];
        int ok = (b & 0xC0) == 0x80;
        if (ok && k == 1) {
            if ((c == 0xE0 && b < 0xA0) || (c == 0xED && b >= 0xA0)
                || (c == 0xF0 && b < 0x90) || (c == 0xF4 && b >= 0x90))
                ok = 0;
        }
        if (!ok) {
            *reason = "invalid continuation byte";
            *end = i + k;
            return 1;
        }
    }
    *length = need;
    return 0;
}

int utf8_check(const char *text, size_t n, char **error)
{
    const unsigned char *s = (const unsigned char *)text;
    size_t i = 0;
    while (i < n) {
        size_t length = 0, end = 0;
        const char *reason = NULL;
        if (!utf8_sequence(s, n, i, &length, &end, &reason)) {
            i += length;
            continue;
        }
        char message[200];
        if (end - i == 1)
            snprintf(message, sizeof message,
                     "'utf-8' codec can't decode byte 0x%02x in position %zu: %s",
                     (unsigned)s[i], i, reason);
        else
            snprintf(message, sizeof message,
                     "'utf-8' codec can't decode bytes in position %zu-%zu: %s",
                     i, end - 1, reason);
        if (error)
            *error = xstrdup(message);
        return 0;
    }
    return 1;
}

size_t universal_newlines(char *text, size_t n)
{
    size_t w = 0;
    for (size_t r = 0; r < n; r++) {
        if (text[r] == '\r') {
            text[w++] = '\n';
            if (r + 1 < n && text[r + 1] == '\n')
                r++;
        } else {
            text[w++] = text[r];
        }
    }
    if (w < n)
        text[w] = '\0';
    return w;
}

void utf8_strip(const char *text, size_t n, size_t *begin, size_t *end)
{
    size_t i = 0, first = n, last = n;
    int seen = 0;
    uint32_t cp;
    while (i < n) {
        size_t len = utf8_decode_at(text, n, i, &cp);
        if (!py_isspace(cp)) {
            if (!seen) {
                first = i;
                seen = 1;
            }
            last = i + len;
        }
        i += len;
    }
    if (!seen) {
        *begin = *end = n;
        return;
    }
    *begin = first;
    *end = last;
}

/* ---- Python character classes ---------------------------------------- */

/* The classes come from unicode_tables.h, generated by gen_unicode_tables.py
   from Python's own str methods, so they do not depend on the C library. */

static int in_table(uint32_t cp, const UnicodeRange *ranges, size_t count)
{
    size_t lo = 0, hi = count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (cp < ranges[mid].lo)
            hi = mid;
        else if (cp > ranges[mid].hi)
            lo = mid + 1;
        else
            return 1;
    }
    return 0;
}

#define IN_TABLE(cp, table) in_table((cp), (table), sizeof(table) / sizeof *(table))

void py_init_locale(void)
{
    /* Nothing to do: the classification no longer uses the C locale. */
}

int py_isspace(uint32_t cp)
{
    if (cp < 0x80)
        return (unicode_ascii[cp] & UNICODE_ASCII_SPACE) != 0;
    return IN_TABLE(cp, unicode_space);
}

int py_isdigit(uint32_t cp)
{
    if (cp < 0x80)
        return (unicode_ascii[cp] & UNICODE_ASCII_DIGIT) != 0;
    return IN_TABLE(cp, unicode_digit);
}

int py_isalpha(uint32_t cp)
{
    if (cp < 0x80)
        return (unicode_ascii[cp] & UNICODE_ASCII_ALPHA) != 0;
    return IN_TABLE(cp, unicode_alpha);
}

int py_isprintable(uint32_t cp)
{
    if (cp < 0x80)
        return (unicode_ascii[cp] & UNICODE_ASCII_PRINTABLE) != 0;
    return IN_TABLE(cp, unicode_printable);
}

int py_str_isdigit(const char *text, size_t n)
{
    if (n == 0)
        return 0;
    uint32_t cp;
    for (size_t i = 0; i < n; i += utf8_decode_at(text, n, i, &cp)) {
        utf8_decode_at(text, n, i, &cp);
        if (!py_isdigit(cp))
            return 0;
    }
    return 1;
}

void sb_repr(StrBuf *b, const char *text, size_t n)
{
    int single = memchr(text, '\'', n) != NULL;
    int dbl = memchr(text, '"', n) != NULL;
    char quote = (single && !dbl) ? '"' : '\'';
    char escape[16];
    uint32_t cp;

    sb_putc(b, quote);
    for (size_t i = 0; i < n;) {
        size_t len = utf8_decode_at(text, n, i, &cp);
        if (cp == (uint32_t)quote || cp == '\\') {
            sb_putc(b, '\\');
            sb_putc(b, (char)cp);
        } else if (cp == '\t') {
            sb_puts(b, "\\t");
        } else if (cp == '\n') {
            sb_puts(b, "\\n");
        } else if (cp == '\r') {
            sb_puts(b, "\\r");
        } else if (cp < 0x20 || cp == 0x7F) {
            snprintf(escape, sizeof escape, "\\x%02x", (unsigned)cp);
            sb_puts(b, escape);
        } else if (cp < 0x7F) {
            sb_putc(b, (char)cp);
        } else if (py_isprintable(cp)) {
            sb_append(b, text + i, len);
        } else {
            if (cp <= 0xFF)
                snprintf(escape, sizeof escape, "\\x%02x", (unsigned)cp);
            else if (cp <= 0xFFFF)
                snprintf(escape, sizeof escape, "\\u%04x", (unsigned)cp);
            else
                snprintf(escape, sizeof escape, "\\U%08x", (unsigned)cp);
            sb_puts(b, escape);
        }
        i += len;
    }
    sb_putc(b, quote);
}

char *py_repr(const char *text, size_t n)
{
    StrBuf b;
    sb_init(&b);
    sb_repr(&b, text, n);
    return sb_take(&b);
}

/* ---- files ----------------------------------------------------------- */

int read_file(const char *path, char **data, size_t *length)
{
    errno = 0;
    FILE *file = fopen(path, "rb");
    if (!file)
        return errno ? errno : EIO;

    size_t cap = 65536, len = 0;
    char *buffer = xmalloc(cap);
    for (;;) {
        if (cap - len < 2) {
            cap *= 2;
            buffer = xrealloc(buffer, cap);
        }
        errno = 0;
        size_t got = fread(buffer + len, 1, cap - len - 1, file);
        len += got;
        if (got == 0) {
            if (ferror(file)) {
                int error = errno ? errno : EIO;
                fclose(file);
                free(buffer);
                return error;
            }
            break;
        }
    }
    fclose(file);
    buffer[len] = '\0';
    *data = buffer;
    *length = len;
    return 0;
}

char *os_error(int error, const char *path)
{
    StrBuf b;
    sb_init(&b);
    sb_puts(&b, "[Errno ");
    sb_put_size(&b, (size_t)error);
    sb_puts(&b, "] ");
    sb_puts(&b, strerror(error));
    sb_puts(&b, ": ");
    sb_repr(&b, path, strlen(path));
    return sb_take(&b);
}

char *path_join(const char *dir, const char *name)
{
    StrBuf b;
    size_t n = strlen(dir);
    sb_init(&b);
    sb_append(&b, dir, n);
    if (n > 0 && dir[n - 1] != '/')
        sb_putc(&b, '/');
    sb_puts(&b, name);
    return sb_take(&b);
}
