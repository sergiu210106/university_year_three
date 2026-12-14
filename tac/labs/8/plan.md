# Lab 8 plan: GenAI translation of the Lab 7 Mini-DSL parser to C, compared with bison

## Context

`8/task.md` (team of 2, 1 week, due ~2026-12-21) asks us to take the Mini-DSL parser and do three things:
- **R1**: translate its source code to C with GenAI and record the prompt sequence.
- **R2**: validate the generated C and write a bug report.
- **R3**: compare it with yacc/ANTLR output on semantics, behaviour, compile and run time on very large DSL programs, and LOC.

Deliverables: one doc and the C sources.

The parser being translated is **Lab 7** (`labs/7`): the recipe DSL (`INPUT/OUTPUT/DEF/SET/PUT … IN POT ON LOW FOR n MINUTES/IF/FOR`).
- The scanner uses finite automata built from `grammars/grammar.txt` (`lexer/scanner.py`, `lexer/regular_grammar.py`).
- `main.py::create_pif` writes `PIF.txt` and `ST.txt` (64-bucket hash, sum of ASCII codes mod 64).
- A generic LL(1) parser (`ll1/*`) reads `grammars/minidsl_grammar.txt` (54 productions) and computes FIRST/FOLLOW and the LL(1) table.
- It prints ACCEPTED/REJECTED, the productions string, the leftmost derivation, and the father/sibling table (`ll1/report.py::format_result`).

Decisions so far:
- **GenAI** = fresh `claude -p` sessions. The prompts and replies are saved verbatim, and all GenAI C comes from those replies.
- **Scope** = the Req 2 pipeline only (`main.py` + `lexer/` + `ll1/`). `parse_sequence.py` is out.
- **Baseline** = flex + bison. ANTLR 4 has no C target.

## Layout (all new, under `labs/8/`; Lab 7 is not modified)

```
8/README.md                 how to build and run everything
8/docs/documentation.md     the deliverable doc (R1, R2, R3)
8/grammars/                 copies of 7/grammars/grammar.txt + minidsl_grammar.txt (read at runtime by genai C)
8/prompts/NN-<name>.md      each prompt + the full reply; session.json (session id, model, CLI version)
8/genai/                    C written by claude -p + Makefile
8/yacc/                     minidsl.l, minidsl.y, support.c (PIF/ST, tree, output), Makefile
8/tools/oracle.py           CLI wrapper around Lab 7 (imports 7/lexer, 7/ll1, 7/main.create_pif; same flags as the C)
8/tools/ask.sh              sends a prompt to claude -p and logs it
8/tools/compare.sh          runs oracle / genai / yacc on one input, diffs stdout + exit code + PIF.txt + ST.txt
8/tools/gen.py              seeded generator of valid programs of N statements, plus a mutation mode
8/tools/fuzz.py             gen + mutations → compare.sh, keeps the inputs that differ
8/tools/bench.py            compile + run timings, RSS, LOC → results/*.csv + plots
8/tests/programs/{valid,invalid_syntax,invalid_lexical}/
8/results/
```

## Common interface (all three implementations)

```
minidsl [program] [--out DIR] [--productions-only]
  default program: inputs/lab2.txt; writes DIR/PIF.txt, DIR/ST.txt (DIR default ./output)
  stdout: exactly Lab 7's main.py output (Lexical analysis…/ACCEPTED/Productions/Derivation/Parse tree, or REJECTED: …)
  --productions-only: print ACCEPTED/REJECTED + Productions only
```

`--productions-only` is needed for R3. Each derivation step prints the whole sentential form, so that output grows as O(n²) and large inputs would be impossible to print. The absolute `PIF generated: <path>` lines differ between implementations, so `compare.sh` normalizes them.

## Step 0: setup

- `! sudo apt install bison flex valgrind cloc hyperfine` (none of these is installed; gcc 15.2 and `claude` 2.1.346 are)
- Copy the grammars, the inputs (`7/inputs/lab2.txt`, `ex1`) and the program strings from `7/tests/test_ll1.py` (`test_valid_programs`, `test_invalid_programs`, l.129–158) into `tests/programs/`.
- Write `tools/oracle.py`, reusing `Scanner`, `create_pif`/`write_pif`/`write_symbol_table`, `ContextFreeGrammar`, `LL1Parser`, `PIFReader` and `format_result` from Lab 7, and adding argv. Check that `oracle.py 7/inputs/lab2.txt` gives the same output as `python3 7/main.py`.

## Step 1 (R1): GenAI translation via `claude -p`

`tools/ask.sh NN name`:
1. Builds the prompt from `prompts/NN-name.md` plus the Lab 7 sources it needs, pasted inline, so the doc shows exactly what the model saw.
2. Runs `claude -p` in `8/genai/` with `--output-format json --permission-mode acceptEdits --allowedTools Write,Edit,Read`. Bash is not allowed: the model cannot compile or test, so all validation is ours.
3. Uses `--resume <session_id>` after prompt 01, so the fix prompts continue the same conversation.
4. Appends the full reply, the cost/turns and the model id to the prompt file.

Planned sequence (prompts 04+ depend on what R2 finds):
1. **01-translate**: the sources of `main.py`, `lexer/*.py` and `ll1/*.py` (minus `parse_sequence.py`), the two grammar files, the interface above, and the constraints:
   - C11, no external libraries, `gcc -std=c11 -Wall -Wextra -Werror`
   - keep the generic LL(1) design: read the grammar file at runtime, FIRST/FOLLOW by columns, a table with conflict detection
   - no recursion whose depth grows with the input; byte-identical output, including the Romanian error messages
2. **02-build**: a Makefile (`make`, `make asan`, `make clean`), plus a short Python→C mapping of files and functions (used in the doc).
3. **03-explain**: how the scanner reproduces longest-prefix + `valid_separator`, how `ε` and `$` are represented, and the memory ownership rules.
4. **04+ fix-<bug>**: one per bug from R2: the failing input, the expected (oracle) and actual output. No hand edits to `genai/`. If one is unavoidable, mark it in the doc.

## Step 2: bison/flex baseline (`yacc/`), written by hand

- **`minidsl.l`**: mirrors `Scanner.scan`.
  - Identifiers: letters only. Keywords, cookware and heat levels go by the same sets.
  - Numbers: `[1-9][0-9]*`, so `0` is invalid.
  - Strings: from the `[string]` automaton, `\"[A-Za-z0-9]+( [A-Za-z0-9]+)*\"`.
  - Comparators, `=` and `,`.
  - Longest prefix followed by the separator check (whitespace/EOF/`,=<>!`). Otherwise an error over the run up to the next separator.
  - The same three Romanian error messages with line and offset. All errors are collected before any parsing.
- **`minidsl.y`**: the 54 productions of `minidsl_grammar.txt` in the same order (`%empty` for ε). Each action builds a node with the production number and children. The tree is the same as the LL(1) parse tree, so an **iterative preorder** traversal gives exactly the LL(1) productions string. Derivation (port of `derivation.py`) and father/sibling numbering (port of `parse_tree.py`) work from the tree.
  - `yyerror` reports Lab 7's `syntax error at token N: 'lexeme'` / `the sequence ended unexpectedly`. Both LL(1) and LALR(1) detect the error at the first invalid token, so the positions should match. Verify this in R3.2.
  - Raise `YYMAXDEPTH`: every list in the grammar is right-recursive, so the default of 10000 runs out on large programs.
  - Check `bison -v` → `minidsl.output` has 0 conflicts.
- **`support.c`**: `create_pif`/ST (sum of ASCII codes mod 64, codes in first-seen order), writes `PIF.txt`/`ST.txt`, and the output formatting (`text_table.py::format_grid` widths).

## Step 3 (R2): validation (goes into the doc + bug report)

| Check | How | Pass |
|---|---|---|
| Clean build | `-std=c11 -Wall -Wextra -Wpedantic -Werror` | no warnings |
| Memory | `make asan` (ASan+UBSan) + `valgrind --leak-check=full` on the corpus | 0 errors/leaks |
| Golden | `compare.sh` oracle vs genai on `tests/programs/**` + `7/inputs/*` | stdout, exit code, PIF.txt, ST.txt identical |
| Grammar handling | the 4 bad-grammar cases from `test_bad_grammar_file` + a non-LL(1) grammar | same error text as the oracle |
| Edge cases | see below | identical to the oracle |
| Differential fuzz | `fuzz.py`: ~10k generated programs + single-token insert/delete/swap mutations | 0 diffs, or each one triaged |
| Stress | 1e6 statements, deep `DEF`/`FOR`/`IF` nesting (1e5) | no crash (no recursion) |

Edge cases:
- empty file, whitespace only
- `0`, `007`, `12abc`, `abc1`
- `""`, `"a  b"` (double space), `"a "`, `"ab` unterminated, strings with digits
- `==`/`!=`/`>=`/`<=` next to identifiers without spaces
- `,` at end of line (the `ex1` case)
- an `IF` without and with `ELSE`, an empty `DEF` body (statement_list → ε)
- lowercase keywords (`input` is an identifier)
- tabs/CRLF, a non-ASCII character
- more than 64 distinct symbols (ST bucket collisions)
- a missing input or grammar file

**Bug report table**: id, input, expected, actual, root cause, fixing prompt, status. Oracle bugs found along the way are listed separately and **not** fixed in the C, because the C must match the oracle.

## Step 4 (R3): GenAI C vs bison C

1. **Syntactic.** They are textually unrelated: a runtime-built LL(1) table with an explicit stack, against bison's compile-time LALR tables (`yytable`/`yycheck`) plus flex DFA tables. Show the equivalence with:
   - a mapping table of the 54 productions: where GenAI emits `n` (push of production n) and which bison action creates node n
   - a side-by-side of the lexical rules (FA from `grammar.txt` vs flex regexes)
   - the argument that LL(1) leftmost order = preorder of the LALR-built tree for the same grammar
   - the empirical evidence from item 2
2. **Behavioural.** `compare.sh` with all three on the whole corpus + fuzz set. Table of every difference (error text/position, exit code, empty input, resource limits on huge inputs).
3. **Compile + run time.**
   - `gen.py` for N = 1e3, 1e4, 1e5, 1e6 (and 1e7 if memory allows) statements: a mix of all statement kinds, long ingredient lists and nesting. Identifiers avoid keyword/cookware/heat words, and numbers are never 0.
   - Compile: `gcc -O0` and `-O2` for each version, median of 10. bison+flex generation time is reported separately.
   - Run: `hyperfine --warmup 2 --runs 10` with `--productions-only --out /tmp-dir`, peak RSS from `/usr/bin/time -v`. The Python oracle is a third line for context.
   - Record the CPU, gcc, bison and flex versions. Plot a log-log time vs N graph.
4. **LOC** (item 1 differs): `cloc` for
   - GenAI C
   - bison/flex inputs (`.l`+`.y`) + `support.c`
   - bison/flex generated C (`minidsl.tab.c`, `lex.yy.c`)
   - the original Python, for reference
   - plus `size` of each binary.

## Step 5: documentation (`docs/documentation.md`)

1. Intro + interface.
2. R1: the tool/model/version, the numbered prompt list with a one-line summary of each reply (full text in `prompts/`), and the architecture of the generated C.
3. R2: the validation process table, the corpus, the bug report.
4. R3: the four comparisons with tables and plots, and conclusions.
5. How to reproduce.

## Split (2 people)

| Day | A: GenAI + validation | B: baseline + tooling |
|---|---|---|
| 1 | setup, oracle.py, ask.sh, prompts 01–03 | minidsl.l/.y/support.c |
| 2 | golden + edge-case corpus, asan/valgrind | compare.sh, gen.py; baseline matches oracle |
| 3 | fix prompts, bug report | fuzz.py, fuzz both versions |
| 4 | freeze genai/ | bench.py, timings, plots, LOC |
| 5 | doc R1/R2 | doc R3 |
| 6–7 | rerun everything from clean, review, buffer | |

## Verification (end to end)

- `make -C 8/genai && make -C 8/yacc` build cleanly with `-Werror`, and `make asan` runs clean on the corpus.
- `tools/compare.sh` reports 0 diffs for all 3 implementations on `tests/programs/**`, `7/inputs/lab2.txt` (ACCEPTED, productions `1 2 4 11 46 …`) and `7/inputs/ex1` (REJECTED).
- `tools/fuzz.py --n 10000` finishes with 0 untriaged diffs.
- `tools/bench.py` writes `results/*.csv` + plots, and the 1e6 input runs to completion in both C versions.
- Every file in `genai/` is traceable to a reply in `prompts/` (no unlogged edits).
- Commit at the end only when asked: on master, only `tac/labs/8` paths, short message (`tac: lab 8 …`), no co-author line.
