# Lab 7: LL(1) parser for the Mini-DSL (presentation notes)

## 1. What the task asks and what we deliver

The full statement is in `task.md`. It's a team assignment for 2 students: implement parsing for the mini DSL with **LL(1)** (we chose LL(1), not LR(0)).

| Task item | Where it is done | Command |
|---|---|---|
| **Req 1**: seminar grammar + sequence → string of productions | `parse_sequence.py` | `python3 parse_sequence.py grammars/seminar_grammar.txt "a * ( a + a )"` |
| **Req 2**: miniDSL grammar + PIF → parse tree | `main.py` | `python3 main.py` |
| 2.a productions string (max 8.5) | `ll1/ll1_parser.py` (the output `π`) | printed as `Productions:` |
| 2.b derivations string (max 9) | `ll1/derivation.py` | printed as `Derivation:` |
| 2.c father/sibling table (max 10) | `ll1/parse_tree.py` | printed as `Parse tree:` |
| Deliverable: doc | `docs/documentation.txt` | |
| Deliverable: source code | `main.py`, `parse_sequence.py`, `lexer/`, `ll1/` | |
| Tests | `tests/test_ll1.py` (15 tests) | `python3 -m unittest` |

**All three output forms (2.a, 2.b, 2.c) are implemented, so we are going for the maximum grade, 10.**

## 2. Demo script (what to run in front of the teacher)

Run everything from this folder (`tac/labs/7`).

```bash
# Requirement 1: tables, step-by-step configurations, then the results
python3 parse_sequence.py grammars/seminar_grammar.txt "a * ( a + a )" --tables --trace

# Requirement 1: a sequence that is not in the language (error detection)
python3 parse_sequence.py grammars/seminar_grammar.txt "a + * a"
#   -> REJECTED: syntax error at token 3: '*'

# Requirement 2: scanner -> PIF.txt + ST.txt -> LL(1) parse of the PIF
python3 main.py

# Tests
python3 -m unittest
```

Flags for `parse_sequence.py`:
- `--tables` prints the FIRST columns (F0, F1, …), the FOLLOW columns (L0, L1, …) and the LL(1) table.
- `--trace` prints every configuration `(α, β, π)` with the move that was made (`push` / `pop` / `acc`).

The sequence can be written with spaces (`"a * ( a + a )"`) or without them (`"a*(a+a)"`). Without spaces, every character is one terminal.

## 3. The big picture

```
 inputs/lab2.txt ──► lexer/scanner.py ──► output/PIF.txt + output/ST.txt        (lexical analysis, old labs)
                     (finite automata                │
                      built from grammars/grammar.txt)│
                                                     ▼
 grammars/minidsl_grammar.txt ──► ContextFreeGrammar ──► FirstFollow ──► LL1Table ──► LL1Parser
                                                                                       │
                                     ll1/pifreader.py turns the PIF into tokens ──────►│
                                                                                       ▼
                                             productions string (2.a) ──► Derivation (2.b)
                                             parse tree ──► father/sibling table (2.c)
```

The parser does not depend on any one grammar: it reads the grammar from a text file. The **same code** handles Requirement 1 (seminar grammar) and Requirement 2 (DSL grammar).

## 4. File roadmap

Suggested reading order, marked ①–⑧. Read these and you understand the whole lab.

### Root
| File | What it is |
|---|---|
| `task.md` | The assignment statement. |
| `information.md` | This file. |
| `README.md` | A short "how to run" note. |
| `main.py` ⑧ | **Requirement 2.** Scans `inputs/lab2.txt`, builds the PIF and the Symbol Table (`create_pif`, a hash table of 64 buckets with hash = sum of ASCII codes mod 64), writes them to `output/`, then parses the PIF with the DSL grammar and prints 2.a, 2.b and 2.c. |
| `parse_sequence.py` ⑦ | **Requirement 1.** A command-line tool that takes a grammar file and a sequence. `to_tokens()` splits the sequence by spaces, or into single characters if it has no spaces. |

### `ll1/`: the parser (the core of this lab)
| File | What it is |
|---|---|
| `context_free_grammar.py` ① | `Production(number, left, right)` and `ContextFreeGrammar`. Reads lines like `A -> x y \| epsilon` (also accepts `::=`) and numbers the productions 1, 2, 3… in file order. The first left-hand side is the start symbol. Nonterminals are the symbols on the left of a rule; terminals are everything else. ε is stored as an empty right-hand side. |
| `first_follow.py` ② | `FirstFollow`: computes FIRST and FOLLOW **column by column (F0, F1, … / L0, L1, …) exactly as in the seminar**, stopping when two consecutive columns are equal. `first_of(α)` computes FIRST of a sequence (concatenation of length 1). |
| `ll1_table.py` ③ | `LL1Table`: the table M(row, column). Rows are nonterminals + terminals + `$`; columns are terminals + `$`. Cells hold a production, `pop` or `acc`. It keeps a list per cell, so conflicts are detected (`is_ll1()`, `conflicts`). |
| `parse_tree.py` ④ | `Node` (symbol, lexeme, children, father, sibling) and `ParseTree`, which numbers the nodes depth-first (preorder) and builds the **father / right-sibling** table (2.c). |
| `ll1_parser.py` ⑤ | `LL1Parser`: builds FIRST/FOLLOW and the table, raises `NotLL1Error` if there are conflicts, then runs the configurations `(α, β, π)`. While it runs it also builds the tree (each `push` attaches children to the node on top of the stack). Also defines `Token(symbol, lexeme)` and `ParseResult`. |
| `derivation.py` ⑥ | `Derivation.build()` replays the productions string on the **leftmost nonterminal**, which gives the leftmost derivation (2.b). |
| `pifreader.py` | Reads `PIF.txt` and turns each line into a `Token`. A line with ST position `-` is a fixed word (keyword, operator, separator), and its terminal is the word itself. Otherwise the word goes in the Symbol Table: it becomes `STRING` if it starts with `"`, `NUMBER` if it is all digits, and `IDENTIFIER` otherwise. |
| `report.py` | Formats the output: `format_tables`, `format_trace`, `format_result` (ACCEPTED/REJECTED + 2.a + 2.b + 2.c). |
| `text_table.py` | `format_grid()`: a small helper that prints aligned text tables. |

### `lexer/`: the scanner from the previous labs (produces the PIF)
| File | What it is |
|---|---|
| `regular_grammar.py` | Reads the regular grammars in `grammars/grammar.txt` and converts them into finite automata (`RegularGrammar`, `FiniteAutomaton`). Run it directly to see the automata: `python3 lexer/regular_grammar.py`. |
| `scanner.py` | `Scanner`: uses the automata for identifier / number / string with longest-prefix matching, plus fixed sets of keywords, cookware, heat levels, comparators, `=` and `,`. Returns the tokens and the lexical errors. |

### `grammars/`
| File | What it is |
|---|---|
| `seminar_grammar.txt` | The Seminar 8 grammar (`S -> B A`, `A -> + B A \| ε`, …). Input for Requirement 1. |
| `minidsl_grammar.txt` | **The DSL grammar in LL(1) form.** Input for Requirement 2. There are 54 productions. |
| `lab1.txt` | The original BNF of the DSL from Lab 1. It is **not** LL(1); see section 6. |
| `grammar.txt` | The regular grammars for identifier / number / string, used by the scanner. |

### `inputs/`
| File | What it is |
|---|---|
| `lab2.txt` | The program that `main.py` parses (a marmalade recipe). It is **accepted**. |
| `ex1` | An older sample (curry). It is **rejected**: the `INPUT` line ends with a trailing `,` and the assignment has no `SET`. This is a good demo of a syntax error. |
| `lab1_samples.txt` | The Lab 1 examples plus the description of the DSL. It is not a pure program: the comment lines are rejected by the scanner. |

### `output/`: generated files
| File | What it is |
|---|---|
| `PIF.txt`, `ST.txt` | Written by `main.py` from `inputs/lab2.txt`. Columns: `CUVANT \| POZITIE ST \| COD`. |
| `documentatie.txt` | Written by `extra/Tema5.py` (Lab 5). The current copy is out of date: it comes from an older "Jam" input. |
| `old/ST` | An older symbol table from earlier runs. It isn't used by anything. |

### `docs/`
| File | What it is |
|---|---|
| `documentation.txt` | **The documentation deliverable**: a description of every class and method. |

### `tests/`
| File | What it is |
|---|---|
| `test_ll1.py` | 15 tests. **Seminar grammar:** FIRST, FOLLOW, table cells, the productions strings for `a+a`, `a*a+a` and `a*(a+a)`, error sequences, the derivation, the tree table, and the trace length. **Conflicts:** a non-factorized grammar and a left-recursive grammar are both reported as not LL(1). **DSL:** 9 valid and 8 invalid programs, plus the generated `PIF.txt`. |

### `extra/`: not part of the Lab 7 solution
| File | What it is |
|---|---|
| `Tema5.py` | The Lab 5 lexical analyzer. It writes `output/documentatie.txt` (`python3 -m extra.Tema5`). |
| `ply_parser.py` | An alternative parser built with the **PLY** library (yacc, LALR). It reads `lab1.txt` and the PIF. It needs `pip install ply`. **Don't present it as our implementation**: the task wants the algorithm implemented by hand, which `ll1/` does. |

## 5. The algorithms (what you must be able to explain)

### FIRST (`first_follow.py::_compute_first`)
- **F0:** for each production `A -> a…` that starts with a terminal, add `a` to F0(A). For `A -> ε`, add ε.
- **F(i+1):** for each production `A -> X1 X2 … Xn`, if every Xk already has a non-empty set in column i, add `F(X1) ⊕ F(X2) ⊕ … ⊕ F(Xn)` (concatenation of length 1). Terminals have FIRST = {itself}.
- Stop when column i+1 equals column i.
- **Concatenation of length 1 (`_concatenate`):** take FIRST(X1) without ε. If ε ∈ FIRST(X1), also add FIRST(X2), and so on. ε is in the result only if **every** Xk can produce ε.

### FOLLOW (`_compute_follow`)
- **L0:** FOLLOW(S) = {ε}. As in the seminar, **ε in FOLLOW means "end of input" (`$`)**.
- **L(i+1):** for each production `A -> α B β` with B a nonterminal, add FIRST(β) without ε to FOLLOW(B). If ε ∈ FIRST(β) (β is empty or can vanish), also add FOLLOW(A) from column i.
- Stop when two columns are equal.

### The LL(1) table (`ll1_table.py::_fill`)
For each production `p: A -> α`:
1. For each `a ∈ FIRST(α) \ {ε}`: M(A, a) = (α, p).
2. If ε ∈ FIRST(α): for each `b ∈ FOLLOW(A)`: M(A, b) = (α, p), with ε in FOLLOW written as the `$` column.

Then:
- M(a, a) = `pop` for every terminal a.
- M($, $) = `acc`.
- Every other cell is an error.

**The grammar is LL(1) if and only if no cell holds two different entries.** Otherwise `NotLL1Error` lists the conflicting cells.

### Parsing (`ll1_parser.py::parse`)
A configuration is `(α, β, π)`:
- α is the input stack: the remaining tokens followed by `$`.
- β is the working stack: it starts as `S $`, top on the left.
- π is the output: the numbers of the productions used so far.

At each step, look at M(head of β, head of α):
- **push**: the cell holds production `p: A -> γ`. Replace A with γ on β and append p to π. In the tree, the node A gets children γ, or a single ε leaf.
- **pop**: the cell is `pop` (the same terminal is on top of both stacks). Remove it from both. The tree leaf gets the actual lexeme (e.g. `ORANGE` instead of `IDENTIFIER`).
- **acc**: both stacks are `$`. The sequence is accepted, and π is the productions string.
- **empty cell**: syntax error. It is reported with the position of the token, or "the sequence ended unexpectedly".

In the code, the working stack is a Python list with the top at the **end** (`working[-1]`). It is printed reversed so it reads like the seminar notation.

### The three output forms
- **2.a, productions string:** π itself, e.g. `1 4 8 6 2 4 8 6 3` for `a+a`.
- **2.b, derivations string:** start from S and apply each production in π to the leftmost nonterminal, printed as `S =(1)=> B A =(4)=> D C A …`. LL(1) always produces a **leftmost** derivation, so replaying π this way gives exactly the input back.
- **2.c, father/sibling table:** number the nodes in preorder (root = 1, then depth-first, left to right). For each node:
  - `info` is the symbol, or the lexeme for leaves.
  - `father` is the index of its parent.
  - `sibling` is the index of its **right** sibling.
  - `-` means none.

## 6. Why `minidsl_grammar.txt` differs from `lab1.txt`

`lab1.txt` is not LL(1), so the grammar was rewritten into an equivalent LL(1) form. These are the changes to defend:

1. **Lexical rules are removed.** `digit`, `letter`, `word`, `number`, `string` and `spaces` are now handled by the scanner. The grammar only sees the token classes `IDENTIFIER`, `NUMBER` and `STRING`, which come from the PIF.
2. **Left factorization (common prefixes create FIRST/FIRST conflicts):**
   - `ingredient ::= words number | words` became `ingredient -> words amount`, `amount -> NUMBER | ε`.
   - `ingredients ::= ingredient "," ingredients | ingredient` became `ingredient ingredients_rest`.
   - `conditions ::= condition logical conditions | condition` became `condition conditions_rest`.
   - `output_st ::= "OUTPUT" value | "OUTPUT" string` became `OUTPUT output_value`.
   - `words` became `IDENTIFIER words_rest`.
3. **`put_value ::= ingredient | identifier` became `put_value -> ingredient`.** An identifier is already an ingredient (a single word with no amount), so the two alternatives conflict and make the grammar ambiguous.
4. **Assignments now start with `SET`.** Without it, a statement could start with `IDENTIFIER`. After an ingredient list such as `INPUT SALT …`, the parser could then not decide whether the next `IDENTIFIER` continues the ingredient name (`words_rest`) or starts a new assignment statement. That is a FIRST/FOLLOW conflict. The keyword removes it.

The test `ConflictTest` shows that the unfactored and left-recursive versions are detected as not LL(1).

## 7. Worked example (seminar grammar, sequence `a+a`)

The grammar, with production numbers:

```
1: S -> B A     2: A -> + B A    3: A -> ε     4: B -> D C
5: C -> * D C   6: C -> ε        7: D -> ( S ) 8: D -> a
```

FIRST and FOLLOW (final columns):

| | FIRST | FOLLOW |
|---|---|---|
| S | ( a | ) ε |
| A | + ε | ) ε |
| B | ( a | + ) ε |
| C | * ε | + ) ε |
| D | ( a | * + ) ε |

The parse:

```
(a + a $, S $, ε)
⊢ push (a + a $, B A $, 1)
⊢ push (a + a $, D C A $, 1 4)
⊢ push (a + a $, a C A $, 1 4 8)
⊢ pop  (+ a $, C A $, 1 4 8)
⊢ push (+ a $, A $, 1 4 8 6)          C -> ε because + ∈ FOLLOW(C)
⊢ push (+ a $, + B A $, 1 4 8 6 2)
…
⊢ acc  ($, $, 1 4 8 6 2 4 8 6 3)
```

The results:
- **Productions:** `1 4 8 6 2 4 8 6 3`
- **Derivation:** `S ⇒ B A ⇒ D C A ⇒ a C A ⇒ a A ⇒ a + B A ⇒ a + D C A ⇒ a + a C A ⇒ a + a A ⇒ a + a`
- **Tree:** 15 nodes. Row 2 is `B | father 1 | sibling 7`, because the A that is S's second child is node 7.

## 8. Questions you might get

- **Why LL(1) and not LR(0)?** LL(1) is top-down, and its table comes straight from FIRST and FOLLOW. It also produces a leftmost derivation, so 2.b is a direct replay of π. The cost is that the grammar must be factorized and must not be left-recursive. LR(0) would accept left recursion, but its conflicts with ε-productions are worse.
- **What makes a grammar not LL(1)?** A cell with two entries. That happens with a common prefix (FIRST/FIRST conflict), with left recursion, or when an ε-production has FIRST/FOLLOW overlap.
- **What happens on an error?** The parser stops at the first empty cell and reports the token and its position. It does not attempt error recovery.
- **Why does ε appear in FOLLOW?** It is the seminar's notation for the end of input. In the table it becomes the `$` column.
- **How is the tree built?** During the parse, not afterwards. Every `push` attaches the right-hand side as children of the node being expanded, and every `pop` writes the real lexeme into the leaf. When the parse ends, the tree is numbered in preorder.
- **How does the parser know `ORANGE` is an `IDENTIFIER`?** From the PIF. `ORANGE` has an ST position, so it is not a fixed word, and it is not a number or a string, so it becomes `IDENTIFIER`. Keywords have position `-` and are their own terminal (`INPUT`, `SET`, …).
- **Would it work with another grammar?** Yes. Any grammar file in `A -> … | …` format works with `parse_sequence.py`. If the grammar isn't LL(1), it prints the conflicting cells.
- **How do you know it's correct?** The tests check FIRST, FOLLOW, the table and the productions strings against the values from the seminar, and they check the DSL with valid and invalid programs.
