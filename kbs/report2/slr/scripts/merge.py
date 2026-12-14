"""Steps 1–2 of the selection procedure (protocol.md §4.3): merge all sources and
remove duplicates.

Inputs  (data/raw/):  arxiv.csv, openalex.csv  (from search.py)
                      ieee.csv   (IEEE Xplore "Export > CSV", optional)
                      acm.bib    (ACM DL "Export Citations > BibTeX", optional)
Outputs (data/):      merged.csv      one row per unique study, with every source it came from
                      selection_counts.csv  N1 per source, N2 after deduplication

Duplicates are matched on DOI, arXiv ID or normalized title. When a preprint and a
published version are merged, the published metadata (venue, DOI) is kept and the
arXiv ID is retained.

Usage:  python3 scripts/merge.py
"""
import csv
import re
import unicodedata
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RAW = ROOT / "data" / "raw"
OUT = ROOT / "data" / "merged.csv"
COUNTS = ROOT / "data" / "selection_counts.csv"
FIELDS = ["sid", "title", "authors", "year", "venue", "venue_type", "doi", "arxiv_id",
          "abstract", "cited_by_count", "url", "sources"]


def norm_title(t):
    t = unicodedata.normalize("NFKD", t or "").encode("ascii", "ignore").decode().lower()
    return re.sub(r"[^a-z0-9]+", "", t)


def study_keys(r):
    return [k for k in (
        "doi:" + r["doi"] if r.get("doi") and "arxiv" not in r["doi"] else "",
        "arxiv:" + r["arxiv_id"] if r.get("arxiv_id") else "",
        "title:" + norm_title(r["title"]) if norm_title(r["title"]) else "") if k]


def read_csv(name):
    p = RAW / name
    return list(csv.DictReader(p.open(encoding="utf-8-sig"))) if p.exists() else None


def load_ieee():
    rows = read_csv("ieee.csv")
    if rows is None:
        return None
    out = []
    for r in rows:
        out.append({
            "source": "ieee", "title": r.get("Document Title", ""),
            "authors": r.get("Authors", "").replace(";", "; "),
            "year": r.get("Publication Year", ""), "venue": r.get("Publication Title", ""),
            "venue_type": "journal" if "journal" in r.get("Document Identifier", "").lower()
            else "conference",
            "doi": r.get("DOI", "").lower(), "arxiv_id": "", "abstract": r.get("Abstract", ""),
            "cited_by_count": r.get("Article Citation Count", ""),
            "url": r.get("PDF Link", "")})
    return out


def load_acm():
    p = RAW / "acm.bib"
    if not p.exists():
        return None
    text = p.read_text(encoding="utf-8")
    out = []
    for entry in re.split(r"\n(?=@)", text):
        m = re.match(r"@(\w+)\{", entry.strip())
        if not m:
            continue

        def field(name):
            f = re.search(rf"\b{name}\s*=\s*\{{((?:[^{{}}]|\{{[^{{}}]*\}})*)\}}", entry,
                          re.I | re.S)
            return re.sub(r"[{}]", "", re.sub(r"\s+", " ", f.group(1))).strip() if f else ""

        kind = m.group(1).lower()
        out.append({
            "source": "acm", "title": field("title"),
            "authors": field("author").replace(" and ", "; "),
            "year": field("year"),
            "venue": field("booktitle") or field("journal"),
            "venue_type": "journal" if kind == "article" else "conference",
            "doi": field("doi").lower(), "arxiv_id": "", "abstract": field("abstract"),
            "cited_by_count": "", "url": field("url")})
    return out


def main():
    sources = {}
    for name in ("arxiv", "openalex"):
        rows = read_csv(f"{name}.csv")
        if rows is not None:
            sources[name] = rows
    for name, loader in (("ieee", load_ieee), ("acm", load_acm)):
        rows = loader()
        if rows is not None:
            sources[name] = rows

    merged, by_key = [], {}
    order = ["openalex", "ieee", "acm", "arxiv"]  # published metadata first
    for name in order:
        for r in sources.get(name, []):
            keys = study_keys(r)
            hit = next((by_key[k] for k in keys if k in by_key), None)
            if hit is None:
                hit = {f: r.get(f, "") for f in FIELDS if f not in ("sid", "sources")}
                hit["sources"] = []
                merged.append(hit)
            else:
                for f in ("abstract", "arxiv_id", "doi", "cited_by_count", "year", "url"):
                    if not hit.get(f) and r.get(f):
                        hit[f] = r[f]
            if name not in hit["sources"]:
                hit["sources"].append(name)
            for k in keys:
                by_key.setdefault(k, hit)

    # Stable IDs: a study keeps its sid across re-runs (screening decisions are keyed
    # on sid); studies new in this run get the next free numbers.
    old = {}
    if OUT.exists():
        for r in csv.DictReader(OUT.open()):
            for k in study_keys(r):
                old.setdefault(k, r["sid"])
    next_id = max((int(v[1:]) for v in old.values()), default=0) + 1
    merged.sort(key=lambda h: (str(h["year"]), norm_title(h["title"])))
    for h in merged:
        sid = next((old[k] for k in study_keys(h) if k in old), None)
        if sid is None:
            sid, next_id = f"S{next_id:04d}", next_id + 1
        h["sid"] = sid
    merged.sort(key=lambda h: h["sid"])
    with OUT.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=FIELDS)
        w.writeheader()
        for h in merged:
            h["sources"] = "+".join(h["sources"]) if isinstance(h["sources"], list) else h["sources"]
            w.writerow(h)

    n1 = {k: len(v) for k, v in sources.items()}
    with COUNTS.open("w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["step", "description", "count"])
        for k, v in n1.items():
            w.writerow(["1", f"initial search: {k}", v])
        w.writerow(["1", "initial search: total (N1)", sum(n1.values())])
        w.writerow(["2", "after removing duplicates (N2)", len(merged)])
    print("N1 per source:", n1, "total", sum(n1.values()))
    print("N2 after dedup:", len(merged))


if __name__ == "__main__":
    main()
