
import re
from typing import List, NamedTuple, Sequence, Tuple

EPSILON = "ε"
END_MARKER = "$"

_RULE_SEPARATOR = re.compile(r"\s(?:->|::=)\s")
_EPSILON_WORDS = {EPSILON, "epsilon"}


class Production(NamedTuple):
    number: int
    left: str
    right: Tuple[str, ...]

    def __str__(self) -> str:
        return f"({self.number}) {self.left} -> {' '.join(self.right) or EPSILON}"


class ContextFreeGrammar:
    def __init__(self, rules: Sequence[Tuple[str, Sequence[str]]]):
        if not rules:
            raise ValueError("the grammar has no productions")

        self.productions: List[Production] = [
            Production(number, left, tuple(right))
            for number, (left, right) in enumerate(rules, 1)
        ]
        self.start: str = self.productions[0].left
        self.nonterminals: List[str] = list(
            dict.fromkeys(p.left for p in self.productions)
        )
        self._nonterminal_set = set(self.nonterminals)
        self.terminals: List[str] = list(
            dict.fromkeys(
                symbol
                for p in self.productions
                for symbol in p.right
                if symbol not in self._nonterminal_set
            )
        )

    def is_nonterminal(self, symbol: str) -> bool:
        return symbol in self._nonterminal_set

    def productions_of(self, nonterminal: str) -> List[Production]:
        return [p for p in self.productions if p.left == nonterminal]

    @classmethod
    def load(cls, path: str) -> "ContextFreeGrammar":
        with open(path, encoding="utf-8") as file:
            text = file.read()
        try:
            return cls.parse(text)
        except ValueError as error:
            raise ValueError(f"{path}: {error}") from None

    @classmethod
    def parse(cls, text: str) -> "ContextFreeGrammar":
        rules = []
        for number, line in enumerate(text.splitlines(), 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue

            parts = _RULE_SEPARATOR.split(f" {line} ", maxsplit=1)
            if len(parts) != 2 or len(parts[0].split()) != 1:
                raise ValueError(f"line {number}: expected 'A -> alternatives'")

            left = parts[0].strip()
            for alternative in parts[1].split("|"):
                rules.append((left, cls._symbols(alternative, number)))
        return cls(rules)

    @staticmethod
    def _symbols(alternative: str, line_number: int) -> Tuple[str, ...]:
        symbols = alternative.split()
        if not symbols:
            raise ValueError(f"line {line_number}: empty alternative (use epsilon)")
        if any(symbol in _EPSILON_WORDS for symbol in symbols):
            if len(symbols) > 1:
                raise ValueError(f"line {line_number}: epsilon cannot be mixed with symbols")
            return ()
        return tuple(symbols)
