
from typing import List

from .context_free_grammar import ContextFreeGrammar, EPSILON
from .derivation import Derivation
from .ll1_parser import Configuration, LL1Parser, ParseResult


def format_tables(parser: LL1Parser) -> str:
    return parser.first_follow.format() + "\n\nLL(1) TABLE\n" + parser.table.format()


def format_trace(trace: List[Configuration]) -> str:
    lines = []
    for step in trace:
        configuration = f"({step.alpha}, {step.beta}, {step.output})"
        lines.append(configuration if step.move == "start" else f"⊢ {step.move:<4} {configuration}")
    return "\n".join(lines)


def format_result(grammar: ContextFreeGrammar, result: ParseResult) -> str:
    sections = []
    if result.trace:
        sections.append(format_trace(result.trace))

    if not result.accepted:
        sections.append(f"REJECTED: {result.error}")
        return "\n\n".join(sections)

    sections.append("ACCEPTED")
    sections.append("Productions: " + (" ".join(map(str, result.productions)) or EPSILON))
    sections.append("Derivation: " + Derivation(grammar).build(result.productions))
    sections.append("Parse tree:\n" + result.tree.format())
    return "\n\n".join(sections)
