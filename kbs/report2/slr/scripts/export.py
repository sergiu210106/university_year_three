"""Build the files uploaded with the report (protocol.md §6, requirements.md §2.7).

  protocol.pdf      from protocol.md (minimal Markdown -> HTML -> PDF via LibreOffice)
  extraction.xlsx   sheets: README, extraction, quality, screening, search_log, selection,
                    fulltext_excl, verif_screening, verif_extraction
                    (flat ODS written here, converted to xlsx via LibreOffice)

Usage:  python3 scripts/export.py      (needs `soffice` on PATH)
"""
import csv
import html
import re
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
D = ROOT / "data"


# ---------------------------------------------------------------- protocol
def inline(s):
    s = html.escape(s, quote=False)
    s = re.sub(r"`([^`]+)`", r"<code>\1</code>", s)
    s = re.sub(r"\*\*([^*]+)\*\*", r"<b>\1</b>", s)
    s = re.sub(r"(?<![\w*])\*([^*]+)\*(?![\w*])", r"<i>\1</i>", s)
    return s


def md_to_html(md):
    out, lines, i = [], md.splitlines(), 0
    while i < len(lines):
        ln = lines[i]
        if ln.startswith("```"):
            j = i + 1
            while not lines[j].startswith("```"):
                j += 1
            out.append("<pre>" + html.escape("\n".join(lines[i + 1:j])) + "</pre>")
            i = j + 1
            continue
        if ln.startswith("|"):
            rows = []
            while i < len(lines) and lines[i].startswith("|"):
                cells = [c.strip() for c in lines[i].strip().strip("|").split("|")]
                if not all(re.fullmatch(r":?-+:?", c) for c in cells):
                    rows.append(cells)
                i += 1
            t = ["<table>"]
            for k, r in enumerate(rows):
                tag = "th" if k == 0 else "td"
                t.append("<tr>" + "".join(f"<{tag}>{inline(c)}</{tag}>" for c in r) + "</tr>")
            out.append("\n".join(t) + "</table>")
            continue
        m = re.match(r"(#{1,4}) (.*)", ln)
        if m:
            n = len(m.group(1))
            out.append(f"<h{n}>{inline(m.group(2))}</h{n}>")
        elif re.match(r"\s*([-*]|\d+\.) ", ln):
            ordered = bool(re.match(r"\s*\d+\.", ln))
            tag = "ol" if ordered else "ul"
            items = []
            while i < len(lines) and re.match(r"\s*([-*]|\d+\.) ", lines[i]):
                items.append("<li>" + inline(re.sub(r"\s*([-*]|\d+\.) ", "", lines[i], count=1)) + "</li>")
                i += 1
            out.append(f"<{tag}>" + "".join(items) + f"</{tag}>")
            continue
        elif ln.strip() == "---":
            out.append("<hr/>")
        elif ln.strip():
            out.append(f"<p>{inline(ln)}</p>")
        i += 1
    css = ("body{font-family:'DejaVu Sans',sans-serif;font-size:10pt} table{border-collapse:collapse}"
           "td,th{border:1px solid #999;padding:3px;vertical-align:top;font-size:9pt} th{background:#e8eef5}"
           "pre,code{font-family:'DejaVu Sans Mono',monospace;font-size:8.5pt} pre{background:#f4f4f4;padding:4px}")
    return f"<html><head><meta charset='utf-8'><style>{css}</style></head><body>" + "\n".join(out) + "</body></html>"


def soffice(src, fmt, outdir):
    subprocess.run(["soffice", "--headless", "--convert-to", fmt, "--outdir", str(outdir), str(src)],
                   check=True, capture_output=True)


# ---------------------------------------------------------------- spreadsheet
def cell(v):
    try:
        f = float(v)
        if v.strip() and re.fullmatch(r"-?\d+(\.\d+)?", v.strip()):
            return f'<table:table-cell office:value-type="float" office:value="{f}"><text:p>{v}</text:p></table:table-cell>'
    except ValueError:
        pass
    return f'<table:table-cell office:value-type="string"><text:p>{html.escape(v)}</text:p></table:table-cell>'


def sheet(name, rows):
    body = "".join("<table:table-row>" + "".join(cell(str(c)) for c in r) + "</table:table-row>" for r in rows)
    return f'<table:table table:name="{html.escape(name)}">{body}</table:table>'


def read(name):
    with (D / name).open() as f:
        return list(csv.reader(f))


def main():
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp / "protocol.html").write_text(md_to_html((ROOT / "protocol.md").read_text()))
        soffice(tmp / "protocol.html", "pdf:writer_web_pdf_Export", tmp)
        (ROOT / "protocol.pdf").write_bytes((tmp / "protocol.pdf").read_bytes())

        merged = {r["sid"]: r for r in csv.DictReader((D / "merged.csv").open())}
        scr = [["sid", "title", "year", "venue_type", "sources", "decision", "criterion", "contribution", "setting"]]
        for r in csv.DictReader((D / "screening.csv").open()):
            m = merged[r["sid"]]
            scr.append([r["sid"], m["title"], m["year"], m["venue_type"], m["sources"],
                        r["decision"], r["criterion"], r["contribution"], r["setting"]])
        ext = read("extraction.csv")
        qcols = [ext[0].index(c) for c in ["sid", "short_name"] + [f"QA{i}" for i in range(1, 8)] + ["QA_total"]]
        quality = [[r[c] for c in qcols] for r in ext]
        version = re.search(r"Protocol version:\*\* ([\d.]+)", (ROOT / "protocol.md").read_text()).group(1)
        readme = [["SLR: Indirect prompt injection against LLM-integrated applications and agents"],
                  [f"Author: Sergiu-Florian Tuduce, Babes-Bolyai University. Protocol v{version}. Search dates: see search_log."],
                  [""],
                  ["Sheet", "Content"],
                  ["extraction", "Data-extraction form: one row per full-text study (N5), filled in by an LLM assistant; fields defined in protocol section 6"],
                  ["quality", "Quality-assessment scores QA1-QA7 (protocol section 5): 1 = yes, 0.5 = partly, 0 = no"],
                  ["screening", "Title/abstract screening of all N2 records, proposed by an LLM assistant: decision I/E, criterion, contribution and setting coding"],
                  ["search_log", "Date, exact query and number of hits per source"],
                  ["selection", "Number of records after each selection step"],
                  ["fulltext_excl", "Studies excluded at full-text review, with reason"],
                  ["verif_screening", "Second pass of the LLM assistant over a subset of the screening decisions (protocol section 4.3)"],
                  ["verif_extraction", "Key claims and quality scores compared with the quoted passages (protocol section 6)"]]
        fods = ('<?xml version="1.0" encoding="UTF-8"?><office:document '
                'xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" '
                'xmlns:table="urn:oasis:names:tc:opendocument:xmlns:table:1.0" '
                'xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" '
                'office:version="1.2" office:mimetype="application/vnd.oasis.opendocument.spreadsheet">'
                '<office:body><office:spreadsheet>'
                + sheet("README", readme) + sheet("extraction", ext) + sheet("quality", quality)
                + sheet("screening", scr) + sheet("search_log", read("search_log.csv"))
                + sheet("selection", read("selection_counts.csv"))
                + sheet("fulltext_excl", read("fulltext_exclusions.csv"))
                + sheet("verif_screening", read("verification_screening.csv"))
                + sheet("verif_extraction", read("verification_extraction.csv"))
                + "</office:spreadsheet></office:body></office:document>")
        (tmp / "extraction.fods").write_text(fods)
        soffice(tmp / "extraction.fods", "xlsx", tmp)
        (ROOT / "extraction.xlsx").write_bytes((tmp / "extraction.xlsx").read_bytes())
    print("wrote", ROOT / "protocol.pdf", "and", ROOT / "extraction.xlsx")


if __name__ == "__main__":
    main()
