
import os

from lexer.scanner import Scanner


class LexicalAnalyzer:
    def __init__(self, scanner):
        self.scanner = scanner
        self.st = [[] for _ in range(64)]
        self.pif = []

    def hash_function(self, value):
        return sum(ord(c) for c in value) % 64

    def create_st(self, tokens):
        self.st = [[] for _ in range(64)]

        for token_type, value in tokens:
            if token_type in {"IDENTIFIER", "NUMBER", "STRING"}:
                position = self.hash_function(value)

                if value not in self.st[position]:
                    self.st[position].append(value)

        return self.st

    def search_st(self, value):
        position = self.hash_function(value)

        if value in self.st[position]:
            return position

        return None

    def create_pif(self, tokens):
        self.pif = []
        codes = {}

        for token_type, value in tokens:
            if value not in codes:
                codes[value] = len(codes) + 1

            if token_type in {"IDENTIFIER", "NUMBER", "STRING"}:
                position = self.search_st(value)
            else:
                position = "-"

            self.pif.append((value, position, codes[value]))

        return self.pif

    def analyze(self, source):
        tokens, errors = self.scanner.scan(source)

        self.create_st(tokens)
        self.create_pif(tokens)

        return tokens, errors

    def write_results(self, errors, tokens):
        with open(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "output", "documentatie.txt"), "w", encoding="utf-8") as file:
            file.write("ERRORS\n")
            for error in errors:
                file.write(error + "\n")

            file.write("\nTOKENS\n")
            for token in tokens:
                file.write(f"{token}\n")

            file.write("\nSYMBOL TABLE\n")
            file.write("HASH | VALORI\n")

            for position, values in enumerate(self.st):
                file.write(f"{position} | {', '.join(values)}\n")

            file.write("\nPIF.txt\n")
            file.write("CUVANT | POZITIE ST | COD\n")

            for value, position, token_type in self.pif:
                file.write(f"{value} | {position} | {token_type}\n")


if __name__ == "__main__":
    base_path = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

    scanner = Scanner(os.path.join(base_path, "grammars", "grammar.txt"))
    analyzer = LexicalAnalyzer(scanner)

    with open(
        os.path.join(base_path, "inputs", "lab2.txt"),
        "r",
        encoding="utf-8"
    ) as file:
        source = file.read()

    tokens, errors = analyzer.analyze(source)

    analyzer.write_results(errors, tokens)
