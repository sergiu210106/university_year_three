#ifndef MINIDSL_UTIL_H
#define MINIDSL_UTIL_H

#include <stddef.h>
#include <stdint.h>

/* The UTF-8 spelling of "ε" and the end marker used by the LL(1) parser. */
#define EPSILON_TEXT "\xce\xb5"
#define END_MARKER_TEXT "$"

/* ---- memory ---------------------------------------------------------- */

void *xmalloc(size_t size);
void *xcalloc(size_t count, size_t size);
void *xrealloc(void *pointer, size_t size);
char *xstrdup(const char *text);
char *xstrndup(const char *text, size_t length);
void *vec_grow(void *data, size_t *capacity, size_t element_size);

/* Appends x to a struct { T *data; size_t len, cap; }. */
#define VEC_PUSH(v, x)                                                     \
    do {                                                                   \
        if ((v).len == (v).cap)                                            \
            (v).data = vec_grow((v).data, &(v).cap, sizeof *(v).data);     \
        (v).data[(v).len++] = (x);                                         \
    } while (0)

/* ---- growable strings ------------------------------------------------ */

typedef struct {
    char *data; /* always NUL terminated once something was appended */
    size_t len, cap;
} StrBuf;

void sb_init(StrBuf *b);
void sb_append(StrBuf *b, const char *text, size_t length);
void sb_puts(StrBuf *b, const char *text);
void sb_putc(StrBuf *b, char c);
void sb_put_size(StrBuf *b, size_t value);
void sb_put_cp(StrBuf *b, uint32_t cp);
/* Python repr() of a str given as UTF-8 (invalid bytes act like surrogateescape). */
void sb_repr(StrBuf *b, const char *text, size_t length);
char *sb_take(StrBuf *b);
void sb_free(StrBuf *b);

/* ---- string -> size_t hash map (keys are borrowed, not copied) -------- */

typedef struct {
    const char *key;
    size_t len;
    size_t value;
    size_t hash;
    int used;
} MapSlot;

typedef struct {
    MapSlot *slots;
    size_t cap, count;
} StrMap;

void map_init(StrMap *m);
void map_free(StrMap *m);
size_t *map_find(const StrMap *m, const char *key, size_t len);
/* Returns the value slot of key; inserts value first if key is new. */
size_t *map_insert(StrMap *m, const char *key, size_t len, size_t value, int *inserted);

/* ---- UTF-8 and Python string semantics ------------------------------- */

/* Decodes the code point at byte i; invalid bytes decode to U+DC80..U+DCFF. */
size_t utf8_decode_at(const char *text, size_t n, size_t i, uint32_t *cp);
/* Number of code points (Python len()). */
size_t utf8_length(const char *text, size_t n);
/* Strict validation like bytes.decode("utf-8"); on failure *error gets the
   message of the UnicodeDecodeError (malloc'd) and 0 is returned. */
int utf8_check(const char *text, size_t n, char **error);
/* Universal newlines in place (\r\n and \r become \n); returns new length. */
size_t universal_newlines(char *text, size_t n);
/* str.strip(): byte range [*begin, *end) without surrounding whitespace. */
void utf8_strip(const char *text, size_t n, size_t *begin, size_t *end);

void py_init_locale(void);
int py_isspace(uint32_t cp);
int py_isalpha(uint32_t cp);
int py_isdigit(uint32_t cp);
int py_isprintable(uint32_t cp);
/* str.isdigit() of a whole UTF-8 string. */
int py_str_isdigit(const char *text, size_t n);
char *py_repr(const char *text, size_t n);

/* ---- files ----------------------------------------------------------- */

/* Reads a whole file (NUL terminated); returns 0 or an errno value. */
int read_file(const char *path, char **data, size_t *length);
/* str(OSError): "[Errno N] message: 'path'" */
char *os_error(int error, const char *path);
/* os.path.join(dir, name) for a relative name. */
char *path_join(const char *dir, const char *name);

#endif
