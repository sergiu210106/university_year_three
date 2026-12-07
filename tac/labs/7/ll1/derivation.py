
from typing import Sequence

from .context_free_grammar import ContextFreeGrammar, EPSILON


class Derivation:
    def __init__(self, grammar: ContextFreeGrammar):
        self.grammar = grammar

    def build(self, productions: Sequence[int]) -> str:
        form = [self.grammar.start]
        parts = [self.grammar.start]
        cursor = 0

        for number in productions:
            production = self.grammar.productions[number - 1]
            while not self.grammar.is_nonterminal(form[cursor]):
                cursor += 1
            form[cursor:cursor + 1] = production.right
            parts.append(f"=({number})=> {' '.join(form) or EPSILON}")
        return " ".join(parts)
