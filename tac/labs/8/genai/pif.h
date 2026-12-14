#ifndef MINIDSL_PIF_H
#define MINIDSL_PIF_H

#include <stddef.h>

#include "scanner.h"

#define SYMBOL_TABLE_SIZE 64
#define NO_POSITION ((size_t)-1) /* printed as "-" */

typedef struct {
    size_t offset, length; /* the value, inside the source */
    size_t position;       /* symbol table bucket or NO_POSITION */
    size_t code;
} PifEntry;

typedef struct {
    PifEntry *data;
    size_t len, cap;
} Pif;

typedef struct {
    size_t offset, length;
} Slice;

typedef struct {
    struct { Slice *data; size_t len, cap; } buckets[SYMBOL_TABLE_SIZE];
} SymbolTable;

/* main.create_pif */
void create_pif(const char *source, const TokenVec *tokens, Pif *pif, SymbolTable *table);
/* main.write_pif / main.write_symbol_table: return 0 or an errno value. */
int write_pif(const char *source, const Pif *pif, const char *path);
int write_symbol_table(const char *source, const SymbolTable *table, const char *path);
void pif_free(Pif *pif);
void symbol_table_free(SymbolTable *table);

/* A parser token (ll1_parser.Token) read back from PIF.txt by PIFReader. */
typedef struct {
    const char *symbol;
    const char *lexeme;
} PifToken;

typedef struct {
    char *buffer; /* the file contents; symbols and lexemes point into it */
    PifToken *data;
    size_t len, cap;
} PifTokens;

/* PIFReader(path).tokens(): returns 0, or 1 with *error = str(exception). */
int pif_read_tokens(const char *path, PifTokens *tokens, char **error);
void pif_tokens_free(PifTokens *tokens);

#endif
