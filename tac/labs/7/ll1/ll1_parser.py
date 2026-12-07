from dataclasses import dataclass, field
from typing import Iterable, List, NamedTuple, Optional

from .context_free_grammar import ContextFreeGrammar, END_MARKER, EPSILON, Production
from .first_follow import FirstFollow
from .ll1_table import ACCEPT, LL1Table, POP
from .parse_tree import Node, ParseTree


class Token(NamedTuple):
    symbol: str
    lexeme: str


class Configuration(NamedTuple):
    move: str
    alpha: str
    beta: str
    output: str


@dataclass
class ParseResult:
    accepted: bool
    productions: List[int]
    tree: Optional[ParseTree] = None
    error: Optional[str] = None
    trace: List[Configuration] = field(default_factory=list)


class NotLL1Error(ValueError):
    def __init__(self, table: LL1Table):
        lines = [
            f"M({row}, {column}) = " + " / ".join(str(e) for e in entries)
            for row, column, entries in table.conflicts
        ]
        super().__init__("the grammar is not LL(1), conflicts:\n" + "\n".join(lines))


class LL1Parser:
    def __init__(self, grammar: ContextFreeGrammar):
        self.grammar = grammar
        self.first_follow = FirstFollow(grammar)
        self.table = LL1Table(grammar, self.first_follow)
        if not self.table.is_ll1():
            raise NotLL1Error(self.table)

    def parse(self, tokens: Iterable[Token], trace: bool = False) -> ParseResult:
        tokens = list(tokens) + [Token(END_MARKER, END_MARKER)]
        root = Node(self.grammar.start)
        working = [Node(END_MARKER), root]   # head at the end of the list
        output: List[int] = []
        steps: List[Configuration] = []
        position = 0

        def record(move: str) -> None:
            if trace:
                steps.append(Configuration(
                    move,
                    " ".join(t.symbol for t in tokens[position:]),
                    " ".join(n.symbol for n in reversed(working)),
                    " ".join(map(str, output)) or EPSILON,
                ))

        record("start")
        while True:
            head, current = working[-1], tokens[position]
            entry = self.table.get(head.symbol, current.symbol)

            if entry is None:
                return ParseResult(False, output, None, self._error(position, current), steps)

            if entry == ACCEPT:
                record(ACCEPT)
                return ParseResult(True, output, ParseTree(root), None, steps)

            working.pop()
            if entry == POP:
                head.lexeme = current.lexeme
                position += 1
                record(POP)
            else:
                self._push(head, entry, working)
                output.append(entry.number)
                record("push")

    @staticmethod
    def _push(head: Node, production: Production, working: List[Node]) -> None:
        if production.right:
            head.children = [Node(symbol) for symbol in production.right]
            working.extend(reversed(head.children))
        else:
            head.children = [Node(EPSILON)]

    @staticmethod
    def _error(position: int, token: Token) -> str:
        if token.symbol == END_MARKER:
            return "syntax error: the sequence ended unexpectedly"
        return f"syntax error at token {position + 1}: {token.lexeme!r}"
