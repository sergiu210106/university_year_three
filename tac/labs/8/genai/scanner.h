#ifndef MINIDSL_SCANNER_H
#define MINIDSL_SCANNER_H

#include <stddef.h>

#include "regular_grammar.h"

typedef enum {
    TOKEN_KEYWORD,
    TOKEN_COOKWARE,
    TOKEN_HEAT_LEVEL,
    TOKEN_IDENTIFIER,
    TOKEN_NUMBER,
    TOKEN_STRING,
    TOKEN_COMPARATOR,
    TOKEN_ASSIGN,
    TOKEN_COMMA
} TokenType;

/* A token value is the byte range [offset, offset + length) of the source. */
typedef struct {
    size_t offset, length;
    TokenType type;
} ScanToken;

typedef struct {
    ScanToken *data;
    size_t len, cap;
} TokenVec;

typedef struct {
    char **data;
    size_t len, cap;
} StringVec;

typedef struct {
    FiniteAutomaton identifier, number, string;
} Scanner;

typedef enum {
    SCANNER_OK,
    SCANNER_ERROR,      /* OSError / ValueError: *error is printed on stdout */
    SCANNER_MISSING     /* KeyError: a section is missing, *error goes to stderr */
} ScannerStatus;

ScannerStatus scanner_init(Scanner *scanner, const char *grammar_path, char **error);
/* Scanner.scan over UTF-8 source with universal newlines already applied. */
void scanner_scan(Scanner *scanner, const char *source, size_t n, TokenVec *tokens,
                  StringVec *errors);
void scanner_free(Scanner *scanner);
void string_vec_free(StringVec *strings);

#endif
