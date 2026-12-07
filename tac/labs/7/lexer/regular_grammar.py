import os
import sys
from typing import NamedTuple, Optional


class Production(NamedTuple):
    left: str
    symbol: str
    right: Optional[str]


class RegularGrammar:
    def __init__(self, name):
        self.name = name
        self.start = None
        self.classes = {}
        self.productions = []

    def add_class(self, name, items):
        chars = []
        for item in items:
            if item == "space":
                chars.append(" ")
            elif len(item) == 4 and item[1:3] == "..":
                chars += [chr(c) for c in range(ord(item[0]), ord(item[3]) + 1)]
            elif len(item) == 1:
                chars.append(item)
            else:
                raise ValueError(f"bad class item {item!r}")
        self.classes[name] = chars

    def add_rule(self, left, alternative):
        if not alternative or len(alternative) > 2:
            raise ValueError(f"bad alternative {alternative!r}")
        symbol = alternative[0]
        right = alternative[1] if len(alternative) == 2 else None
        if symbol not in self.classes and len(symbol) != 1:
            raise ValueError(f"unknown symbol {symbol!r}")
        for char in self.classes.get(symbol, [symbol]):
            self.productions.append(Production(left, char, right))

    @classmethod
    def load(cls, path):
        grammars, current = {}, None
        with open(path, encoding="utf-8") as f:
            for number, line in enumerate(f, 1):
                words = line.split()
                if not words:
                    continue
                try:
                    if words[0].startswith("["):
                        current = cls(words[0].strip("[]"))
                        grammars[current.name] = current
                    elif current is None:
                        raise ValueError("line outside a [section]")
                    elif words[0] == "start" and len(words) == 2:
                        current.start = words[1]
                    elif len(words) > 2 and words[1] == "=":
                        current.add_class(words[0], words[2:])
                    elif len(words) > 2 and words[1] == "->":
                        alternative = []
                        for word in words[2:] + ["|"]:
                            if word == "|":
                                current.add_rule(words[0], alternative)
                                alternative = []
                            else:
                                alternative.append(word)
                    else:
                        raise ValueError(f"cannot parse {line.strip()!r}")
                except ValueError as e:
                    raise ValueError(f"{path}:{number}: {e}") from None
        for grammar in grammars.values():
            if grammar.start is None:
                raise ValueError(f"{path}: [{grammar.name}] has no start symbol")
        return grammars


def show(char):
    return "␣" if char == " " else char


def compress(chars):
    runs = []
    for c in sorted(chars):
        if runs and ord(c) == ord(runs[-1][-1]) + 1:
            runs[-1].append(c)
        else:
            runs.append([c])
    parts = []
    for run in runs:
        if len(run) >= 3:
            parts.append(f"{show(run[0])}-{show(run[-1])}")
        else:
            parts += [show(c) for c in run]
    return ", ".join(parts)


class FiniteAutomaton:
    FINAL = "F"

    def __init__(self, initial, finals, delta):
        self.initial = initial
        self.finals = finals
        self.delta = delta
        self.alphabet = {symbol for _, symbol in delta}
        self.states = (
            {state for state, _ in delta}
            | {q for targets in delta.values() for q in targets}
            | {initial}
            | set(finals)
        )

    @classmethod
    def from_grammar(cls, grammar):
        delta = {}
        for p in grammar.productions:
            delta.setdefault((p.left, p.symbol), set()).add(p.right or cls.FINAL)
        return cls(grammar.start, {cls.FINAL}, delta)

    def accepts(self, word):
        states = {self.initial}
        for c in word:
            states = {q for s in states for q in self.delta.get((s, c), ())}
        return bool(states & self.finals)

    def __str__(self):
        groups = {}
        for (state, symbol), targets in self.delta.items():
            groups.setdefault((state, tuple(sorted(targets))), []).append(symbol)
        lines = [
            f"Q  = {{{', '.join(sorted(self.states))}}}",
            f"Σ  = {{{compress(self.alphabet)}}}",
            f"q0 = {self.initial}",
            f"F  = {{{', '.join(sorted(self.finals))}}}",
        ]
        for (state, targets), symbols in sorted(groups.items()):
            lines.append(f"δ({state}, {compress(symbols)}) = {{{', '.join(targets)}}}")
        return "\n".join(lines)


def main():
    default = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "grammars", "grammar.txt")
    path = sys.argv[1] if len(sys.argv) > 1 else default
    tests = {
        "identifier": ["salt", "Flour", "2cups", "a1", ""],
        "number": ["7", "42", "1000", "0", "042", "12a"],
        "string": ['"hello"', '"hello world"', '""', '"hello', '"a1"', '"a  b"'],
    }
    try:
        grammars = RegularGrammar.load(path)
    except (OSError, ValueError) as e:
        sys.exit(str(e))
    automata = {name: FiniteAutomaton.from_grammar(grammars[name]) for name in tests}
    for name, fa in automata.items():
        print(f"[{name}]")
        print(fa)
        print()
    for name, words in tests.items():
        for word in words:
            print(name, repr(word), automata[name].accepts(word))


if __name__ == "__main__":
    main()