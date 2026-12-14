#include "scanner.h"

#include <stdlib.h>
#include <string.h>

static const char *const KEYWORDS[] = {
    "INPUT", "OUTPUT", "DEF", "BEGIN", "END", "IF", "THEN", "ELSE",
    "FOR", "IN", "PUT", "ON", "MINUTES", "AND", "OR", "SET",
};
static const char *const COOKWARE[] = {"PAN", "POT", "OVEN", "TRAY"};
static const char *const HEAT_LEVELS[] = {"LOW", "MEDIUM", "HIGH"};

static int in_words(const char *const *words, size_t count, const char *value, size_t length)
{
    for (size_t i = 0; i < count; i++)
        if (strlen(words[i]) == length && memcmp(words[i], value, length) == 0)
            return 1;
    return 0;
}

ScannerStatus scanner_init(Scanner *scanner, const char *grammar_path, char **error)
{
    static const char *const names[] = {"identifier", "number", "string"};
    RegularGrammarSet grammars;
    const RegularGrammar *found[3];

    memset(scanner, 0, sizeof *scanner);
    if (rg_load(grammar_path, &grammars, error))
        return SCANNER_ERROR;

    for (size_t i = 0; i < 3; i++) {
        found[i] = rg_find(&grammars, names[i]);
        if (!found[i]) {
            StrBuf message;
            sb_init(&message);
            sb_puts(&message, "KeyError: ");
            sb_repr(&message, names[i], strlen(names[i]));
            *error = sb_take(&message);
            rg_set_free(&grammars);
            return SCANNER_MISSING;
        }
    }
    fa_from_grammar(&scanner->identifier, found[0]);
    fa_from_grammar(&scanner->number, found[1]);
    fa_from_grammar(&scanner->string, found[2]);
    rg_set_free(&grammars);
    return SCANNER_OK;
}

void scanner_free(Scanner *scanner)
{
    fa_free(&scanner->identifier);
    fa_free(&scanner->number);
    fa_free(&scanner->string);
}

void string_vec_free(StringVec *strings)
{
    for (size_t i = 0; i < strings->len; i++)
        free(strings->data[i]);
    free(strings->data);
    strings->data = NULL;
    strings->len = strings->cap = 0;
}

/* Position in the source: byte offset, code point index and the number of
   "\n" before it (so the line is newlines + 1, like source.count). */
typedef struct {
    size_t byte, index, newlines;
} Cursor;

static void advance_to(const char *source, Cursor *cursor, size_t byte)
{
    for (size_t i = cursor->byte; i < byte; i++) {
        unsigned char c = (unsigned char)source[i];
        if (c == '\n')
            cursor->newlines++;
        if ((c & 0xC0) != 0x80)
            cursor->index++;
    }
    cursor->byte = byte;
}

/* Scanner.scan_symbol: returns the token length or 0. */
static size_t scan_symbol(const char *source, size_t n, size_t i, TokenType *type)
{
    if (i + 1 < n) {
        char a = source[i], b = source[i + 1];
        if (b == '=' && (a == '=' || a == '!' || a == '>' || a == '<')) {
            *type = TOKEN_COMPARATOR;
            return 2;
        }
    }
    switch (source[i]) {
    case '>':
    case '<':
        *type = TOKEN_COMPARATOR;
        return 1;
    case '=':
        *type = TOKEN_ASSIGN;
        return 1;
    case ',':
        *type = TOKEN_COMMA;
        return 1;
    default:
        return 0;
    }
}

static int is_separator_char(uint32_t cp)
{
    return cp == ',' || cp == '=' || cp == '<' || cp == '>' || cp == '!';
}

static int valid_separator(const char *source, size_t n, size_t end)
{
    if (end == n)
        return 1;
    uint32_t cp;
    utf8_decode_at(source, n, end, &cp);
    return py_isspace(cp) || is_separator_char(cp);
}

static void add_error(StringVec *errors, StrBuf *message)
{
    char *text = sb_take(message);
    VEC_PUSH(*errors, text);
}

void scanner_scan(Scanner *scanner, const char *source, size_t n, TokenVec *tokens,
                  StringVec *errors)
{
    Cursor cursor = {.byte = 0, .index = 0, .newlines = 0};
    StrBuf message;
    sb_init(&message);

    while (cursor.byte < n) {
        size_t i = cursor.byte;
        uint32_t c;
        size_t char_length = utf8_decode_at(source, n, i, &c);
        FiniteAutomaton *automaton = NULL;
        int kind = 0; /* 0 identifier, 1 number, 2 string */

        if (py_isspace(c)) {
            advance_to(source, &cursor, i + char_length);
            continue;
        }

        if (c == '"') {
            automaton = &scanner->string;
            kind = 2;
        } else if (py_isalpha(c)) {
            automaton = &scanner->identifier;
            kind = 0;
        } else if (py_isdigit(c)) {
            automaton = &scanner->number;
            kind = 1;
        } else {
            TokenType type = TOKEN_COMMA;
            size_t length = scan_symbol(source, n, i, &type);
            if (length == 0) {
                sb_puts(&message, "Caracter invalid ");
                sb_repr(&message, source + i, char_length);
                sb_puts(&message, " la linia ");
                sb_put_size(&message, cursor.newlines + 1);
                add_error(errors, &message);
                advance_to(source, &cursor, i + char_length);
                continue;
            }
            ScanToken token = {.offset = i, .length = length, .type = type};
            VEC_PUSH(*tokens, token);
            advance_to(source, &cursor, i + length);
            continue;
        }

        size_t end = 0, end_chars = 0;
        if (!fa_longest_prefix(automaton, source, n, i, &end, &end_chars)) {
            sb_puts(&message, "Token invalid la pozitia ");
            sb_put_size(&message, cursor.index);
            sb_puts(&message, ", linia ");
            sb_put_size(&message, cursor.newlines + 1);
            add_error(errors, &message);
            advance_to(source, &cursor, i + char_length);
            continue;
        }

        if (!valid_separator(source, n, end)) {
            size_t j = end;
            while (j < n) {
                uint32_t d;
                size_t len = utf8_decode_at(source, n, j, &d);
                if (py_isspace(d) || is_separator_char(d))
                    break;
                j += len;
            }
            sb_puts(&message, "Token invalid ");
            sb_repr(&message, source + i, j - i);
            sb_puts(&message, " la linia ");
            sb_put_size(&message, cursor.newlines + 1);
            add_error(errors, &message);
            advance_to(source, &cursor, j);
            continue;
        }

        const char *value = source + i;
        size_t length = end - i;
        TokenType type;
        if (kind == 0) {
            if (in_words(KEYWORDS, sizeof KEYWORDS / sizeof *KEYWORDS, value, length))
                type = TOKEN_KEYWORD;
            else if (in_words(COOKWARE, sizeof COOKWARE / sizeof *COOKWARE, value, length))
                type = TOKEN_COOKWARE;
            else if (in_words(HEAT_LEVELS, sizeof HEAT_LEVELS / sizeof *HEAT_LEVELS, value, length))
                type = TOKEN_HEAT_LEVEL;
            else
                type = TOKEN_IDENTIFIER;
        } else if (kind == 1) {
            type = TOKEN_NUMBER;
        } else {
            type = TOKEN_STRING;
        }
        ScanToken token = {.offset = i, .length = length, .type = type};
        VEC_PUSH(*tokens, token);
        advance_to(source, &cursor, end);
    }
    sb_free(&message);
}
