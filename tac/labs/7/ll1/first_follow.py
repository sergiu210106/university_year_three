from typing import Dict, List, Sequence, Set

from .context_free_grammar import ContextFreeGrammar, EPSILON
from .text_table import format_grid

SymbolSets = Dict[str, Set[str]]


class FirstFollow:
    def __init__(self, grammar: ContextFreeGrammar):
        self.grammar = grammar
        self.first_columns: List[SymbolSets] = self._compute_first()
        self.first: SymbolSets = self.first_columns[-1]
        self.follow_columns: List[SymbolSets] = self._compute_follow()
        self.follow: SymbolSets = self.follow_columns[-1]

    def first_of(self, symbols: Sequence[str]) -> Set[str]:
        return self._concatenate(
            [self._first_of_symbol(symbol, self.first) for symbol in symbols]
        )

    def _first_of_symbol(self, symbol: str, first: SymbolSets) -> Set[str]:
        return first[symbol] if self.grammar.is_nonterminal(symbol) else {symbol}

    @staticmethod
    def _concatenate(sets: Sequence[Set[str]]) -> Set[str]:
        result: Set[str] = set()
        for symbol_set in sets:
            result |= symbol_set - {EPSILON}
            if EPSILON not in symbol_set:
                return result
        result.add(EPSILON)
        return result

    def _compute_first(self) -> List[SymbolSets]:
        grammar = self.grammar

        column: SymbolSets = {a: set() for a in grammar.nonterminals}
        for p in grammar.productions:
            if not p.right:
                column[p.left].add(EPSILON)
            elif not grammar.is_nonterminal(p.right[0]):
                column[p.left].add(p.right[0])
        columns = [column]

        while True:
            previous = columns[-1]
            current = {a: set(s) for a, s in previous.items()}
            for p in grammar.productions:
                sets = [self._first_of_symbol(x, previous) for x in p.right]
                if any(not s for s in sets):
                    continue
                current[p.left] |= self._concatenate(sets)
            columns.append(current)
            if current == previous:
                return columns

    def _compute_follow(self) -> List[SymbolSets]:
        grammar = self.grammar

        column: SymbolSets = {a: set() for a in grammar.nonterminals}
        column[grammar.start].add(EPSILON)
        columns = [column]

        while True:
            previous = columns[-1]
            current = {a: set(s) for a, s in previous.items()}
            for p in grammar.productions:
                for i, symbol in enumerate(p.right):
                    if not grammar.is_nonterminal(symbol):
                        continue
                    for a in self.first_of(p.right[i + 1:]):
                        if a == EPSILON:
                            current[symbol] |= previous[p.left]
                        else:
                            current[symbol].add(a)
            columns.append(current)
            if current == previous:
                return columns

    def format(self) -> str:
        return (
            "FIRST\n" + self._format_columns(self.first_columns, "F")
            + "\n\nFOLLOW\n" + self._format_columns(self.follow_columns, "L")
        )

    def _format_columns(self, columns: List[SymbolSets], prefix: str) -> str:
        header = [""] + [f"{prefix}{i}" for i in range(len(columns))]
        rows = [
            [nonterminal] + [self._format_set(column[nonterminal]) for column in columns]
            for nonterminal in self.grammar.nonterminals
        ]
        return format_grid(header, rows)

    @staticmethod
    def _format_set(symbols: Set[str]) -> str:
        return ", ".join(sorted(symbols)) if symbols else "∅"
