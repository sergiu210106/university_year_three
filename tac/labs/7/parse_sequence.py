import argparse
import sys

from ll1.context_free_grammar import ContextFreeGrammar
from ll1.ll1_parser import LL1Parser, Token
from ll1.report import format_result, format_tables


def to_tokens(sequence: str):
    words = sequence.split()
    symbols = words if len(words) > 1 else list(sequence.strip())
    return [Token(symbol, symbol) for symbol in symbols]


def main() -> None:
    arguments = argparse.ArgumentParser(description="Parse a sequence with the LL(1) parser.")
    arguments.add_argument("grammar", help="grammar file")
    arguments.add_argument("sequence", help="the sequence to parse")
    arguments.add_argument("--tables", action="store_true", help="print FIRST, FOLLOW and the LL(1) table")
    arguments.add_argument("--trace", action="store_true", help="print the configurations")
    options = arguments.parse_args()

    try:
        grammar = ContextFreeGrammar.load(options.grammar)
        parser = LL1Parser(grammar)
    except (OSError, ValueError) as error:
        sys.exit(str(error))

    if options.tables:
        print(format_tables(parser), end="\n\n")
    result = parser.parse(to_tokens(options.sequence), trace=options.trace)
    print(format_result(grammar, result))


if __name__ == "__main__":
    main()