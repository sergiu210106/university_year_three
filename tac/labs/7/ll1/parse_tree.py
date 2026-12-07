
from typing import List, Optional, Tuple

from .text_table import format_grid


class Node:
    def __init__(self, symbol: str):
        self.symbol = symbol
        self.lexeme: Optional[str] = None
        self.children: List["Node"] = []
        self.index: Optional[int] = None
        self.father: Optional["Node"] = None
        self.sibling: Optional["Node"] = None

    @property
    def info(self) -> str:
        return self.lexeme if self.lexeme is not None else self.symbol


class ParseTree:
    def __init__(self, root: Node):
        self.root = root
        self.nodes: List[Node] = self._number(root)

    @staticmethod
    def _number(root: Node) -> List[Node]:
        nodes: List[Node] = []
        stack = [root]
        while stack:
            node = stack.pop()
            node.index = len(nodes) + 1
            nodes.append(node)
            stack.extend(reversed(node.children))

        for node in nodes:
            for position, child in enumerate(node.children):
                child.father = node
                last = position + 1 == len(node.children)
                child.sibling = None if last else node.children[position + 1]
        return nodes

    def rows(self) -> List[Tuple[int, str, Optional[int], Optional[int]]]:
        return [
            (
                node.index,
                node.info,
                node.father.index if node.father else None,
                node.sibling.index if node.sibling else None,
            )
            for node in self.nodes
        ]

    def format(self) -> str:
        rows = [
            [index, info, "-" if father is None else father,
             "-" if sibling is None else sibling]
            for index, info, father, sibling in self.rows()
        ]
        return format_grid(["index", "info", "father", "sibling"], rows)
