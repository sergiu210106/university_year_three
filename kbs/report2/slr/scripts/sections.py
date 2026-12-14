"""Print the parts of a full-text .txt that the extraction form needs:
the opening (abstract + intro) and any section whose heading matches a keyword.
Usage: python3 scripts/sections.py data/fulltext/S0081.txt [opening_words] [section_words]"""
import re, sys
text = open(sys.argv[1], encoding="utf-8", errors="ignore").read()
ow = int(sys.argv[2]) if len(sys.argv) > 2 else 900
sw = int(sys.argv[3]) if len(sys.argv) > 3 else 450
words = text.split()
print("=== OPENING ===\n" + " ".join(words[:ow]))
keys = r"(threat model|experimental setup|experiment setup|evaluation setup|setup|limitation|discussion|conclusion|results)"
lines = text.splitlines()
seen = 0
for i, l in enumerate(lines):
    s = l.strip()
    if 2 < len(s) < 60 and re.match(r"^(\d+(\.\d+)*\.?\s+|[A-Z]\.?\s+)?" + keys, s, re.I) and i > 40:
        chunk = " ".join(" ".join(lines[i:i + 120]).split()[:sw])
        print(f"\n=== {s} ===\n{chunk}")
        seen += 1
        if seen >= 7:
            break
