from collections import defaultdict
from typing import Dict, List, Optional, Tuple, Union

from .context_free_grammar import ContextFreeGrammar, END_MARKER, EPSILON, Production
from .first_follow import FirstFollow
from .text_table import format_grid

POP = "pop"
ACCEPT = "acc"

Entry = Union[Production, str]
Conflict = Tuple[str, str, List[Entry]]


class LL1Table:
    def __init__(self, grammar: ContextFreeGrammar, first_follow: FirstFollow):
        self.grammar = grammar
        self.columns: List[str] = grammar.terminals + [END_MARKER]
        self.rows: List[str] = grammar.nonterminals + grammar.terminals + [END_MARKER]
        self._cells: Dict[Tuple[str, str], List[Entry]] = defaultdict(list)
        self._fill(first_follow)

    def _fill(self, first_follow: FirstFollow) -> None:
        for p in self.grammar.productions:
            first = first_follow.first_of(p.right)
            for a in first - {EPSILON}:
                self._add(p.left, a, p)
            if EPSILON in first:
                for b in first_follow.follow[p.left]:
                    self._add(p.left, END_MARKER if b == EPSILON else b, p)

        for terminal in self.grammar.terminals:
            self._add(terminal, terminal, POP)
        self._add(END_MARKER, END_MARKER, ACCEPT)

    def _add(self, row: str, column: str, entry: Entry) -> None:
        cell = self._cells[(row, column)]
        if entry not in cell:
            cell.append(entry)

    def get(self, row: str, column: str) -> Optional[Entry]:
        cell = self._cells.get((row, column))
        return cell[0] if cell else None

    @property
    def conflicts(self) -> List[Conflict]:
        return [
            (row, column, entries)
            for (row, column), entries in self._cells.items()
            if len(entries) > 1
        ]

    def is_ll1(self) -> bool:
        return not self.conflicts

    def format(self) -> str:
        header = [""] + self.columns
        rows = [
            [row] + [self._format_cell(self._cells.get((row, column), []))
                     for column in self.columns]
            for row in self.rows
        ]
        return format_grid(header, rows)

    @staticmethod
    def _format_cell(entries: List[Entry]) -> str:
        return " / ".join(
            f"{' '.join(e.right) or EPSILON}, {e.number}"
            if isinstance(e, Production) else e
            for e in entries
        )
