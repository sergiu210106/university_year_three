"""Scanner check over every Unicode code point (U+0080..U+10FFFF, no surrogates).

    python3 tools/unicode_sweep.py genai/minidsl [--env LC_ALL=C]

Writes one code point per line and runs the implementation on that file. The expected
lexical errors are computed here with the same rules as labs/7/lexer/scanner.py, using this
Python's str methods (running the oracle itself would take hours: it counts the line of each
error with source.count, which is quadratic). Prints the number of differing code points,
grouped by Unicode category and by (expected kind -> actual kind).
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile
import unicodedata
from collections import Counter

LAB = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    args = argparse.ArgumentParser()
    args.add_argument("binary")
    args.add_argument("--env", action="append", default=[])
    options = args.parse_args()

    points = [c for c in range(0x80, 0x110000) if not 0xD800 <= c <= 0xDFFF]
    expected = {}
    offset = 0
    for line, c in enumerate(points, 1):
        ch = chr(c)
        if ch.isspace():
            pass
        elif ch.isalpha() or ch.isdigit():      # automaton rejects the first character
            expected[line] = f"Token invalid la pozitia {offset}, linia {line}"
        else:                                   # starts no token
            expected[line] = f"Caracter invalid {ch!r} la linia {line}"
        offset += 2

    env = dict(os.environ)
    for item in options.env:
        key, value = item.split("=", 1)
        env[key] = value

    with tempfile.TemporaryDirectory() as work:
        program = os.path.join(work, "all.txt")
        with open(program, "w", encoding="utf-8") as f:
            f.write("".join(chr(c) + "\n" for c in points))
        result = subprocess.run(
            [os.path.abspath(options.binary), program, "--out", "out",
             "--grammars", os.path.join(LAB, "grammars")],
            cwd=work, env=env, capture_output=True)
    got = {}
    for line in result.stdout.decode("utf-8", "replace").splitlines():
        match = re.search(r"linia (\d+)$", line)
        if match:
            got[int(match.group(1))] = line

    def kind(message):
        return "none" if message is None else "token" if message.startswith("Token") else "char"

    differing = sorted(n for n in expected.keys() | got.keys() if expected.get(n) != got.get(n))
    groups = Counter(f"{unicodedata.category(chr(points[n - 1]))}: "
                     f"{kind(expected.get(n))} -> {kind(got.get(n))}" for n in differing)
    print(f"Python {sys.version.split()[0]}, Unicode {unicodedata.unidata_version}: "
          f"{len(differing)} of {len(points)} code points differ")
    for group, count in groups.most_common():
        print(f"  {count:6}  {group}")
    if differing:
        print("  e.g. " + ", ".join(f"U+{points[n - 1]:04X}" for n in differing[:10]))
    return 1 if differing else 0


if __name__ == "__main__":
    sys.exit(main())
