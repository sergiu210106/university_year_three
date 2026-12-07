# Lab 7: LL(1) parser for the Mini-DSL

Task: `task.md`. Presentation notes and a guide to every file: `information.md`.

Run from this folder:

```bash
python3 parse_sequence.py grammars/seminar_grammar.txt "a * ( a + a )" --tables --trace   # Requirement 1
python3 main.py                                                                            # Requirement 2
python3 -m unittest                                                                        # tests
```

```
main.py, parse_sequence.py   entry points (Req 2, Req 1)
ll1/        LL(1) parser: grammar, FIRST/FOLLOW, table, parser, tree, derivation, PIF reader
lexer/      scanner from the previous labs (produces the PIF)
grammars/   seminar, Mini-DSL (LL(1)), original lab1 BNF, regular grammars for the scanner
inputs/     sample DSL programs
output/     generated PIF.txt, ST.txt
docs/       documentation deliverable
tests/      unit tests
extra/      not part of this lab: Lab 5 analyzer, PLY-based parser
```
