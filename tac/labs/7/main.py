
import os

from lexer.scanner import Scanner
from ll1.context_free_grammar import ContextFreeGrammar
from ll1.ll1_parser import LL1Parser
from ll1.pifreader import PIFReader
from ll1.report import format_result


def create_pif(tokens):
    pif = []
    symbol_table = [[] for _ in range(64)]
    codes = {}

    def hash_function(value):
        return sum(ord(c) for c in value) % 64

    for token_type, value in tokens:
        if token_type in {"IDENTIFIER", "NUMBER", "STRING"}:
            position = hash_function(value)

            if value not in symbol_table[position]:
                symbol_table[position].append(value)
        else:
            position = "-"

        if value not in codes:
            codes[value] = len(codes) + 1

        pif.append((value, position, codes[value]))

    return pif, symbol_table


def write_pif(pif, path):
    with open(path, "w", encoding="utf-8") as file:
        file.write("PIF\n")
        file.write("CUVANT | POZITIE ST | COD\n")

        for value, position, code in pif:
            file.write(f"{value} | {position} | {code}\n")


def write_symbol_table(symbol_table, path):
    with open(path, "w", encoding="utf-8") as file:
        file.write("SYMBOL TABLE\n")
        file.write("HASH | VALORI\n")

        for position, values in enumerate(symbol_table):
            file.write(f"{position} | {', '.join(values)}\n")


def main():
    base_path = os.path.dirname(os.path.abspath(__file__))

    scanner = Scanner(
        os.path.join(base_path, "grammars", "grammar.txt")
    )

    with open(
        os.path.join(base_path, "inputs", "lab2.txt"),
        encoding="utf-8"
    ) as file:
        source = file.read()

    tokens, lexical_errors = scanner.scan(source)

    if lexical_errors:
        print("Lexical analysis failed!")

        for error in lexical_errors:
            print(error)

        return

    pif, symbol_table = create_pif(tokens)

    pif_path = os.path.join(base_path, "output", "PIF.txt")
    st_path = os.path.join(base_path, "output", "ST.txt")

    write_pif(pif, pif_path)
    write_symbol_table(symbol_table, st_path)

    print("Lexical analysis successful!")
    print(f"PIF generated: {pif_path}")
    print(f"Symbol Table generated: {st_path}")

    try:
        grammar = ContextFreeGrammar.load(
            os.path.join(base_path, "grammars", "minidsl_grammar.txt")
        )
        parser = LL1Parser(grammar)
        tokens = PIFReader(pif_path).tokens()
    except (OSError, ValueError) as error:
        print(error)
        return

    print()
    print(format_result(grammar, parser.parse(tokens)))


if __name__ == "__main__":
    main()
