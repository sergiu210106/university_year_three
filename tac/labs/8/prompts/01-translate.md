# Prompt 01-translate

Sent with `claude -p` (2.1.346 (Claude Code)), 2026-12-14T09:58:48+02:00.
Session: `2277d659-cc64-4ea1-b96a-cd8d3d674726`
Model: claude-opus-5-5; turns: 35; duration: 2078 s; cost: this prompt $6.64; session so far $6.64

Note: at 10:16:36, before any file was written, the model hit its limit of 128,000 output
tokens per response. Claude Code resumed it automatically with its own message ("Output token
limit hit. Resume directly…"); we sent nothing in between.

## Prompt (as sent; included files shown by name)

````text
You are translating a small Python project to C. The project is a syntactic analyzer for a
recipe mini-DSL (university lab on compilers): a scanner built from finite automata, a
Program Internal Form (PIF) and Symbol Table (ST) written to files, and a generic LL(1)
parser that reads a context-free grammar from a text file, computes FIRST and FOLLOW,
builds the LL(1) table, parses the PIF and prints the string of productions, the leftmost
derivation and the parse tree as a father/sibling table.

Translate it to C. Requirements:

1. C11, standard library only, POSIX allowed for mkdir. It must compile with
   gcc -std=c11 -Wall -Wextra -Wpedantic -Werror without warnings.
2. Keep the design: the regular grammars and the context-free grammar are read from the
   grammar files at runtime (nothing hard-coded from them), FIRST/FOLLOW are computed by
   columns until two consecutive columns are equal, the LL(1) table detects conflicts,
   the parser runs on configurations (alpha, beta, pi) with an explicit stack, and the
   tokens given to the parser are read back from the written PIF.txt (like PIFReader).
3. Command line (this replaces the hard-coded paths of main.py):
       minidsl [program] [--out DIR] [--grammars DIR] [--productions-only]
   - program defaults to inputs/lab2.txt
   - DIR for --out defaults to "output" (create it if missing); PIF.txt and ST.txt go there
     and the printed paths are os.path.join(DIR, "PIF.txt") etc., exactly as given
   - --grammars defaults to "grammars"; it holds grammar.txt and minidsl_grammar.txt
   - --productions-only: after the blank line print only
     "ACCEPTED\n\nProductions: <numbers or ε>" or "REJECTED: <error>"
     (no derivation and no tree). Everything else stays the same.
   - if the program file cannot be read: print "error: cannot read <path>" to stderr, exit 2.
   - otherwise exit 0 (also on lexical errors and REJECTED), like the Python program.
4. The output on stdout and the contents of PIF.txt and ST.txt must be byte-for-byte
   identical to what the Python program prints and writes, including the Romanian
   messages, the UTF-8 "ε" and "=(n)=>", the table formatting of format_grid, and
   Python's repr() quoting in the lexical error messages. The reference driver that defines
   the expected output is tools/oracle.py, included below.
5. No recursion whose depth grows with the input size: programs with millions of
   statements and deeply nested blocks must work. Use dynamic arrays; free all memory
   before exit (it will be checked with valgrind and AddressSanitizer).
6. Write the code into the current directory as a few .c/.h files (for example by
   module: grammar, first_follow, ll1_table, parser, tree, scanner, pif, main) plus a
   Makefile whose default target builds ./minidsl. Do not create other directories.

The Python sources follow.

@include tools/oracle.py
@include ../7/main.py
@include ../7/lexer/scanner.py
@include ../7/lexer/regular_grammar.py
@include ../7/ll1/context_free_grammar.py
@include ../7/ll1/first_follow.py
@include ../7/ll1/ll1_table.py
@include ../7/ll1/ll1_parser.py
@include ../7/ll1/parse_tree.py
@include ../7/ll1/derivation.py
@include ../7/ll1/pifreader.py
@include ../7/ll1/report.py
@include ../7/ll1/text_table.py
@include grammars/grammar.txt
@include grammars/minidsl_grammar.txt
````

## Reply

I've written the C translation into `labs/8/genai`, but **I haven't compiled or run it**. This session had no shell, so gcc, the byte-for-byte comparison against `tools/oracle.py`, valgrind and ASan are all still to do. It also couldn't read `labs/7`, so everything is based on the sources you pasted. Expect a round of compiler fixes before it builds cleanly with `-Werror`.

To check it:
```
make
./minidsl inputs/lab2.txt --out /tmp/c > c.txt;  python3 tools/oracle.py inputs/lab2.txt --out /tmp/py > py.txt
cmp c.txt py.txt && cmp /tmp/c/PIF.txt /tmp/py/PIF.txt && cmp /tmp/c/ST.txt /tmp/py/ST.txt
make asan        # AddressSanitizer + UBSan build
```

**Files** (`Makefile` plus a `.c`/`.h` pair for each module except main):
- **`util`**: dynamic arrays, a string hash map, file reading, strict UTF-8 checking with Python's `UnicodeDecodeError` messages, universal newlines, Python's whitespace/letter/digit tests, `repr()`, `[Errno N] …: 'path'` messages and `os.path.join`.
- **`regular_grammar`**: loads `grammar.txt` at runtime with the same error messages, and builds the automata (NFAs over code points).
- **`scanner`, `pif`**: the scanner, and the PIF and symbol table. They are written to files and then read back like `PIFReader`.
- **`grammar`, `first_follow`, `ll1_table`**: load the context-free grammar, compute FIRST/FOLLOW column by column until two columns are equal, and build the LL(1) table with conflict detection.
- **`parser`, `report`**: the parser uses an explicit work stack. The parse tree is stored in one array, and the derivation and tree are written straight to stdout.
- **`main`**: the command line you specified and the exit codes 0, 1 and 2.

There is no recursion anywhere. Memory is freed on every normal exit path; the exceptions are fatal errors such as out-of-memory or a bad command line, which call `exit()` directly.

**Where the output may still differ from Python:**
- **Non-ASCII characters.** Python's letter and printable tests are approximated using the C.UTF-8 locale plus hand-written tables. Rare characters (for example Roman numeral characters) could produce a different lexical error message. ASCII behaves exactly like Python.
- **Order of LL(1) conflict lines.** Python's order depends on set iteration, which changes with the hash seed, so no fixed order can always match it. The C version uses the order in which grammar symbols first appear.
- **Decode errors in `grammar.txt` files over 8 KiB.** The reported byte position may differ, because Python decodes that file in chunks.
- **Errors on stderr.** Command-line errors and the cases where Python would crash with a traceback (missing grammar section, unwritable output) print a single line instead. The exit codes match, and stdout is identical.

**Two things to know for large inputs:**
- In the default mode, the derivation output grows quadratically with program length, exactly as in Python. It is streamed, but for programs with millions of statements you'll want `--productions-only`. In that mode the parse tree isn't built at all, which saves memory.
- The FIRST/FOLLOW and LL(1) table printing functions (`format_tables`) were not ported, because the driver never prints them.

I haven't committed anything.
