"""Generate Mini-DSL programs for testing and benchmarks.

    python3 tools/gen.py --statements N [--seed S] [--max-depth D] > program.txt
    python3 tools/gen.py --deep D > program.txt            # D nested FOR/DEF/IF blocks
    python3 tools/gen.py --mutate FILE [--seed S] > bad.txt  # one token inserted/deleted/swapped

Generated programs are valid for the Lab 7 scanner and grammar: identifiers are lowercase
letters (so never a keyword, cookware or heat level), numbers are 1..99999 (never 0 or with
a leading zero), strings are words of letters and digits separated by single spaces.
"""
import argparse
import random
import re
import string
import sys

COOKWARE = ["PAN", "POT", "OVEN", "TRAY"]
HEAT = ["LOW", "MEDIUM", "HIGH"]
COMPARATORS = ["==", "!=", ">", "<", ">=", "<="]
FIXED = ["INPUT", "OUTPUT", "DEF", "BEGIN", "END", "IF", "THEN", "ELSE", "FOR", "IN", "PUT",
         "ON", "MINUTES", "AND", "OR", "SET", "=", ","] + COOKWARE + HEAT + COMPARATORS


class Generator:
    def __init__(self, rng, max_depth):
        self.rng = rng
        self.max_depth = max_depth
        self.names = ["".join(rng.choice(string.ascii_lowercase) for _ in range(rng.randint(1, 8)))
                      for _ in range(500)]

    def name(self):
        return self.rng.choice(self.names)

    def number(self):
        return str(self.rng.randint(1, 99999))

    def string(self):
        words = ["".join(self.rng.choice(string.ascii_letters + string.digits)
                         for _ in range(self.rng.randint(1, 6)))
                 for _ in range(self.rng.randint(1, 4))]
        return '"' + " ".join(words) + '"'

    def value(self):
        return self.name() if self.rng.random() < 0.5 else self.number()

    def ingredient(self):
        words = " ".join(self.name() for _ in range(self.rng.randint(1, 3)))
        return words + (" " + self.number() if self.rng.random() < 0.7 else "")

    def ingredients(self):
        return " , ".join(self.ingredient() for _ in range(self.rng.randint(1, 6)))

    def conditions(self):
        parts = [f"{self.value()} {self.rng.choice(COMPARATORS)} {self.value()}"]
        for _ in range(self.rng.randint(0, 2)):
            parts += [self.rng.choice(["AND", "OR"]),
                      f"{self.value()} {self.rng.choice(COMPARATORS)} {self.value()}"]
        return " ".join(parts)

    def simple(self):
        kind = self.rng.randrange(5)
        if kind == 0:
            return f"INPUT {self.ingredients()}"
        if kind == 1:
            return f"OUTPUT {self.string() if self.rng.random() < 0.5 else self.value()}"
        if kind == 2:
            value = self.number() if self.rng.random() < 0.3 else self.ingredients()
            return f"SET {self.name()} = {value}"
        if kind == 3:
            return (f"PUT {self.ingredient()} IN {self.rng.choice(COOKWARE)} ON "
                    f"{self.rng.choice(HEAT)} FOR {self.number()} MINUTES")
        return f"OUTPUT {self.name()}"

    def program(self, statements, out):
        """Write `statements` statements; blocks hold some of them (iterative, no recursion)."""
        depth = 0
        closers = []           # for each open block: list of remaining "parts" to emit
        remaining = statements
        while remaining > 0 or closers:
            if closers and (remaining == 0 or self.rng.random() < 0.25):
                kind = closers.pop()
                depth -= 1
                if kind == "IF" and remaining > 0 and self.rng.random() < 0.5:
                    out.write("ELSE\n")
                    closers.append("ELSE")
                    depth += 1
                    continue
                out.write("END\n")
                continue
            remaining -= 1
            if depth < self.max_depth and self.rng.random() < 0.15:
                kind = self.rng.choice(["IF", "DEF", "FOR"])
                if kind == "IF":
                    out.write(f"IF {self.conditions()} THEN\n")
                elif kind == "DEF":
                    out.write(f"DEF {self.name()}\nBEGIN\n")
                else:
                    out.write(f"FOR {self.name()} IN {self.name()}\n")
                closers.append(kind)
                depth += 1
            else:
                out.write(self.simple() + "\n")


def deep(levels, out):
    kinds = ["FOR x IN y", "DEF f\nBEGIN", "IF a > 1 THEN"]
    for i in range(levels):
        out.write(kinds[i % 3] + "\n")
    out.write('OUTPUT "deep"\n')
    out.write("END\n" * levels)


CHARS = ['0', '"', '!', ';', '_', '7', 'a', ' ', '\t', '\r', '\n', '\x0b', '\x1f', '=', '<', ',']


def mutate(text, rng):
    if rng.random() < 0.5:                 # character level: exercises the scanner
        k = rng.randrange(len(text) + 1)
        if rng.random() < 0.7 or not text:
            return text[:k] + rng.choice(CHARS) + text[k:]
        return text[:k] + text[k + 1:]
    tokens = re.findall(r'"[^"\n]*"|\S+', text)
    pool = FIXED + ["x", "42", '"text"']
    op = rng.choice(["delete", "insert", "swap"] if tokens else ["insert"])
    i = rng.randrange(len(tokens)) if tokens else 0
    if op == "delete":
        del tokens[i]
    elif op == "insert":
        tokens.insert(rng.randrange(len(tokens) + 1), rng.choice(pool))
    else:
        tokens[i] = rng.choice(pool)
    return " ".join(tokens) + "\n"


def main():
    args = argparse.ArgumentParser()
    mode = args.add_mutually_exclusive_group(required=True)
    mode.add_argument("--statements", type=int)
    mode.add_argument("--deep", type=int)
    mode.add_argument("--mutate")
    args.add_argument("--seed", type=int, default=0)
    args.add_argument("--max-depth", type=int, default=3)
    options = args.parse_args()

    rng = random.Random(options.seed)
    out = sys.stdout
    if options.statements is not None:
        Generator(rng, options.max_depth).program(options.statements, out)
    elif options.deep is not None:
        deep(options.deep, out)
    else:
        with open(options.mutate) as f:
            out.write(mutate(f.read(), rng))


if __name__ == "__main__":
    main()
