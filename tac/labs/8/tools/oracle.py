"""Reference implementation for Lab 8: Lab 7's main.py with a command line.

Lab 7 is imported unchanged. Usage (run from labs/8):

    python3 tools/oracle.py [program] [--out DIR] [--grammars DIR] [--productions-only]
"""
import argparse
import os
import sys

LAB7 = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "7")
sys.path.insert(0, os.path.abspath(LAB7))

from lexer.scanner import Scanner                       # noqa: E402
from ll1.context_free_grammar import ContextFreeGrammar  # noqa: E402
from ll1.ll1_parser import LL1Parser                     # noqa: E402
from ll1.pifreader import PIFReader                      # noqa: E402
from ll1.report import format_result                     # noqa: E402
from main import create_pif, write_pif, write_symbol_table  # noqa: E402


def main():
    args = argparse.ArgumentParser()
    args.add_argument("program", nargs="?", default=os.path.join("inputs", "lab2.txt"))
    args.add_argument("--out", default="output")
    args.add_argument("--grammars", default="grammars")
    args.add_argument("--productions-only", action="store_true")
    options = args.parse_args()

    try:
        scanner = Scanner(os.path.join(options.grammars, "grammar.txt"))
    except (OSError, ValueError) as error:
        print(error)
        return 0

    try:
        with open(options.program, encoding="utf-8") as file:
            source = file.read()
    except (OSError, UnicodeDecodeError):
        print(f"error: cannot read {options.program}", file=sys.stderr)
        return 2

    tokens, lexical_errors = scanner.scan(source)
    if lexical_errors:
        print("Lexical analysis failed!")
        for error in lexical_errors:
            print(error)
        return 0

    pif, symbol_table = create_pif(tokens)
    os.makedirs(options.out, exist_ok=True)
    pif_path = os.path.join(options.out, "PIF.txt")
    st_path = os.path.join(options.out, "ST.txt")
    write_pif(pif, pif_path)
    write_symbol_table(symbol_table, st_path)

    print("Lexical analysis successful!")
    print(f"PIF generated: {pif_path}")
    print(f"Symbol Table generated: {st_path}")

    try:
        grammar = ContextFreeGrammar.load(os.path.join(options.grammars, "minidsl_grammar.txt"))
        parser = LL1Parser(grammar)
        tokens = PIFReader(pif_path).tokens()
    except (OSError, ValueError) as error:
        print(error)
        return 0

    result = parser.parse(tokens)
    print()
    if options.productions_only:
        if result.accepted:
            print("ACCEPTED\n\nProductions: " + (" ".join(map(str, result.productions)) or "ε"))
        else:
            print(f"REJECTED: {result.error}")
    else:
        print(format_result(grammar, result))
    return 0


if __name__ == "__main__":
    sys.exit(main())
