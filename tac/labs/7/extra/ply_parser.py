
import os
import re
import sys
import types
import ply.yacc as yacc


class Production:
    def __init__(self, left, right, display):
        self.left = left
        self.right = right
        self.display = display


class BNFReader:
    LEXICAL_RULES = {
        "digit",
        "digits",
        "non_zero_digit",
        "letter",
        "word",
        "identifier",
        "number",
        "string",
        "spaces"
    }

    LEXICAL_SYMBOLS = {
        "word": "IDENTIFIER",
        "identifier": "IDENTIFIER",
        "number": "NUMBER",
        "string": "STRING"
    }

    def __init__(self, path):
        self.path = path
        self.productions = []
        self.start = None
        self.terminals = {}

    def terminal_name(self, value):
        if value not in self.terminals:
            safe = re.sub(
                r"[^A-Za-z0-9_]",
                lambda match: f"_{ord(match.group()):02X}_",
                value
            )
            self.terminals[value] = "T_" + safe

        return self.terminals[value]

    def parse_alternative(self, alternative):
        symbols = re.findall(
            r'"""|"(?:[^"]*)"|[A-Za-z_][A-Za-z_0-9]*|…',
            alternative
        )

        result = []

        for symbol in symbols:
            if symbol == "epsilon":
                continue

            if symbol.startswith('"'):
                if symbol == '" "':
                    continue

                value = symbol[1:-1]
                result.append(self.terminal_name(value))

            elif symbol in self.LEXICAL_SYMBOLS:
                result.append(self.LEXICAL_SYMBOLS[symbol])

            elif symbol == "spaces":
                continue

            elif symbol == "…":
                continue

            else:
                result.append(symbol)

        return result

    def load(self):
        with open(self.path, "r", encoding="utf-8") as file:
            lines = file.readlines()

        for line_number, line in enumerate(lines, 1):
            line = line.strip()

            if not line:
                continue

            if "::=" not in line:
                raise ValueError(
                    f"BNF error la linia {line_number}: {line}"
                )

            left, right = line.split("::=", 1)

            left = left.strip()
            right = right.strip()

            if not left:
                raise ValueError(
                    f"Neterminal lipsa la linia {line_number}"
                )

            if self.start is None:
                self.start = left

            if left in self.LEXICAL_RULES:
                continue

            alternatives = right.split("|")

            for alternative in alternatives:
                alternative = alternative.strip()

                symbols = self.parse_alternative(alternative)

                display = (
                    f"{left} ::= "
                    + (" ".join(alternative.split())
                       if alternative else "epsilon")
                )

                self.productions.append(
                    Production(left, symbols, display)
                )

        if not self.productions:
            raise ValueError("Gramatica nu contine productii.")

        return self.productions


class PIFReader:
    def __init__(self, path):
        self.path = path

    def read(self):
        entries = []
        header_found = False

        with open(self.path, "r", encoding="utf-8") as file:
            for line_number, line in enumerate(file, 1):
                line = line.strip()

                if not line:
                    continue

                if "CUVANT" in line and "POZITIE ST" in line:
                    header_found = True
                    continue

                if not header_found:
                    continue

                parts = [part.strip() for part in line.split("|")]

                if len(parts) != 3:
                    continue

                value, position, code = parts

                if not value:
                    continue

                entries.append({
                    "value": value,
                    "position": position,
                    "code": code,
                    "line": line_number
                })

        if not header_found:
            raise ValueError("Nu a fost gasit antetul PIF.txt.")

        if not entries:
            raise ValueError("PIF.txt-ul nu contine tokenuri.")

        return entries


class PIFLexer:
    def __init__(self, entries, terminal_map):
        self.entries = entries
        self.terminal_map = terminal_map
        self.position = 0
        self.lineno = 1
        self.lexpos = 0

    def classify(self, entry):
        value = entry["value"]
        st_position = entry["position"]

        if st_position == "-":
            if value in self.terminal_map:
                return self.terminal_map[value]

            raise ValueError(
                f"Terminalul {value!r} nu exista in BNF "
                f"(linia PIF.txt {entry['line']})."
            )

        if value.startswith('"') and value.endswith('"'):
            return "STRING"

        if re.fullmatch(r"[1-9][0-9]*", value):
            return "NUMBER"

        if re.fullmatch(r"[a-zA-Z]+", value):
            return "IDENTIFIER"

        raise ValueError(
            f"Lexem necunoscut {value!r} "
            f"(linia PIF.txt {entry['line']})."
        )

    def token(self):
        if self.position >= len(self.entries):
            return None

        from types import SimpleNamespace

        entry = self.entries[self.position]
        self.position += 1
        self.lineno = entry["line"]
        self.lexpos += 1

        token_type = self.classify(entry)

        return SimpleNamespace(
            type=token_type,
            value=entry["value"],
            lineno=entry["line"],
            lexpos=self.position
        )


class ParserGenerator:
    def __init__(self, grammar_path):
        self.grammar_reader = BNFReader(grammar_path)
        self.productions = self.grammar_reader.load()

        self.applied_productions = []
        self.errors = []

        self.parser = self.build_parser()

    def build_parser(self):
        module = types.ModuleType("dynamic_bnf")
        module.__file__ = os.path.abspath(__file__)
        sys.modules[module.__name__] = module

        module.start = self.grammar_reader.start

        token_names = set(self.grammar_reader.terminals.values())
        token_names.update({"IDENTIFIER", "NUMBER", "STRING"})

        module.tokens = tuple(sorted(token_names))

        for index, production in enumerate(self.productions):
            rhs = " ".join(production.right)

            if rhs:
                rule = f"{production.left} : {rhs}"
            else:
                rule = f"{production.left} :"

            action = self.create_action(
                rule,
                production.display
            )

            action.__name__ = f"p_rule_{index}"
            action.__module__ = module.__name__

            setattr(module, action.__name__, action)

        module.p_error = self.syntax_error

        parser = yacc.yacc(
            module=module,
            start=module.start,
            debug=False,
            write_tables=False,
            errorlog=yacc.NullLogger()
        )

        return parser

    def create_action(self, rule, display):
        def action(p):
            self.applied_productions.append(display)

        action.__doc__ = rule

        return action

    def syntax_error(self, token):
        if token is None:
            self.errors.append(
                "Eroare sintactica: sfarsit neasteptat de input."
            )
        else:
            self.errors.append(
                f"Eroare sintactica la lexemul "
                f"{token.value!r} (tip {token.type})."
            )

    def parse(self, pif_path):
        self.applied_productions = []
        self.errors = []

        entries = PIFReader(pif_path).read()

        lexer = PIFLexer(
            entries,
            self.grammar_reader.terminals
        )

        try:
            self.parser.parse(
                lexer=lexer,
                tracking=True
            )
        except ValueError as error:
            self.errors.append(str(error))

        return len(self.errors) == 0

    def get_productions(self):
        return "\n".join(self.applied_productions)


def main():
    base_path = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

    grammar_path = (
        sys.argv[1]
        if len(sys.argv) > 1
        else os.path.join(base_path, "grammars", "lab1.txt")
    )

    pif_path = (
        sys.argv[2]
        if len(sys.argv) > 2
        else os.path.join(base_path, "output", "PIF.txt")
    )

    try:
        parser = ParserGenerator(grammar_path)

        if parser.parse(pif_path):
            print("Parsing successful!")
        else:
            print("Parsing failed!")

        if parser.errors:
            print("\nERRORS")
            for error in parser.errors:
                print(error)

        print("\nPRODUCTIONS")
        print(parser.get_productions())

    except (OSError, ValueError, Exception) as error:
        print(f"Error: {error}")


if __name__ == "__main__":
    main()
