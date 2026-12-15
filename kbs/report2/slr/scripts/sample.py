"""Step 4 sample rule (protocol.md §4.4): pick the studies for full-text review.

The eligible set (screening decision I) is stratified by primary contribution:
  attack | defense | benchmark+empirical
Within each stratum studies are ranked by citations per year since publication
(OpenAlex cited_by_count); ties prefer peer-reviewed studies. The top PER_STRATUM
of each stratum form the sample. Studies later excluded on full text are listed in
data/fulltext_exclusions.csv (sid,criterion,reason) and are replaced by the next in rank.

Outputs: data/citations.csv (cache of OpenAlex lookups), data/ranking.csv (full
ranking per stratum), data/sample.csv (the selected studies), data/sample_sensitivity.csv
(which studies the rule would pick if age were counted from the first arXiv posting
instead of the publication date; reported as a threat to validity, not used to select).

Usage:  python3 scripts/sample.py [--refresh]
"""
import csv
import datetime as dt
import json
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
D = ROOT / "data"
PER_STRATUM = 5
SEARCH_DATE = dt.date(2026, 12, 13)
STRATA = {"attack": "attack", "defense": "defense",
          "benchmark": "benchmark+empirical", "empirical": "benchmark+empirical"}
UA = {"User-Agent": "slr-search-script/1.0"}


def get(url, tries=8):
    for i in range(tries):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=60) as r:
                return json.loads(r.read().decode())
        except urllib.error.HTTPError as e:
            if e.code not in (429, 500, 502, 503) or i == tries - 1:
                raise
            time.sleep(int(e.headers.get("Retry-After") or 0) or min(60, 5 * 2 ** i))


def lookup_key(r):
    if r["doi"] and "arxiv" not in r["doi"]:
        return "doi", r["doi"]
    if r["arxiv_id"]:
        return "doi", f"10.48550/arxiv.{r['arxiv_id']}"
    if "openalex.org/W" in r["url"]:
        return "openalex", r["url"].rsplit("/", 1)[1]
    return None, None


def fetch_citations(rows, refresh):
    cache_p = D / "citations.csv"
    cache = {}
    if cache_p.exists() and not refresh:
        cache = {c["sid"]: c for c in csv.DictReader(cache_p.open())}
    todo = [r for r in rows if r["sid"] not in cache]
    by_kind = {"doi": {}, "openalex": {}}
    for r in todo:
        kind, key = lookup_key(r)
        if kind:
            by_kind[kind][key.lower()] = r["sid"]
    for kind, mapping in by_kind.items():
        keys = list(mapping)
        for i in range(0, len(keys), 50):
            chunk = keys[i:i + 50]
            flt = f"{kind}:" + "|".join(chunk)
            d = get("https://api.openalex.org/works?" + urllib.parse.urlencode(
                {"filter": flt, "per-page": 50,
                 "select": "id,doi,cited_by_count,publication_date"}))
            for w in d["results"]:
                k = ((w.get("doi") or "").replace("https://doi.org/", "").lower()
                     if kind == "doi" else w["id"].rsplit("/", 1)[1].lower())
                sid = mapping.get(k)
                if sid:
                    cache[sid] = {"sid": sid, "cited_by_count": w["cited_by_count"],
                                  "publication_date": w.get("publication_date") or ""}
            time.sleep(0.5)
    for r in rows:  # not found in OpenAlex: fall back to merged metadata
        cache.setdefault(r["sid"], {"sid": r["sid"], "cited_by_count": r["cited_by_count"] or 0,
                                    "publication_date": f"{r['year']}-07-01"})
    with cache_p.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["sid", "cited_by_count", "publication_date"])
        w.writeheader()
        w.writerows(sorted(cache.values(), key=lambda c: c["sid"]))
    return cache


def sensitivity(ranked, chosen, excluded):
    posted = {r["arxiv_id"]: r["date"] for r in csv.DictReader((D / "raw" / "arxiv.csv").open())}
    alt = []
    for r in ranked:
        first = min(r["publication_date"], posted.get(r["arxiv_id"], r["publication_date"]))
        years = max(0.5, (SEARCH_DATE - dt.date.fromisoformat(first)).days / 365.25)
        alt.append(dict(r, first_posted=first, cites_per_year_posted=round(r["cited_by_count"] / years, 2)))
    alt.sort(key=lambda r: (r["stratum"], -r["cites_per_year_posted"], r["peer_reviewed"] != "yes"))
    fields = ["stratum", "sid", "title", "first_posted", "cites_per_year_posted", "in_sample", "in_alternative"]
    out = []
    for stratum in sorted({r["stratum"] for r in alt}):
        top = [r["sid"] for r in alt if r["stratum"] == stratum and r["sid"] not in excluded][:PER_STRATUM]
        out += [dict({k: r[k] for k in fields[:5]}, in_sample="yes" if r["sid"] in chosen else "",
                     in_alternative="yes" if r["sid"] in top else "")
                for r in alt if r["stratum"] == stratum and (r["sid"] in chosen or r["sid"] in top)]
    with (D / "sample_sensitivity.csv").open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fields, lineterminator="\n")
        w.writeheader()
        w.writerows(out)


def main():
    merged = {r["sid"]: r for r in csv.DictReader((D / "merged.csv").open())}
    screening = list(csv.DictReader((D / "screening.csv").open()))
    eligible = [dict(merged[s["sid"]], **s) for s in screening if s["decision"] == "I"]
    cites = fetch_citations(eligible, "--refresh" in sys.argv)

    excl_p = D / "fulltext_exclusions.csv"
    excluded = {e["sid"] for e in csv.DictReader(excl_p.open())} if excl_p.exists() else set()

    ranked = []
    for r in eligible:
        c = cites[r["sid"]]
        pub = dt.date.fromisoformat(c["publication_date"] or f"{r['year']}-07-01")
        years = max(0.5, (SEARCH_DATE - pub).days / 365.25)
        peer = r["venue_type"] in ("journal", "conference")
        ranked.append(dict(r, stratum=STRATA[r["contribution"]],
                           cited_by_count=int(c["cited_by_count"] or 0),
                           publication_date=pub.isoformat(),
                           cites_per_year=round(int(c["cited_by_count"] or 0) / years, 2),
                           peer_reviewed="yes" if peer else "no"))
    ranked.sort(key=lambda r: (r["stratum"], -r["cites_per_year"], r["peer_reviewed"] != "yes"))

    out_fields = ["stratum", "rank", "sid", "title", "year", "venue", "peer_reviewed",
                  "cited_by_count", "cites_per_year", "setting", "selected"]
    sample, rows_out = [], []
    for stratum in sorted(set(r["stratum"] for r in ranked)):
        n = 0
        for i, r in enumerate([x for x in ranked if x["stratum"] == stratum], 1):
            sel = ""
            if r["sid"] in excluded:
                sel = "excluded-fulltext"
            elif n < PER_STRATUM:
                sel, n = "yes", n + 1
                sample.append(r)
            rows_out.append(dict({k: r.get(k, "") for k in out_fields}, rank=i, selected=sel))
    for name, data in (("ranking.csv", rows_out),
                       ("sample.csv", [dict({k: r.get(k, "") for k in out_fields},
                                            rank="", selected="yes") for r in sample])):
        with (D / name).open("w", newline="") as f:
            w = csv.DictWriter(f, fieldnames=out_fields, lineterminator="\n")
            w.writeheader()
            w.writerows(data)
    sensitivity(ranked, {r["sid"] for r in sample}, excluded)
    for r in sample:
        print(f"{r['stratum']:20} {r['sid']} {r['cites_per_year']:8} {r['peer_reviewed']:3} "
              f"{r['title'][:70]}")


if __name__ == "__main__":
    main()
