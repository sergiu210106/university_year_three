"""Descriptive synthesis (protocol.md §7).

Reads data/merged.csv, data/screening.csv, data/ranking.csv, data/extraction.csv and
data/selection_counts.csv. Writes:
  data/synthesis/*.csv            counts used in the Results section
  ../latex/data/*.dat             the same counts as pgfplots tables for the report figures
and prints a summary.

Usage:  python3 scripts/synthesis.py

Steps that still need the author (IEEE/ACM exports, verification of the subset) appear in the
report as a bold [PENDING: ...] mark until their data files are complete.
"""
import collections
import csv
from pathlib import Path

import verification

ROOT = Path(__file__).resolve().parent.parent
D = ROOT / "data"
OUT = D / "synthesis"
TEX = ROOT.parent / "latex" / "data"

SETTING_LABEL = {
    "agent": "Tool-using agents", "general": "General LLM apps", "domain": "Domain-specific",
    "rag": "RAG", "web": "Web agents", "multimodal": "Multimodal", "plugins-mcp": "MCP / plugins / skills",
    "multi-agent": "Multi-agent", "security-ops": "Security operations", "code": "Coding agents",
    "gui": "GUI / computer-use", "email": "E-mail agents"}


def read(name):
    return list(csv.DictReader((D / name).open()))


def write(name, header, rows):
    OUT.mkdir(parents=True, exist_ok=True)
    TEX.mkdir(parents=True, exist_ok=True)
    with (OUT / f"{name}.csv").open("w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(header)
        w.writerows(rows)
    with (TEX / f"{name}.dat").open("w") as f:  # pgfplots: whitespace-separated, braces for text
        f.write(" ".join(header) + "\n")
        for r in rows:
            f.write(" ".join("{%s}" % c if isinstance(c, str) else str(c) for c in r) + "\n")


def main():
    merged = {r["sid"]: r for r in read("merged.csv")}
    screening = read("screening.csv")
    elig = [dict(merged[s["sid"]], **s) for s in screening if s["decision"] == "I"]
    ranking = {r["sid"]: r for r in read("ranking.csv")}
    ext = read("extraction.csv")

    # selection counts (N1..N5)
    counts = {r["description"]: r["count"] for r in read("selection_counts.csv")}
    excl = collections.Counter(s["criterion"] for s in screening if s["decision"] == "E")
    ft_excl = read("fulltext_exclusions.csv") if (D / "fulltext_exclusions.csv").exists() else []
    n = {"N1": counts["initial search: total (N1)"], "N2": counts["after removing duplicates (N2)"],
         "N3": len(elig), "N4": len(ext) + len(ft_excl), "N5": len(ext)}
    write("selection", ["step", "count"], [[k, int(v)] for k, v in n.items()])
    write("exclusions", ["criterion", "count"], sorted(excl.items()))

    # publications per year x venue type (eligible set)
    by_year = collections.defaultdict(lambda: [0, 0])
    for r in elig:
        peer = r["venue_type"] in ("journal", "conference")
        by_year[int(r["year"])][0 if peer else 1] += 1
    write("years", ["year", "peer", "preprint"],
          [[y, *by_year[y]] for y in sorted(by_year)])

    # contribution type and setting (eligible set)
    contrib = collections.Counter(r["contribution"] for r in elig)
    write("contribution", ["type", "count"], [[k, v] for k, v in contrib.most_common()])
    setting = collections.Counter(r["setting"] for r in elig)
    write("setting", ["setting", "count"],
          [[SETTING_LABEL[k], v] for k, v in sorted(setting.items(), key=lambda x: x[1])])

    # setting x year (eligible), for the trend narrative
    sy = collections.Counter((r["setting"], r["year"]) for r in elig)
    years = sorted({r["year"] for r in elig})
    write("setting_year", ["setting", *[f"y{y}" for y in years]],
          [[SETTING_LABEL[s], *[sy[(s, y)] for y in years]] for s in SETTING_LABEL])

    # security-operations studies (the thesis gap) listed by title
    secops = [[r["sid"], r["year"], r["contribution"], r["title"]] for r in elig
              if r["setting"] == "security-ops"]
    with (OUT / "security_ops.csv").open("w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["sid", "year", "contribution", "title"])
        w.writerows(sorted(secops))

    # full-text set: quality scores
    write("quality", ["study", *[f"QA{i}" for i in range(1, 8)], "total"],
          [[e["short_name"].split(" (")[0], *[float(e[f"QA{i}"]) for i in range(1, 8)],
            float(e["QA_total"])] for e in sorted(ext, key=lambda e: -float(e["QA_total"]))])
    qa_mean = [round(sum(float(e[f"QA{i}"]) for e in ext) / len(ext), 2) for i in range(1, 8)]
    write("quality_mean", ["question", "mean"], [[f"QA{i}", m] for i, m in enumerate(qa_mean, 1)])

    # full-text set: evaluation practice
    def frac(field, val="Y"):
        return sum(1 for e in ext if e[field].strip().upper().startswith(val))
    practice = [["Utility reported", frac("utility_reported")],
                ["Adaptive attack evaluated", frac("adaptive_attack")],
                ["Transfer tested", frac("transfer_tested")],
                ["Open-weight target model", sum(1 for e in ext
                                                 if e["open_weight_models"].lower() not in ("none", ""))],
                ["Uncertainty reported (CI/SD)", sum(1 for e in ext
                                                     if any(k in e["statistics"].lower() for k in
                                                            ("confidence", "standard deviation", "standard error")))],
                ["Code/data released", sum(1 for e in ext if float(e["QA5"]) == 1)]]
    write("practice", ["item", "count"], practice)

    # numbers used in the text, as LaTeX macros (re-run after adding IEEE/ACM results)
    src = {r["description"].split(": ")[1]: r["count"] for r in read("selection_counts.csv")
           if r["description"].startswith("initial search: ") and "total" not in r["description"]}
    pr = sum(1 for r in elig if r["venue_type"] in ("journal", "conference"))
    macros = {"NOne": n["N1"], "NTwo": n["N2"], "NThree": n["N3"], "NFour": n["N4"], "NFive": n["N5"],
              "NExclTA": len(screening) - len(elig), "NDup": int(n["N1"]) - int(n["N2"]),
              "NNotSampled": n["N3"] - n["N4"], "NFtExcl": len(ft_excl), "NPeer": pr, "NPre": len(elig) - pr, "NSecOps": len(secops),
              "QAmean": round(sum(float(e["QA_total"]) for e in ext) / len(ext), 1)}
    for k in ("arxiv", "openalex", "ieee", "acm"):  # IEEE/ACM are exported by hand
        macros[f"NSrc{k.capitalize()}"] = src.get(k, "\\textit{pending}")
    macros.update({f"NCon{k.capitalize()}": v for k, v in contrib.items()})
    macros.update({f"NYear{chr(65 + i)}": sum(by_year[y]) for i, y in enumerate(sorted(by_year))})
    macros.update({f"NSet{k.replace('-', '').capitalize()}": v for k, v in setting.items()})
    # shares and counts quoted in the prose
    def pct(k):
        return round(100 * k / len(elig))
    last, lo = max(by_year), min(int(r["year"]) for r in elig if r["setting"] == "security-ops")
    secpre = sum(1 for r in elig if r["setting"] == "security-ops"
                 and r["venue_type"] not in ("journal", "conference"))
    macros.update({"PctPeer": pct(pr), "PctSecOps": pct(len(secops)), "PctLastYear": pct(sum(by_year[last])),
                   "NSecOpsPre": secpre, "YSecOpsFirst": lo,
                   "NAgentFirst": sy[("agent", "2024")], "NAgentLast": sy[("agent", "2026")]})
    macros.update({f"PctCon{k.capitalize()}": pct(v) for k, v in contrib.items()})
    macros.update({f"PctSet{k.replace('-', '').capitalize()}": pct(v) for k, v in setting.items()})
    macros.update(dict(zip(["NPrUtility", "NPrAdaptive", "NPrTransfer", "NPrOpen", "NPrUncertainty", "NPrCode"],
                           [c for _, c in practice])))
    macros.update({"QAm" + w: f"{m:.2f}" for w, m in
                   zip(["One", "Two", "Three", "Four", "Five", "Six", "Seven"], qa_mean)})

    # search dates per source and the notice shown while a source is missing
    log = {r["source"]: r["timestamp"][:10] for r in read("search_log.csv")}
    for k in ("arxiv", "openalex", "ieee", "acm"):
        macros[f"DSrc{k.capitalize()}"] = log.get(k, "\\textit{pending}")
    missing = [v for k, v in (("ieee", "IEEE Xplore"), ("acm", "ACM Digital Library"))
               if k not in src or k not in log]
    macros["SearchPending"] = ("\\textbf{[PENDING: " + " and ".join(missing) + " not searched yet]}") if missing else ""
    macros.update(verification.macros())
    words = dict(zip("123456", ["One", "Two", "Three", "Four", "Five", "Six"]))
    macros.update({"NEx" + k[:2] + words[k[2]]: v for k, v in sorted(excl.items())})  # no digits in macros
    macros["ExclList"] = ", ".join(f"{k}~{v}" for k, v in sorted(excl.items()))  # Fig. 1
    with (TEX / "numbers.tex").open("w") as f:
        f.write("% generated by slr/scripts/synthesis.py -- do not edit\n")
        for k, v in macros.items():
            f.write("\\newcommand{\\%s}{%s}\n" % (k, v))

    print("Selection:", n)
    print("Exclusions:", dict(excl), "| full-text exclusions:", len(ft_excl))
    print("Years:", dict(sorted(by_year.items())))
    print("Contribution:", dict(contrib))
    print("Setting:", dict(setting.most_common()))
    print("Security-ops studies:", len(secops))
    print("QA mean per question:", qa_mean,
          "| mean total:", round(sum(float(e['QA_total']) for e in ext) / len(ext), 2))
    print("Practice:", practice)
    print(f"Eligible peer-reviewed: {pr}/{len(elig)}")
    print("Median cites/yr eligible:",
          sorted(float(ranking[r['sid']]['cites_per_year']) for r in elig)[len(elig) // 2])


if __name__ == "__main__":
    main()
