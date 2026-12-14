#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "first_follow.h"
#include "grammar.h"
#include "ll1_table.h"
#include "parser.h"
#include "pif.h"
#include "report.h"
#include "scanner.h"
#include "util.h"

typedef struct {
    const char *program;
    const char *out;
    const char *grammars;
    int productions_only;
} Options;

static const char USAGE[] =
    "usage: minidsl [-h] [--out OUT] [--grammars GRAMMARS] [--productions-only]\n"
    "               [program]\n";

static void usage_error(const char *message, const char *argument)
{
    fputs(USAGE, stderr);
    fprintf(stderr, "minidsl: error: %s%s\n", message, argument ? argument : "");
    exit(2);
}

static void print_help(void)
{
    fputs(USAGE, stdout);
    fputs("\n"
          "positional arguments:\n"
          "  program               the mini-DSL source (default: inputs/lab2.txt)\n"
          "\n"
          "options:\n"
          "  -h, --help            show this help message and exit\n"
          "  --out OUT             directory for PIF.txt and ST.txt (default: output)\n"
          "  --grammars GRAMMARS   directory with grammar.txt and minidsl_grammar.txt\n"
          "                        (default: grammars)\n"
          "  --productions-only    print only the string of productions\n",
          stdout);
    exit(0);
}

/* argparse-like: long options may be abbreviated and given as --opt=value. */
static void parse_arguments(int argc, char **argv, Options *options)
{
    static const char *const names[] = {"help", "out", "grammars", "productions-only"};
    int only_positional = 0, have_program = 0;

    options->program = "inputs/lab2.txt";
    options->out = "output";
    options->grammars = "grammars";
    options->productions_only = 0;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (!only_positional && strcmp(arg, "--") == 0) {
            only_positional = 1;
            continue;
        }
        if (only_positional || arg[0] != '-' || arg[1] == '\0') {
            if (have_program)
                usage_error("unrecognized arguments: ", arg);
            options->program = arg;
            have_program = 1;
            continue;
        }
        if (strcmp(arg, "-h") == 0)
            print_help();
        if (arg[1] != '-')
            usage_error("unrecognized arguments: ", arg);

        const char *name = arg + 2;
        const char *equals = strchr(name, '=');
        size_t name_length = equals ? (size_t)(equals - name) : strlen(name);
        int match = -1, matches = 0;
        for (int k = 0; k < 4; k++) {
            if (strlen(names[k]) == name_length && strncmp(names[k], name, name_length) == 0) {
                match = k;
                matches = 1;
                break;
            }
            if (name_length > 0 && strncmp(names[k], name, name_length) == 0) {
                match = k;
                matches++;
            }
        }
        if (matches == 0)
            usage_error("unrecognized arguments: ", arg);
        if (matches > 1)
            usage_error("ambiguous option: ", arg);

        if (match == 0) {
            print_help();
        } else if (match == 3) {
            if (equals)
                usage_error("argument --productions-only: ignored explicit argument ", equals + 1);
            options->productions_only = 1;
        } else {
            const char *value;
            if (equals) {
                value = equals + 1;
            } else {
                if (i + 1 >= argc || (argv[i + 1][0] == '-' && argv[i + 1][1] != '\0'))
                    usage_error(match == 1 ? "argument --out: expected one argument"
                                           : "argument --grammars: expected one argument",
                                NULL);
                value = argv[++i];
            }
            if (match == 1)
                options->out = value;
            else
                options->grammars = value;
        }
    }
}

/* os.makedirs(path, exist_ok=True); returns 0 or an errno value. */
static int make_dirs(const char *path)
{
    size_t n = strlen(path);
    if (n == 0)
        return ENOENT;
    char *copy = xstrdup(path);
    for (size_t i = 1; i <= n; i++) {
        if (i < n && copy[i] != '/')
            continue;
        if (copy[i - 1] == '/')
            continue;
        char saved = copy[i];
        copy[i] = '\0';
        if (mkdir(copy, 0777) != 0 && errno != EEXIST) {
            int error = errno;
            free(copy);
            return error;
        }
        copy[i] = saved;
    }
    free(copy);
    struct stat info;
    if (stat(path, &info) != 0)
        return errno;
    return S_ISDIR(info.st_mode) ? 0 : EEXIST;
}

static void print_line(const char *text)
{
    fputs(text, stdout);
    fputc('\n', stdout);
}

static void print_os_error_stderr(int error, const char *path)
{
    char *message = os_error(error, path);
    fprintf(stderr, "%s\n", message);
    free(message);
}

/* Lexical analysis: scans the program and writes PIF.txt and ST.txt.
   Returns -1 to continue with the syntax analysis, else the exit code. */
static int lexical_stage(const Options *options, const char *pif_path, const char *st_path)
{
    Scanner scanner;
    char *error = NULL;
    char *grammar_path = path_join(options->grammars, "grammar.txt");
    ScannerStatus status = scanner_init(&scanner, grammar_path, &error);
    free(grammar_path);
    if (status == SCANNER_ERROR) {
        print_line(error);
        free(error);
        return 0;
    }
    if (status == SCANNER_MISSING) {
        fprintf(stderr, "%s\n", error);
        free(error);
        return 1;
    }

    char *source = NULL;
    size_t n = 0;
    if (read_file(options->program, &source, &n) != 0 || !utf8_check(source, n, NULL)) {
        free(source);
        scanner_free(&scanner);
        fprintf(stderr, "error: cannot read %s\n", options->program);
        return 2;
    }
    n = universal_newlines(source, n);

    TokenVec tokens = {.data = NULL, .len = 0, .cap = 0};
    StringVec errors = {.data = NULL, .len = 0, .cap = 0};
    scanner_scan(&scanner, source, n, &tokens, &errors);
    scanner_free(&scanner);

    if (errors.len) {
        print_line("Lexical analysis failed!");
        for (size_t i = 0; i < errors.len; i++)
            print_line(errors.data[i]);
        string_vec_free(&errors);
        free(tokens.data);
        free(source);
        return 0;
    }
    string_vec_free(&errors);

    Pif pif;
    SymbolTable table;
    create_pif(source, &tokens, &pif, &table);
    free(tokens.data);

    int result = -1;
    int failure = make_dirs(options->out);
    if (failure) {
        print_os_error_stderr(failure, options->out);
        result = 1;
    } else if ((failure = write_pif(source, &pif, pif_path)) != 0) {
        print_os_error_stderr(failure, pif_path);
        result = 1;
    } else if ((failure = write_symbol_table(source, &table, st_path)) != 0) {
        print_os_error_stderr(failure, st_path);
        result = 1;
    }
    pif_free(&pif);
    symbol_table_free(&table);
    free(source);
    if (result != -1)
        return result;

    fputs("Lexical analysis successful!\n", stdout);
    fprintf(stdout, "PIF generated: %s\n", pif_path);
    fprintf(stdout, "Symbol Table generated: %s\n", st_path);
    return -1;
}

/* Syntax analysis of the tokens read back from PIF.txt. */
static int syntax_stage(const Options *options, const char *pif_path)
{
    Cfg grammar;
    char *error = NULL;
    char *grammar_path = path_join(options->grammars, "minidsl_grammar.txt");
    int failed = cfg_load(grammar_path, &grammar, &error);
    free(grammar_path);
    if (failed) {
        print_line(error);
        free(error);
        return 0;
    }

    FirstFollow ff;
    LL1Table table;
    PifTokens tokens = {.buffer = NULL, .data = NULL, .len = 0, .cap = 0};
    int code = 0;
    ff_compute(&ff, &grammar);
    ll1_build(&table, &grammar, &ff);

    if (ll1_conflicts(&table, &error)) {
        print_line(error);
        free(error);
    } else if (pif_read_tokens(pif_path, &tokens, &error)) {
        print_line(error);
        free(error);
    } else {
        ParseResult result;
        if (ll1_parse(&grammar, &table, &tokens, !options->productions_only, &result)
            == PARSE_INDEX_ERROR) {
            fputs("IndexError: list index out of range\n", stderr);
            code = 1;
        } else {
            fputc('\n', stdout);
            print_result(stdout, &grammar, &result, &tokens, options->productions_only);
        }
        parse_result_free(&result);
        pif_tokens_free(&tokens);
    }

    ll1_free(&table);
    ff_free(&ff);
    cfg_free(&grammar);
    return code;
}

int main(int argc, char **argv)
{
    static char output_buffer[1 << 16];
    Options options;

    setvbuf(stdout, output_buffer, _IOFBF, sizeof output_buffer);
    parse_arguments(argc, argv, &options);
    py_init_locale();

    char *pif_path = path_join(options.out, "PIF.txt");
    char *st_path = path_join(options.out, "ST.txt");
    int code = lexical_stage(&options, pif_path, st_path);
    if (code == -1)
        code = syntax_stage(&options, pif_path);
    free(pif_path);
    free(st_path);

    if (fflush(stdout) != 0 && code == 0)
        code = 1;
    return code;
}
