from .regular_grammar import RegularGrammar, FiniteAutomaton


KEYWORDS = {
    "INPUT", "OUTPUT",
    "DEF", "BEGIN", "END",
    "IF", "THEN", "ELSE",
    "FOR", "IN",
    "PUT", "ON", "MINUTES",
    "AND", "OR","SET"
}

COOKWARE = {"PAN", "POT", "OVEN", "TRAY"}
HEAT_LEVELS = {"LOW", "MEDIUM", "HIGH"}


class Scanner:
    def __init__(self, grammar_path):
        grammars = RegularGrammar.load(grammar_path)

        self.automata = {
            name: FiniteAutomaton.from_grammar(grammars[name])
            for name in ("identifier", "number", "string")
        }

    def longest_prefix(self, automaton, source, start):
        states = {automaton.initial}
        last_accept = None

        for i in range(start, len(source)):
            char = source[i]

            states = {
                target
                for state in states
                for target in automaton.delta.get((state, char), ())
            }

            if not states:
                break

            if states & automaton.finals:
                last_accept = i + 1

        return last_accept

    def scan_symbol(self, source, position):
        for length in (2, 1):
            candidate = source[position:position + length]

            if candidate in {"==", "!=", ">=", "<=", ">", "<"}:
                return "COMPARATOR", candidate

            if candidate == "=":
                return "ASSIGN", candidate

        if source[position] == ",":
            return "COMMA", ","

        return None

    def valid_separator(self, source, end):
        return (
            end == len(source)
            or source[end].isspace()
            or source[end] in ",=<>!"
        )

    def scan(self, source):
        tokens = []
        errors = []
        i = 0

        while i < len(source):
            char = source[i]

            if char.isspace():
                i += 1
                continue

            if char == '"':
                token_type = "string"
            elif char.isalpha():
                token_type = "identifier"
            elif char.isdigit():
                token_type = "number"
            else:
                token = self.scan_symbol(source, i)

                if token is None:
                    line = source.count("\n", 0, i) + 1
                    errors.append(
                        f"Caracter invalid {char!r} la linia {line}"
                    )
                    i += 1
                    continue

                tokens.append(token)
                i += len(token[1])
                continue

            end = self.longest_prefix(
                self.automata[token_type], source, i
            )

            if end is None:
                line = source.count("\n", 0, i) + 1
                errors.append(
                    f"Token invalid la pozitia {i}, linia {line}"
                )
                i += 1
                continue

            value = source[i:end]

            if not self.valid_separator(source, end):
                j = end

                while (
                    j < len(source)
                    and not source[j].isspace()
                    and source[j] not in ",=<>!"
                ):
                    j += 1

                line = source.count("\n", 0, i) + 1
                errors.append(
                    f"Token invalid {source[i:j]!r} la linia {line}"
                )
                i = j
                continue

            if token_type == "identifier":
                if value in KEYWORDS:
                    token_type = "KEYWORD"
                elif value in COOKWARE:
                    token_type = "COOKWARE"
                elif value in HEAT_LEVELS:
                    token_type = "HEAT_LEVEL"
                else:
                    token_type = "IDENTIFIER"

            elif token_type == "number":
                token_type = "NUMBER"

            else:
                token_type = "STRING"

            tokens.append((token_type, value))
            i = end

        return tokens, errors
