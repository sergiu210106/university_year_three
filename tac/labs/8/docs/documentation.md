# Lab 8: GenAI translation of the Mini-DSL parser to C, compared with yacc

The Mini-DSL parser is the one from Lab 7. Its parts are:
- a scanner built from finite automata (`grammars/grammar.txt`)
- the PIF and the Symbol Table, written to `PIF.txt` and `ST.txt`
- a generic LL(1) parser that reads `grammars/minidsl_grammar.txt` (54 productions), computes FIRST/FOLLOW and the LL(1) table, and prints the productions string, the leftmost derivation and the father/sibling table.

The three implementations compared here are:

| Name | What it is | Where |
|---|---|---|
| **oracle** | Lab 7 itself (Python), imported unchanged, with a command line added | `tools/oracle.py` |
| **genai** | the C translation written by a GenAI tool from the prompts in R1 | `genai/` |
| **yacc** | the same scanner and grammar written by us with flex + bison | `yacc/` |

All three take the same arguments and must produce the same output, byte for byte:

```
minidsl [program] [--out DIR] [--grammars DIR] [--productions-only]
```

The output on stdout is Lab 7's (`Lexical analysis successful!`, `ACCEPTED`, `Productions: …`, `Derivation: …`, `Parse tree:`, or the lexical/syntax errors), and DIR gets `PIF.txt` and `ST.txt`. `--productions-only` leaves out the derivation and the tree. It is needed for large programs: every derivation step prints the whole sentential form, so that output grows quadratically with the program.

Environment (`results/environment.txt`): Intel Core i7-1065G7 (8 threads), Linux 7.0, gcc 15.2, GNU Bison 3.8.2, flex 2.6.4, Python 3.14.4.

---

## R1: Translating the parser to C with GenAI

**Tool.** Claude Code 2.1.346 (2.1.347 for prompt 04) in non-interactive mode (`claude -p`), model `claude-opus-5-5`. The prompts were sent by `tools/ask.sh`, which:
- pastes the Python sources into the prompt (`@include` lines), so the prompt shows exactly what the model saw
- runs the model in `genai/` with permission to write files there and nothing else: **no shell**, so it could not compile or test its code; **no reads outside `genai/`**, so it could not see our tests, this plan or the bison version
- continues the same conversation for every later prompt (`--resume`)
- saves the prompt and the complete reply in `prompts/NN-name.md`, and the raw JSON in `prompts/raw/`.

The C code in `genai/` was not edited by hand. Every change came from a prompt below. The one generated file, `unicode_tables.h`, is the output of the GenAI's own script `gen_unicode_tables.py`, run by us as it instructed.

### The sequence of prompts

| # | Prompt (full text in `prompts/src/`, reply in `prompts/`) | Result |
|---|---|---|
| 01 | **translate**: the task, the constraints, and the sources pasted inline (`tools/oracle.py`, `7/main.py`, `7/lexer/*.py`, `7/ll1/*.py`, both grammar files). The constraints:<br>• C11, standard library only, clean with `-Wall -Wextra -Wpedantic -Werror`<br>• keep the design: grammars read at runtime, FIRST/FOLLOW by columns, conflict detection, explicit stack, tokens read back from `PIF.txt`<br>• the command line above<br>• byte-identical output, including the Romanian messages, `ε` and Python's `repr()`<br>• no recursion that grows with the input, all memory freed<br>• one `.c`/`.h` pair per module plus a Makefile | 19 C files + Makefile (2,920 lines of code; 2,866 after prompt 02), 35 turns, 35 min. It said clearly that the code was not compiled. Before writing any file it hit the limit of 128,000 output tokens per response; Claude Code resumed it automatically with its own "resume directly" message, not a prompt of ours. |
| 02 | **fix-unicode**: our test results, then bugs B1 and B2 (below) with failing inputs and expected vs actual output. The fix must not depend on the C library or the locale, and must come from a Python script that generates C tables, since the model cannot run Python. | Wrote `gen_unicode_tables.py` and changed `util.c` and the Makefile. **Interrupted** by an account usage limit after 9 turns, when all the edits had already been applied: only the final reply was lost. |
| 02b | **continue**: "your previous turn was cut off, finish the fix, check consistency, tell me how to run the script" | The fix was already complete; it checked the files and gave the command `python3 gen_unicode_tables.py unicode_tables.h`. |
| 03 | **explain**: write `DESIGN.md`: the Python→C mapping, the scanner, ε/`$` and table representation, no-recursion design, memory ownership, and what could not be reproduced. No code changes. | `genai/DESIGN.md` (509 lines). The C files were not changed (checked with checksums). |
| 04 | **fix-unicode-rerun**: the text of prompt 02 sent again the next day, in the same session, because 02 had lost its reply to the usage limit | It recognised the repeated report, checked `util.c`, the Makefile and our example code points against `unicode_tables.h`, and answered that both bugs were already fixed. It changed nothing (checked with checksums). |

The session cost was about $11.20. Before prompt 01 succeeded there were two runs we stopped and that are not part of the sequence:
1. The first hung, because `claude -p` waited for input on stdin; `ask.sh` now closes stdin.
2. The second could read the whole repository, and it started reading `plan.md` and our test programs. Seeing the tests would have biased R2, so we stopped it and restricted reads to `genai/`.

### What was generated

`genai/DESIGN.md` has the full mapping. In short:

| C file | Translates |
|---|---|
| `util.c/.h` | dynamic arrays, string hash map, file reading with Python's UTF-8 decoding and universal newlines, `str.isspace/isalpha/isdigit/isprintable`, `repr()`, `[Errno N] …` messages, `os.path.join` |
| `regular_grammar.c/.h` | `lexer/regular_grammar.py`: regular grammars → NFA |
| `scanner.c/.h` | `lexer/scanner.py`: longest prefix, separator check, error messages |
| `pif.c/.h` | `create_pif`, `write_pif`, `write_symbol_table` (main.py) and `ll1/pifreader.py` |
| `grammar.c/.h` | `ll1/context_free_grammar.py` |
| `first_follow.c/.h` | `ll1/first_follow.py` (columns as bitsets) |
| `ll1_table.c/.h` | `ll1/ll1_table.py` (dense table, conflicts in a fixed order) |
| `parser.c/.h` | `ll1/ll1_parser.py`: configurations with an explicit work stack, tree in one array |
| `report.c/.h` | `ll1/report.py`, `derivation.py`, `parse_tree.py`, `text_table.py`: output streamed to stdout |
| `main.c` | `main.py` / `tools/oracle.py` |

---

## R2: Validating the generated code

### Process

The reference is the oracle (Lab 7's own code). `tools/compare.sh` runs both on the same program and compares stdout, stderr, exit code, `PIF.txt` and `ST.txt` byte for byte. The C code was not edited by hand: every fix went back to the GenAI as a prompt with the failing input.

| Check | How | Result (final) |
|---|---|---|
| Build | `gcc -std=c11 -Wall -Wextra -Wpedantic -Werror` | no warnings |
| Test programs | `compare.sh` on the 64 programs in `tests/programs/` (Lab 7's valid and invalid programs, `lab2.txt`, `ex1`, and the edge cases below), with and without `--productions-only` | 64/64 identical |
| Memory | the same programs with ASan + UBSan (`make asan`) | no errors or leaks |
| Grammar files | `tools/grammar_cases.sh`: 11 broken, non-LL(1), missing or different grammars (`tests/grammars/`) | 11/11 identical |
| Fuzzing | `tools/fuzz.py --n 2000`: 2,000 generated programs and 2,000 copies with one token or character changed | 4,000/4,000 identical |
| Large inputs | against the oracle: 100,000 statements, 3,000 nested blocks; against yacc: 1,000,000 statements, 100,000 nested blocks | identical, no crash |
| Unicode | `tools/unicode_sweep.py`: every code point from U+0080 to U+10FFFF | 0 differ (6,536 before the fix) |

Edge cases: empty files; `0`, `007`, `12abc`; empty, double-spaced and unterminated strings; `a==b` without spaces; empty `DEF`/`IF`/`FOR` bodies; lowercase keywords; tabs, CRLF, a lone `\r`, `\v`; 200 distinct symbols (Symbol Table collisions); very long identifiers, strings and numbers; a NUL byte, invalid UTF-8, a BOM; non-ASCII letters, digits, spaces and emoji.

### Bug report

| Id | Input | Expected (oracle) | Actual (genai) | Cause | Fix | Status |
|---|---|---|---|---|---|---|
| B1 | `SET x = Ⅻ` (U+216B) | `Caracter invalid 'Ⅻ' la linia 1` | `Token invalid la pozitia 8, linia 1` | `py_isalpha()` used glibc's `iswalpha()`, which accepts more characters than Python's `isalpha()` (6,403 code points differ) | prompts 02/02b: lookup tables generated from Python's own `str` methods (`gen_unicode_tables.py` → `unicode_tables.h`) | fixed |
| B2 | `OUTPUT` followed by U+0890 | `Caracter invalid '࢐' la linia 1` | the raw character, unescaped | `py_isprintable()` used `iswprint()`, so `repr()` did not escape 133 code points | same as B1 | fixed |

Both bugs affect only non-ASCII input; on ASCII input the first version was already identical to Lab 7. The GenAI listed the few things it does not reproduce exactly in `genai/DESIGN.md` (section 5); none show up in the tests.

**A bug in Lab 7 itself.** It is kept, because the C must match Lab 7.

| Id | Input | Lab 7 (and genai) | Correct | Cause |
|---|---|---|---|---|
| O1 | `OUTPUT CUVANTE` | `REJECTED: syntax error: the sequence ended unexpectedly` | ACCEPTED | `PIFReader` takes any PIF line starting with `CUVANT` for the header line and drops it |

The tests for O1 are in `tests/programs/oracle_quirks/`. The yacc version does not have it, because it does not read `PIF.txt` back.

---

## R3: GenAI C vs yacc

### 1. Syntactic comparison: textually different, semantically the same

The two programs have nothing in common textually:

| | genai | yacc |
|---|---|---|
| Parsing method | LL(1), top-down. FIRST/FOLLOW and the table (28 nonterminals × 35 columns, 105 production cells) are **computed at runtime** from `minidsl_grammar.txt`. | LALR(1), bottom-up. bison computes **89 states at build time** (0 conflicts, `yacc/minidsl.output`) and stores them as the compressed arrays `yypact`, `yydefact`, `yytable`, `yycheck` in `minidsl.tab.c`. |
| Parser loop | `ll1_parse()` (`genai/parser.c:57-142`). Pop the head of the work stack: on a terminal, `pop`; on a nonterminal, push the right side of `M(A, a)` and record its number. | `yyparse()` (generated). Shift, or reduce by rule n, which runs the action `node(n, …)`. |
| Productions | One generic line records production n: `result->productions[...] = p->number` (`parser.c:138`). | 54 actions in `minidsl.y`, one per production, in the same order as the grammar file, so bison's rule n is production n. |
| Scanner | NFAs built at runtime from `grammar.txt`, simulated over Unicode code points. | flex DFA built at build time from regular expressions, working on bytes (`minidsl.l`). |
| Output order | Productions are emitted in the order the parser expands them. | Reductions come in post-order (a rightmost derivation in reverse). `support.c` rebuilds the leftmost order with an iterative preorder walk of the tree. |

Why they are semantically the same:
1. **Same language.** Both use the same 54 productions. An LL(1) grammar is LR(1), and bison found no LALR(1) conflicts, so both parsers accept exactly L(G).
2. **Same tree, same string.** Both grammars are unambiguous, so a program has one parse tree. The LL(1) parser records production n each time it expands the leftmost nonterminal, which is a **preorder** of that tree. The yacc version builds the same tree bottom-up and prints a preorder of it. So the productions string, the derivation and the father/sibling table are the same.
3. **Same error position.** LL(1) and LR(1)/LALR(1) parsers both have the *correct-prefix property*: they stop at the first token that cannot continue a valid program. So both report the same token. LALR may do a few extra reductions first, but it never shifts that token.
4. **Same scanner, for ASCII.** The flex rules mirror the automata: an identifier is letters only, a number is `[1-9][0-9]*`, and a string is `"[A-Za-z0-9]+( [A-Za-z0-9]+)*"`. Longest prefix plus the separator check becomes a rule `token{NONSEP}+` that reports the whole run. A `0` or a lone `"` that the automaton rejects is reported on one character.
5. **Evidence.** The results in section 2.

### 2. Behavioural comparison

Each version compiled and run on the same inputs:

| Input set | genai vs oracle | yacc vs oracle | genai vs yacc |
|---|---|---|---|
| 40 ASCII corpus programs (`valid/`, `invalid_syntax/`, `invalid_lexical/`), both modes | identical | identical | identical |
| 4,000 fuzzed programs (ASCII) | identical | identical | identical |
| 1,000,000 statements; 100,000 nested blocks | (oracle: see table 3) | — | identical output, PIF and ST |
| 22 non-ASCII programs (`unicode/` + 2 in `invalid_lexical/`) | identical | **13 differ** | 13 differ |
| All code points (`unicode_sweep.py`) | 0 differ | **1,111,935 differ** | |
| 2 programs with a `CUVANT…` identifier (O1, `oracle_quirks/`) | identical (both reject) | **differ** (accept) | differ |
| Grammar files (`tests/grammars/`) | identical | not applicable: yacc has the grammar built in and only checks that the files exist | |

The differences, all in the yacc version:
- **Non-ASCII input.** flex works on bytes and has no idea of Unicode letters or spaces.
  - A non-ASCII letter such as `é` becomes two `Caracter invalid` errors, one per byte. Python gives one `Token invalid la pozitia …`.
  - A non-ASCII space (U+00A0, U+2003, U+0085) is an error instead of a separator.
  - Error offsets count bytes instead of characters.

  Making flex Unicode-aware would mean writing the UTF-8 ranges of every letter class by hand.
- **O1.** The yacc version takes the tokens from memory instead of reading `PIF.txt` back, so it has no header-line confusion.
- **Grammar files.** The bison grammar is compiled in, so `--grammars` cannot change the language. Lab 7 and genai read it at runtime: `tests/grammars/tiny_lang` parses a different language with no recompiling.
- **Stack limits.** Every list in the grammar is right-recursive, so the bison stack grows with the program. With the default `YYMAXDEPTH` of 10,000, a program of 9,990 `OUTPUT x` lines is accepted, but one of 10,000 fails with "memory exhausted", so we raised it to 2·10⁸. genai's explicit stack is a growing array and has no such limit.

### 3. Compile time and run time

Compile time, median of 10 runs (`results/compile.csv`):

| | genai | yacc |
|---|---|---|
| generate the parser (bison + flex) | — | 0.12 s |
| `gcc -O0` | 0.79 s (10 files) | 0.33 s (3 files) |
| `gcc -O2` | 2.63 s | 1.25 s |
| **total, -O2** | **2.63 s** | **1.37 s** |

Run time on generated programs (`tools/gen.py --seed 2026`; `--productions-only`, so the time includes scanning, writing and reading the PIF/ST and parsing). Median of 5 runs after a warm-up (Python: a single run after the warm-up above 10,000 statements), measured with `/usr/bin/time` (`results/run.csv`):

| Statements | Input | genai | yacc | Python (Lab 7) | genai / yacc | Python / genai |
|---:|---:|---:|---:|---:|---:|---:|
| 1,000 | 0.04 MB | 0.01 s, 2 MB | <0.01 s, 2 MB | 0.26 s, 24 MB | — | 26× |
| 10,000 | 0.4 MB | 0.10 s, 9 MB | 0.07 s, 10 MB | 1.97 s, 100 MB | 1.4× | 20× |
| 100,000 | 3.8 MB | 1.07 s, 67 MB | 0.75 s, 78 MB | 26.3 s, 850 MB | 1.4× | 25× |
| 1,000,000 | 38 MB | 10.58 s, 491 MB | 6.76 s, 649 MB | 338 s, 8.1 GB | 1.6× | 32× |

- Both C versions scale linearly. yacc is about 1.4–1.6 times faster than genai at every size, and both are 20–32 times faster than Python.
- genai is slower because it copies Lab 7's design:
  - it builds the grammar, FIRST/FOLLOW and the table at startup
  - it writes `PIF.txt` and **parses it back**
  - its scanner simulates NFAs over decoded code points instead of running a precompiled byte DFA.
- yacc uses about 10–30% more memory, because it keeps a node for every reduction (needed to rebuild the leftmost order). genai with `--productions-only` builds no tree.
- Python's memory is linear too, just large: 24 MB → 100 MB → 850 MB → 8.1 GB, about 10 times for each 10 times more input, or roughly 8 KB per statement. Its time grows about 13 times per step, a little worse than linear. Lab 7's quadratic parts do not run here: `source.count` is only called for lexical errors, and with `--productions-only` no derivation is built.
- With the full output (derivation + tree), both C versions are limited by the size of the derivation, which is quadratic in the program size for all three.

### 4. Code size

| Code (non-blank, non-comment lines; `results/loc.csv`) | Files | Lines |
|---|---:|---:|
| genai: C written by the GenAI | 19 | 2,866 |
| genai: `gen_unicode_tables.py` (GenAI) → `unicode_tables.h` (generated) | 1 → 1 | 86 → 410 |
| yacc: grammar and scanner specification (`minidsl.y`, `minidsl.l`) | 2 | 155 |
| yacc: hand-written support (`support.c/.h`: PIF/ST, tree walks, output, driver) | 2 | 534 |
| yacc: generated by bison and flex (`minidsl.tab.c/.h`, `lex.yy.c`) | 3 | 2,335 |
| Lab 7 Python (`main.py`, `lexer/`, `ll1/`), for reference | 14 | 763 |

| Binary (`-O2`, `text` segment) | genai | yacc |
|---|---:|---:|
| bytes | 60,959 | 33,517 |

The GenAI translation is 3.8 times the size of the Python it translates (2,866 lines vs 763): C has no sets, dictionaries, strings or `repr()`, so `util.c` alone is about 570 lines. The yacc version needs only 689 lines written by hand (155 of them grammar and regular expressions), 4.2 times fewer than the GenAI C; the remaining 2,335 lines are generated. The cost of that is flexibility: the yacc parser is fixed to one grammar, while the GenAI one, like Lab 7, takes any LL(1) grammar as input.

### Conclusions

- The GenAI produced a working, warning-free, leak-free C translation in one prompt. On ASCII input it was byte-identical to Lab 7 from the start, across 4,000 fuzzed programs and inputs with millions of statements. The only bugs (B1, B2) were in the emulation of Python's Unicode functions. One prompt with concrete failing inputs fixed them, and the fix is verified on all 1.1 million code points.
- It kept even Lab 7's bug O1, because the prompt asked for identical output. A translator copies bugs faithfully; finding O1 needed a second, independent implementation.
- Compared with yacc, the GenAI code is about 1.4–1.6 times slower and 4.2 times more hand-maintained code (2,866 lines vs 689 written by hand for yacc). It is also more general: it reads its grammars at runtime and handles Unicode exactly like Python, where flex works on bytes.

## Reproducing

```bash
make -C genai && make -C yacc            # yacc needs bison and flex
tools/compare.sh tests/programs/*/*      # R2/R3.2: oracle vs genai vs yacc (-p for --productions-only)
tools/grammar_cases.sh                   # grammar-file handling
python3 tools/fuzz.py --n 2000           # differential fuzzing
python3 tools/unicode_sweep.py genai/minidsl
python3 tools/bench.py                   # R3.3, R3.4 -> results/
```
