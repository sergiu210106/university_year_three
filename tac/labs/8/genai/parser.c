#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t *data;
    size_t len, cap;
} U32Vec;

const char *token_lexeme(const PifTokens *tokens, size_t index)
{
    return index < tokens->len ? tokens->data[index].lexeme : END_MARKER_TEXT;
}

static const char *token_symbol(const PifTokens *tokens, size_t index)
{
    return index < tokens->len ? tokens->data[index].symbol : END_MARKER_TEXT;
}

static void too_large(void)
{
    fputs("error: the input is too large\n", stderr);
    exit(1);
}

static uint32_t new_node(ParseResult *result, size_t symbol)
{
    if (result->node_count >= UINT32_MAX - 1)
        too_large();
    Node node = {.symbol = (uint32_t)symbol, .lexeme = NO_LEXEME, .first_child = 0,
                 .child_count = 0};
    if (result->node_count == result->node_cap)
        result->nodes = vec_grow(result->nodes, &result->node_cap, sizeof *result->nodes);
    result->nodes[result->node_count] = node;
    return (uint32_t)result->node_count++;
}

/* LL1Parser._error */
static char *syntax_error(const PifTokens *tokens, size_t position)
{
    StrBuf b;
    sb_init(&b);
    if (strcmp(token_symbol(tokens, position), END_MARKER_TEXT) == 0) {
        sb_puts(&b, "syntax error: the sequence ended unexpectedly");
    } else {
        const char *lexeme = token_lexeme(tokens, position);
        sb_puts(&b, "syntax error at token ");
        sb_put_size(&b, position + 1);
        sb_puts(&b, ": ");
        sb_repr(&b, lexeme, strlen(lexeme));
    }
    return sb_take(&b);
}

ParseStatus ll1_parse(const Cfg *grammar, const LL1Table *table, const PifTokens *tokens,
                      int build_tree, ParseResult *result)
{
    memset(result, 0, sizeof *result);
    if (tokens->len >= UINT32_MAX - 1 || grammar->symbol_count >= UINT32_MAX)
        too_large();

    /* The working stack holds node ids (with a tree) or symbol ids; its head
       is the last element. */
    U32Vec working = {.data = NULL, .len = 0, .cap = 0};
    if (build_tree) {
        uint32_t end = new_node(result, grammar->end);
        result->root = new_node(result, grammar->start);
        VEC_PUSH(working, end);
        VEC_PUSH(working, result->root);
    } else {
        VEC_PUSH(working, (uint32_t)grammar->end);
        VEC_PUSH(working, (uint32_t)grammar->start);
    }

    size_t total = tokens->len + 1; /* the tokens and Token("$", "$") */
    size_t position = 0;
    size_t current = 0;
    int current_known = 0, current_valid = 0;
    ParseStatus status = PARSE_DONE;

    for (;;) {
        if (working.len == 0 || position >= total) {
            status = PARSE_INDEX_ERROR;
            break;
        }
        uint32_t head = working.data[working.len - 1];
        size_t head_symbol = build_tree ? result->nodes[head].symbol : head;

        if (!current_known) {
            current_valid = cfg_lookup(grammar, token_symbol(tokens, position), &current);
            current_known = 1;
        }
        size_t entry = current_valid ? ll1_get(table, head_symbol, current) : ENTRY_NONE;

        if (entry == ENTRY_NONE) {
            result->accepted = 0;
            result->error = syntax_error(tokens, position);
            break;
        }
        if (entry == ENTRY_ACCEPT) {
            result->accepted = 1;
            break;
        }

        working.len--;
        if (entry == ENTRY_POP) {
            if (build_tree)
                result->nodes[head].lexeme = (uint32_t)position;
            position++;
            current_known = 0;
            continue;
        }

        const CfgProduction *p = &grammar->productions[entry];
        if (build_tree) {
            uint32_t first = (uint32_t)result->node_count;
            if (p->count) {
                for (size_t k = 0; k < p->count; k++)
                    new_node(result, p->right[k]);
                result->nodes[head].first_child = first;
                result->nodes[head].child_count = (uint32_t)p->count;
                for (size_t k = p->count; k-- > 0;)
                    VEC_PUSH(working, (uint32_t)(first + k));
            } else {
                new_node(result, grammar->epsilon);
                result->nodes[head].first_child = first;
                result->nodes[head].child_count = 1;
            }
        } else {
            for (size_t k = p->count; k-- > 0;)
                VEC_PUSH(working, (uint32_t)p->right[k]);
        }
        if (result->production_count == result->production_cap)
            result->productions = vec_grow(result->productions, &result->production_cap,
                                           sizeof *result->productions);
        result->productions[result->production_count++] = (uint32_t)p->number;
    }
    free(working.data);
    return status;
}

void parse_result_free(ParseResult *result)
{
    free(result->productions);
    free(result->nodes);
    free(result->error);
    memset(result, 0, sizeof *result);
}
