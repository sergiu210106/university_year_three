#ifndef MINIDSL_PARSER_H
#define MINIDSL_PARSER_H

#include <stddef.h>
#include <stdint.h>

#include "grammar.h"
#include "ll1_table.h"
#include "pif.h"

#define NO_LEXEME UINT32_MAX

/* parse_tree.Node; the children of a node are consecutive in the arena. */
typedef struct {
    uint32_t symbol;
    uint32_t lexeme;      /* token index (tokens->len is the "$" token) */
    uint32_t first_child;
    uint32_t child_count;
} Node;

typedef struct {
    int accepted;
    uint32_t *productions; /* production numbers, 1-based */
    size_t production_count, production_cap;
    Node *nodes;           /* empty unless the tree was requested */
    size_t node_count, node_cap;
    uint32_t root;
    char *error;           /* the syntax error of a rejected sequence */
} ParseResult;

typedef enum {
    PARSE_DONE,
    PARSE_INDEX_ERROR /* Python would raise IndexError (malformed grammar) */
} ParseStatus;

/* LL1Parser.parse(tokens); the parse tree is only built if build_tree. */
ParseStatus ll1_parse(const Cfg *grammar, const LL1Table *table, const PifTokens *tokens,
                      int build_tree, ParseResult *result);
void parse_result_free(ParseResult *result);

/* Token text helpers: index tokens->len is the END_MARKER token. */
const char *token_lexeme(const PifTokens *tokens, size_t index);

#endif
