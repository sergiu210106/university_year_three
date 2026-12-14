"""Run the protocol's search string (protocol.md §3.2) on arXiv and OpenAlex.

Writes the raw results unchanged to data/raw/<source>.csv and appends one row per
source to data/search_log.csv (date, exact query, hits).

Usage:  python3 scripts/search.py [arxiv] [openalex]   (default: both)
"""
import csv
import datetime as dt
import json
import re
import time
import urllib.parse
import urllib.error
import urllib.request
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RAW = ROOT / "data" / "raw"
LOG = ROOT / "data" / "search_log.csv"
UA = {"User-Agent": "slr-search-script/1.0"}

CONCEPT2 = ["indirect", "agent", "agents", "agentic", '"LLM-integrated"', "retrieval",
            "tool", "tools", "external", '"third-party"', "email", "web", "data"]
FROM = "2022-01-01"
FIELDS = ["source", "source_id", "title", "authors", "year", "date", "venue",
          "venue_type", "doi", "arxiv_id", "abstract", "cited_by_count", "url"]


def get(url, tries=10):
    for i in range(tries):
        try:
            req = urllib.request.Request(url, headers=UA)
            with urllib.request.urlopen(req, timeout=60) as r:
                return r.read().decode("utf-8")
        except urllib.error.HTTPError as e:
            if e.code not in (401, 429, 500, 502, 503) or i == tries - 1:
                raise
            print(f"  HTTP {e.code}, retrying ({i + 1}/{tries})", file=sys.stderr)
            time.sleep(int(e.headers.get("Retry-After") or 0) or min(60, 5 * 2 ** i))


def clean(s):
    return re.sub(r"\s+", " ", s or "").strip()


# ---------------------------------------------------------------- arXiv
def search_arxiv(today):
    until = today.strftime("%Y%m%d") + "2359"
    c2 = " OR ".join(f"abs:{t}" for t in CONCEPT2)
    query = f'ti:"prompt injection" AND ({c2}) AND submittedDate:[202201010000 TO {until}]'
    ns = {"a": "http://www.w3.org/2005/Atom", "o": "http://a9.com/-/spec/opensearch/1.1/",
          "x": "http://arxiv.org/schemas/atom"}
    rows, start, total = [], 0, None
    while total is None or start < total:
        url = ("https://export.arxiv.org/api/query?" + urllib.parse.urlencode(
            {"search_query": query, "start": start, "max_results": 100,
             "sortBy": "submittedDate", "sortOrder": "ascending"}))
        root = ET.fromstring(get(url))
        total = int(root.find("o:totalResults", ns).text)
        entries = root.findall("a:entry", ns)
        if not entries and start < total:  # transient empty page: retry once
            time.sleep(5)
            continue
        for e in entries:
            aid = re.sub(r"v\d+$", "", e.find("a:id", ns).text.rsplit("/abs/", 1)[1])
            pub = e.find("a:published", ns).text[:10]
            doi = e.find("x:doi", ns)
            jref = e.find("x:journal_ref", ns)
            rows.append({
                "source": "arxiv", "source_id": aid,
                "title": clean(e.find("a:title", ns).text),
                "authors": "; ".join(clean(a.find("a:name", ns).text)
                                     for a in e.findall("a:author", ns)),
                "year": pub[:4], "date": pub,
                "venue": clean(jref.text) if jref is not None else "arXiv",
                "venue_type": "preprint",
                "doi": (doi.text.lower() if doi is not None else ""),
                "arxiv_id": aid,
                "abstract": clean(e.find("a:summary", ns).text),
                "cited_by_count": "", "url": f"https://arxiv.org/abs/{aid}"})
        start += 100
        time.sleep(3)  # arXiv API etiquette
    return query, total, rows


# ---------------------------------------------------------------- OpenAlex
def abstract_from_index(inv):
    if not inv:
        return ""
    pos = [(i, w) for w, idx in inv.items() for i in idx]
    return " ".join(w for _, w in sorted(pos))


def search_openalex(today):
    flt = (f'title.search:"prompt injection",'
           f'abstract.search:{" OR ".join(CONCEPT2)},'
           f'from_publication_date:{FROM},to_publication_date:{today.isoformat()},'
           f'primary_location.source.type:journal|conference')
    # basic page= paging: cursor paging needs an API key
    rows, page, total = [], 1, None
    while total is None or len(rows) < total:
        url = "https://api.openalex.org/works?" + urllib.parse.urlencode(
            {"filter": flt, "per-page": 200, "page": page})
        d = json.loads(get(url))
        total = d["meta"]["count"]
        for w in d["results"]:
            loc = w.get("primary_location") or {}
            src = loc.get("source") or {}
            doi = (w.get("doi") or "").replace("https://doi.org/", "").lower()
            arxiv_id = ""
            m = re.search(r"arxiv\.(\d{4}\.\d{4,5})", doi)
            if m:
                arxiv_id = m.group(1)
            rows.append({
                "source": "openalex", "source_id": w["id"].rsplit("/", 1)[1],
                "title": clean(w.get("title")),
                "authors": "; ".join(clean(a["author"]["display_name"])
                                     for a in w.get("authorships", [])),
                "year": w.get("publication_year"), "date": w.get("publication_date"),
                "venue": clean(src.get("display_name")), "venue_type": src.get("type", ""),
                "doi": doi, "arxiv_id": arxiv_id,
                "abstract": clean(abstract_from_index(w.get("abstract_inverted_index"))),
                "cited_by_count": w.get("cited_by_count"),
                "url": w.get("doi") or w["id"]})
        if not d["results"]:
            break
        page += 1
        time.sleep(1)
    return "https://api.openalex.org/works?filter=" + flt, total, rows


def main():
    today = dt.date.today()
    RAW.mkdir(parents=True, exist_ok=True)
    new_log = not LOG.exists()
    with LOG.open("a", newline="") as lf:
        log = csv.writer(lf)
        if new_log:
            log.writerow(["timestamp", "source", "query", "hits_reported", "records_saved"])
        wanted = sys.argv[1:] or ["arxiv", "openalex"]
        for name, fn in [("arxiv", search_arxiv), ("openalex", search_openalex)]:
            if name not in wanted:
                continue
            query, total, rows = fn(today)
            with (RAW / f"{name}.csv").open("w", newline="") as f:
                w = csv.DictWriter(f, fieldnames=FIELDS)
                w.writeheader()
                w.writerows(rows)
            log.writerow([dt.datetime.now().isoformat(timespec="seconds"), name, query,
                          total, len(rows)])
            print(f"{name}: {total} hits, {len(rows)} saved")


if __name__ == "__main__":
    main()
