"""Append or replace rows of data/extraction.csv from a JSON list on stdin.
Usage: python3 scripts/add_extraction.py < rows.json"""
import csv, json, sys
from pathlib import Path
P = Path(__file__).resolve().parent.parent / "data" / "extraction.csv"
FIELDS = ["sid", "short_name", "title", "authors", "year", "venue", "venue_type", "citations",
          "contribution", "setting", "channel", "attack_technique", "attacker_access",
          "adaptive_attack", "transfer_tested", "defense_name", "defense_stage",
          "defense_vs_adaptive", "defense_effect", "benchmarks_datasets", "target_models",
          "open_weight_models", "closed_models", "metrics", "utility_reported", "statistics",
          "limitations", "open_challenges", "key_results", "key_findings",
          "QA1", "QA2", "QA3", "QA4", "QA5", "QA6", "QA7", "QA_total", "extraction_date", "notes"]
rows = {r["sid"]: r for r in csv.DictReader(P.open())} if P.exists() else {}
for r in json.load(sys.stdin):
    r["QA_total"] = sum(float(r[f"QA{i}"]) for i in range(1, 8))
    r.setdefault("extraction_date", "2026-12-13")
    rows[r["sid"]] = {k: r.get(k, "") for k in FIELDS}
with P.open("w", newline="") as f:
    w = csv.DictWriter(f, fieldnames=FIELDS, lineterminator="\n")
    w.writeheader()
    w.writerows(sorted(rows.values(), key=lambda r: r["sid"]))
print(len(rows), "rows")
