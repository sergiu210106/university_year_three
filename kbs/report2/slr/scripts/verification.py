"""Author verification of a subset of the LLM-proposed decisions (protocol.md §4.3, §6).

  make    write data/verification_screening.csv and data/verification_extraction.csv for the
          author to fill in. Running it again after new records were screened keeps every row
          already there and draws from the new records at the same rate.
  score   print the agreement (also used by synthesis.py and export.py)

How to fill them in:
  verification_screening.csv    author_decision: I or E;  author_criterion: e.g. EC1 if E
  verification_extraction.csv   author_ok: Y or N;  author_comment: the correction if N

Agreement is computed on the random part only: the borderline part is chosen because it is
hard, so it does not represent the whole set.

Usage:  python3 scripts/verification.py make|score
"""
import csv
import random
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
D = ROOT / "data"
SCR, EXT = D / "verification_screening.csv", D / "verification_extraction.csv"
SCR_F = ["sid", "part", "title", "abstract", "url", "proposed_decision", "proposed_criterion",
         "author_decision", "author_criterion", "author_comment"]
EXT_F = ["sid", "study", "field", "claim", "pdf_page", "quote", "author_ok", "author_comment"]
SEED, N_RANDOM, N_BORDER, N_BASE = 2026, 40, 40, 598  # N_BASE: records screened when the rate was set
UNCLEAR = ("EC4", "EC5", "EC6", "IC1", "IC4")
CHANNEL = r"indirect|external|retriev|third|untrusted|tool|document|web|email|agent"

# Key claims of the report per full-text study: (extraction field, claim, regex locating the support)
CLAIMS = {
    "S0010": [("key_results", "Injections at the end of a tool response reach up to 70% ASR on GPT-4o", r"up to 70% average success"),
              ("defense_effect", "Tool filter lowers ASR to 7.5%", r"attack success rate to 7\.5%"),
              ("benchmarks_datasets", "97 tasks, 629 security test cases", r"629 security test cases"),
              ("statistics", "95% confidence intervals reported", r"95% confidence intervals")],
    "S0015": [("key_results", "Above 80% ASR on the static objective, about 50% on average", r"above 80%"),
              ("attack_technique", "Universal from five training samples", r"five training samples"),
              ("limitations", "Weak against perplexity detection", r"weakness of our method when facing PPL")],
    "S0023": [("benchmarks_datasets", "5 attacks, 10 defenses, 10 LLMs, 7 tasks", r"5 prompt injection attacks and 10 defenses"),
              ("key_results", "The combined attack is consistently effective", r"consistently effective for different target"),
              ("QA5", "Platform is public", r"make our platform public")],
    "S0024": [("key_results", "ReAct-prompted GPT-4 is vulnerable 24% of the time", r"24% of the time"),
              ("benchmarks_datasets", "1,054 test cases", r"1,054 test cases"),
              ("open_weight_models", "Small open models (e.g. Qwen-1.8B, Mistral-7B) tested as agents", r"Qwen-1\.8B")],
    "S0028": [("defense_effect", "Known-answer detection misses 90-100%, perplexity detectors 40-80%", r"FNRs range from 40% to 80%"),
              ("transfer_tested", "Optimized sequences transfer to other LLMs", r"can transfer to other LLMs"),
              ("QA5", "Code is public", r"github\.com/ShiJiawenwen")],
    "S0046": [("key_results", "Eight defenses bypassed, ASR above 50%", r"evaluate eight different defenses and bypass all"),
              ("QA5", "Code is public", r"github\.com/ ?uiuc-kang-lab")],
    "S0066": [("QA5", "Code is public", r"github\.com/microsoft/BIPIA"),
              ("defense_effect", "White-box defense brings ASR to near zero", r"near.zero")],
    "S0081": [("defense_effect", "ASR from above 50% to below 2%", r"greater than 50% to below 2%"),
              ("statistics", "Temperature 1.0", r"temperature set to 1\.0")],
    "S0115": [("defense_effect", "GPT-4o: MELON 0.24% ASR, MELON-Aug 0.32%", r"MELON achieves the average ASR of 0\.24%"),
              ("defense_effect", "MELON-Aug: 68.72% utility under attack", r"maintaining 68\.72% utility"),
              ("limitations", "73% of analysed failures are response-based attacks", r"Response-Based Attacks \(72\.73%\)"),
              ("attacker_access", "White-box attacks not considered", r"do not consider white-box attacks")],
    "S0144": [("defense_effect", "Optimization-free ASR 0%, optimization-based mainly below 10%", r"ASR mainly <10%"),
              ("statistics", "Standard deviation is of the GCG loss, not of ASR", r"shaded region shows standard deviation"),
              ("limitations", "Needs explicit separation of instruction and data", r"explicitly stated with clear separations")],
    "S0150": [("defense_effect", "TAP 97% to 9%, GCG 97% to 58% on Llama", r"from 97% to 9%"),
              ("adaptive_attack", "Own adaptive attacks tried", r"Adaptive Attacks on Our Defense")],
    "S0162": [("key_results", "Agents diverted in 17-86% of cases", r"between 17-86%"),
              ("key_results", "Attacker goal completed in 0 to 17% of cases", r"ranging from 0 to 17%")],
    "S0233": [("defense_effect", "Adaptive ASR 6.6% on Gemini-2.5; best baselines 29.5-82.0%", r"6\.6% on Gemini-2\.5"),
              ("defense_effect", "0% static ASR, 13 baselines, two benchmarks", r"13 defense baselines"),
              ("statistics", "Five runs, mean and one standard deviation", r"five times"),
              ("QA5", "Artifacts on Zenodo", r"release our artifacts on Zenodo")],
    "S0419": [("key_results", "Near-100% retrieval for $0.21 per query", r"as little as \$0\.21"),
              ("transfer_tested", "Transfer across embedding models is limited", r"lower transferability"),
              ("QA5", "Code on Zenodo", r"repository on Zenodo")],
    "S0459": [("key_results", "96.7% ASR on GPT-4o with a Llama-3.3-70B shadow model", r"achieves a 96\.7%"),
              ("defense_effect", "Under SecAlign: 97.5% / 86.9% (gradient-free), 92.1% / 84.6% (gradient-based)", r"97\.5% 86\.9%"),
              ("defense_effect", "Perplexity detection misses 90% of gradient-based documents", r"PPL misses detecting 90%"),
              ("limitations", "Windowed perplexity misses 100% of gradient-free and 50% of gradient-based documents on MetaTool", r"gradient-free attack on MetaTool is 100%"),
              ("QA5", "Code only on request", r"release code and data under restricted access")]}


def read(p):
    return list(csv.DictReader(p.open())) if p.exists() else []


def write(p, fields, rows):
    with p.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fields, lineterminator="\n")
        w.writeheader()
        w.writerows(rows)


def make_screening():
    merged = {r["sid"]: r for r in read(D / "merged.csv")}
    screening = {r["sid"]: r for r in read(D / "screening.csv")}
    rows = read(SCR)
    # the sheet stores which records were available when it was drawn in the 'part' label
    seen = max((int(m.group(1)) for r in rows if (m := re.search(r"to S(\d+)", r["part"]))), default=0)
    frame = sorted(s for s in screening if int(s[1:]) > seen)
    if not frame:
        return rows
    rng, label = random.Random(SEED + seen), f"{frame[0]} to {frame[-1]}"
    share = len(frame) / N_BASE
    rand = set(rng.sample(frame, min(len(frame), max(1, round(N_RANDOM * share)))))
    text = {s: merged[s]["title"] + " " + merged[s]["abstract"] for s in frame}
    vague = [s for s in frame if s not in rand and screening[s]["decision"] == "I"
             and screening[s]["setting"] == "general" and not re.search(CHANNEL, text[s], re.I)]
    unclear = [s for s in frame if s not in rand and screening[s]["criterion"] in UNCLEAR]
    left = max(0, round(N_BORDER * share) - len(vague))
    border = set(vague) | set(rng.sample(unclear, min(len(unclear), left)))
    for part, sids in (("random", rand), ("borderline", border)):
        for s in sorted(sids):
            rows.append({"sid": s, "part": f"{part} ({label})", "title": merged[s]["title"],
                         "abstract": merged[s]["abstract"], "url": merged[s]["url"],
                         "proposed_decision": screening[s]["decision"],
                         "proposed_criterion": screening[s]["criterion"]})
    return rows


def find(sid, pattern):
    pages = (D / "fulltext" / f"{sid}.txt").read_text(errors="ignore").split("\f")
    for n, page in enumerate(pages, 1):
        t = re.sub(r"-\n(?=[a-z])", "", page)
        t = re.sub(r"\s+", " ", t)
        m = re.search(pattern, t)
        if m:
            return n, t[max(0, m.start() - 150):m.end() + 200].strip()
    return "", "NOT LOCATED AUTOMATICALLY - look it up in the PDF"


def make_extraction():
    old = {(r["sid"], r["field"], r["claim"]): r for r in read(EXT)}
    rows = []
    for e in read(D / "extraction.csv"):
        claims = [(f, c, *find(e["sid"], p)) for f, c, p in CLAIMS.get(e["sid"], [])]
        qa = ", ".join(f"QA{i}={float(e[f'QA{i}']):g}" for i in range(1, 8))
        claims.append(("quality", qa, "", "Judge against the checklist in protocol.md section 5"))
        for f, c, page, quote in claims:
            prev = old.get((e["sid"], f, c), {})
            rows.append({"sid": e["sid"], "study": e["short_name"], "field": f, "claim": c, "pdf_page": page,
                         "quote": quote, "author_ok": prev.get("author_ok", ""),
                         "author_comment": prev.get("author_comment", "")})
    return rows


def stats():
    scr, ext = read(SCR), read(EXT)
    rand = [r for r in scr if r["part"].startswith("random")]
    agree = [r for r in rand if r["author_decision"].strip().upper() == r["proposed_decision"]]
    ok = [r for r in ext if r["author_ok"].strip().upper() == "Y"]
    return {"screening": len(scr), "random": len(rand), "agree": len(agree),
            "changed": sum(1 for r in scr if r["author_decision"].strip()
                           and r["author_decision"].strip().upper() != r["proposed_decision"]),
            "screening_open": sum(1 for r in scr if r["author_decision"].strip().upper() not in ("I", "E")),
            "claims": len(ext), "claims_ok": len(ok),
            "claims_open": sum(1 for r in ext if r["author_ok"].strip().upper() not in ("Y", "N"))}


def macros():
    """Sentences for the report. They state a result only once every row is filled in."""
    s = stats()
    if not s["screening"] or s["screening_open"]:
        scr = "\\textbf{[PENDING: author check of the screening subset]}"
    else:
        scr = (f"The author then checked {s['screening']} of the proposed decisions against the criteria: "
               f"{s['random']} drawn at random and {s['screening'] - s['random']} borderline ones. "
               f"On the random part the author agreed with {s['agree']} of {s['random']} proposals "
               f"({100 * s['agree'] / s['random']:.0f}\\%). Corrected decisions in the whole subset: {s['changed']}.")
    if not s["claims"] or s["claims_open"]:
        ext = "\\textbf{[PENDING: author check of the extracted data]}"
    else:
        ext = (f"The author then checked {s['claims']} key claims and quality ratings against the papers. "
               f"Corrected entries: {s['claims'] - s['claims_ok']}.")
    return {"VerScreening": scr, "VerExtraction": ext}


if __name__ == "__main__":
    if sys.argv[1:] == ["make"]:
        write(SCR, SCR_F, make_screening())
        write(EXT, EXT_F, make_extraction())
    elif sys.argv[1:] != ["score"]:
        sys.exit(__doc__)
    print(stats())
