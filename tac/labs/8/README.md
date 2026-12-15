# Lab 8: GenAI translation of the Mini-DSL parser to C, compared with bison/flex

Task: `task.md`. Plan: `plan.md`. Documentation (the deliverable): `docs/documentation.md`.

The parser being translated is Lab 7's: the scanner (finite automata from `grammars/grammar.txt`), the
PIF and Symbol Table, and the generic LL(1) parser over `grammars/minidsl_grammar.txt`.

```
tools/oracle.py   Lab 7 (Python, imported unchanged) with a command line: the reference
genai/            C written by Claude Code (claude -p) from the prompts in prompts/
yacc/             the same scanner and grammar with flex + bison (minidsl.l, minidsl.y, support.c)
prompts/          every prompt sent to the GenAI and its full reply (src/ = prompt texts)
tests/programs/   corpus: valid/, invalid_syntax/, invalid_lexical/, unicode/, oracle_quirks/
tools/            ask.sh (send a prompt), compare.sh (differential test), gen.py (program
                  generator), fuzz.py (differential fuzzing), grammar_cases.sh (bad grammar
                  files), unicode_sweep.py (every code point), bench.py (R3 measurements)
tests/grammars/   grammar directories for grammar_cases.sh
results/          CSVs from bench.py, fuzzing results
```

All three take the same arguments and print the same output (Lab 7's `main.py`):

```
minidsl [program] [--out DIR] [--grammars DIR] [--productions-only]
```

## Running

```bash
(cd genai && python3 gen_unicode_tables.py unicode_tables.h)   # only if the header is missing
make -C genai && make -C yacc                       # needs gcc, bison, flex
yacc/minidsl inputs/lab2.txt                         # full output: productions, derivation, tree
genai/minidsl inputs/lab2.txt --productions-only
python3 tools/oracle.py inputs/lab2.txt              # reference

tools/compare.sh tests/programs/*/*                  # oracle vs genai vs yacc, byte for byte
tools/compare.sh -p tests/programs/*/*               # same, --productions-only
python3 tools/fuzz.py --n 2000                       # differential fuzzing
tools/grammar_cases.sh                               # broken / non-LL(1) / missing grammar files
python3 tools/unicode_sweep.py genai/minidsl         # scanner on every Unicode code point
python3 tools/bench.py                               # compile/run time, memory, LOC -> results/
                                                     # (~20 min; Python at 1e6 statements needs ~8 GB;
                                                     #  --sizes 1000000 re-runs one size only)
make -C genai asan && make -C yacc asan              # AddressSanitizer + UBSan builds (replace minidsl:
                                                     # rebuild with make clean && make before bench.py)
```
