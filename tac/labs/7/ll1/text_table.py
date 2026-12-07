
from typing import Iterable, Sequence


def format_grid(header: Sequence[object], rows: Iterable[Sequence[object]]) -> str:
    table = [[str(cell) for cell in header]]
    table += [[str(cell) for cell in row] for row in rows]
    widths = [max(len(row[i]) for row in table) for i in range(len(header))]

    lines = [
        " | ".join(cell.ljust(width) for cell, width in zip(row, widths)).rstrip()
        for row in table
    ]
    lines.insert(1, "-+-".join("-" * width for width in widths))
    return "\n".join(lines)
