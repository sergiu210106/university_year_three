# Plan: fix Report 2 (SLR) before submission

## Context
Report 2 is due in week 12 (by Dec 20; target Dec 18). It looks finished: five sections, a protocol, a spreadsheet, generated figures. All N₁–N₅ counts, cite keys and table scores match the CSVs, all 10 known studies are retrieved, and the Overleaf zip matches `latex/`.

Checking its claims against the data and the 16 full texts found problems that must be fixed first:

| # | Problem | Evidence |
|---|---|---|
| **A** | **Claims a search that was not done.** Abstract, §II and conclusion say 4 sources; IEEE and ACM were never searched and print "*pending*" | `slr/data/raw/` has only arXiv + OpenAlex |
| **B** | **Claims human checking that did not happen.** 598 screening decisions and 15 extractions were LLM-written within minutes; the text credits the author | file times: search 10:22, screening 10:26, PDFs to text 10:29, extraction 10:32 |
| **C** | **The main defense conclusion is wrong.** SecAlign is called an "exception" that resists adaptive attacks | ToolHijacker (in our sample) gets 97.5% / 86.9% against SecAlign (gradient-free, MetaTool / ToolBench); ASTRA (S0114) gets 82.5% (Mistral) and 72.5% (Llama-3) |
| **D** | ASTRA is described as "an attention-based **detector**"; it is the attack that breaks StruQ and SecAlign | `02-methodology.tex`, Search validation |
| **E** | Smaller factual errors (step 3) | full texts |

**Your decisions:** you export IEEE + ACM; you check a subset, and the report states exactly that.

## Status (2026-12-15)
- **Done:** steps 1, 3, 4 and 5 (IEEE: 114 hits, 20 new records, 10 of them eligible; ACM dropped, protocol v1.4); both verification sheets of step 2 are ready to fill in.
- **Open, you:** filling in the two sheets (step 2), Overleaf and the form (step 6).
- Until then the report prints bold **[PENDING: ...]** marks. They disappear when the data files are complete and `synthesis.py` is run again. **Do not submit while any are visible.**
- The LaTeX has not been compiled yet.
- **Review of 2026-12-15:** also corrected: the abstract's old gap claim, "two existing" log studies, ToolHijacker's retrieval step, and perplexity of LLM-driven payloads. Extraction was keyword-based, not a complete reading; the report now says so. About 30 general detector papers were screened inconsistently (EC1); disclosed as a threat, not rescreened.
- Differences from the plan below: S0452's author list had two different people, not a duplicate; NetInjectBench also covers logs, and the IEEE search added S0606, so six security-operations studies involve logs, not four. S0606 already tests 7–8B models on logs, which narrows the thesis gap to *optimized* payloads.

## Step 1: IEEE and ACM search (you export, I process)
**You:** run the two queries in `slr/protocol.md` §3.2, years 2022–2026, and note the hit counts.
- IEEE Xplore: Command Search, then Export to CSV, saved as `slr/data/raw/ieee.csv`
- ACM DL: Advanced Search, select all, Export Citations as BibTeX, saved as `slr/data/raw/acm.bib`

**Me:**
1. Check row counts against your hit counts. Append both searches to `data/search_log.csv`.
2. Run `merge.py` (already reads both files and keeps existing study IDs). Propose screening for new records only.
3. Run `sample.py`. If a new study enters a top 5, do its full-text extraction; otherwise the sample stays.
4. Put the real search dates in Table I, the Fig. 2 caption and the threats section (they now say 2026-12-13 only).

*Fallback:* if the exports are not there by Thursday Dec 17, drop both sources (protocol v1.3, text changed to two sources).

## Step 2: Your verification of a subset
I prepare two files in `slr/data/`:
- `verification_screening.csv`, about 80 records with title, abstract, proposed decision and an empty `author_decision` column:
  - 40 drawn at random with a fixed seed
  - about 40 borderline: unclear exclusions (EC4–EC6, IC1, IC4) and included studies whose abstract shows no indirect channel (e.g. S0002, S0057, S0156, S0255)
- `verification_extraction.csv`: for each full-text study, the key claims and QA scores with the supporting quote and page, and an empty `author_ok` column

You fill them in. I apply the corrections and compute agreement **on the random 40 only** (the borderline set is not representative). If agreement is below 90%, we check more before submitting.

## Step 3: Correct the data (`slr/data/extraction.csv`)
- **QA5 (artifacts):** AttriGuard (S0233) and Retrieval Barrier (S0419) both release on Zenodo: 0 → 1. ToolHijacker is on request only: 0 → 0.5. Code released becomes **13 of 15**; the QA mean becomes about 6.2.
- **SecAlign statistics:** its standard deviation is for the attack *loss* in a figure, not for success rates, so it no longer counts. Uncertainty reported: 5 → **4**.
- **SecAlign limitations:** add ToolHijacker's result.
- **`citations` column** is empty: fill from `data/citations.csv`.

## Step 4: Correct the report (`latex/sections/*.tex`, `main.tex`)
- **Defense conclusion** (abstract iii, RQ3 text + Table VI, Discussion "Main findings", Conclusion RQ3). New message: *SecAlign lowers the success of the attacks it was tested on, but stronger or differently placed attacks break it; AttriGuard is the only sampled defense with low reported adaptive success, measured by its own authors.*
- **New short paragraph, "Evidence outside the sample"**, labelled as abstract-level: S0114, S0108 (Meta-SecAlign still 32%), S0513 (near 100% adaptive), S0381, S0174 (attacks under MELON), S0116 (SecAlign loses utility).
- **ASTRA:** "detector" → "an attack on fine-tuning defenses".
- **MELON:** 0.32% ASR / 68.7% utility belong to **MELON-Aug on GPT-4o**; plain MELON has 0.24% / 58.8%.
- **RQ4 models:** remove "7–8B models serve as agent backbone only in the adaptive-attack study". InjecAgent and ToolHijacker also test 7–8B models.
- **RQ2:** ToolHijacker's gradient-free attack is LLM-driven refinement, a category the protocol defines but Table V omits. Add the row, with TAP from StruQ (97% → 9%). This feeds thesis RQ2.
- **Security operations / thesis gap:** RAPID (S0482) also covers input logs, so "only three study logs" becomes four. LogJack tests several open models, all large. NetInjectBench (S0409) does test 7–8B models, but for network operations. Restate the gap as *optimized payloads in logs against small local models*, "as far as the abstracts show" where the full text was not read.
- **Honest process text** (§II Selection procedure, Data extraction; §IV Threats): LLM proposed screening **and** extraction; author verified the subset, with the agreement rate. Delete "The author checked every proposed decision", "done by one person" and the "records were read and not only filtered" argument.
- **Protocol changes:** "one change was needed" → all changes in the log (v1.1, v1.2, and v1.3 below).
- **Sampling threat:** citations per year use the *published* date. Counting from first arXiv posting would replace S0419, S0233 and S0115 (S0544, S0078 and S0126 or S0155 rank higher). Keep the rule, disclose the sensitivity.

## Step 5: Protocol and scripts
- `protocol.md` → **v1.3**: LLM-assisted extraction, subset verification, search dates. Fix §7, which still promises channel counts over the eligible set (dropped in v1.2).
- `synthesis.py`: generate macros for the percentages and counts now typed by hand (48%, 32%, "10 of 15", "11 of 15", the Table IV means), so new IEEE/ACM records cannot leave stale numbers. Check that the hard-coded exclusion list in Fig. 1 still covers every criterion.
- `bib.py`: two cited entries (S0336, S0452) contain Cyrillic author names, which break pdfLaTeX. Add a Latin-spelling override, and remove the duplicated author in S0452.
- `export.py`: version and date in the README sheet; add a verification sheet.
- `requirements.md`: D2 still lists SpringerLink/ScienceDirect/Scopus as searched directly; update it and tick finished items.

## Step 6: Rebuild and submit
1. Run `merge.py → sample.py → synthesis.py → bib.py → export.py`, then rebuild `report2-overleaf.zip`.
2. **You:** upload to Overleaf, compile, send me the PDF or any errors. Add radu.gaceanu@ubbcluj.ro as collaborator.
3. **You:** submit the report PDF, `protocol.pdf` and `extraction.xlsx` through the form.
4. Commit on `master` with explicit paths and no co-author tag, only when you ask.

**Order:** steps 3–5 do not depend on you, so I start there. Your exports come next (they change the counts), then your verification, then the rebuild.

## Verification
- `grep` finds no `pending`, "checked every", "attention-based detector" or other removed claim in `latex/`.
- A read-only script recomputes N₁–N₅, every percentage and Tables IV–VI from the CSVs and compares them with the text.
- Every number quoted from a sampled study is found in `data/fulltext/*.txt`; those from other studies in their abstract or arXiv PDF.
- All cite keys resolve; cited bib entries contain no Cyrillic.
- LaTeX is not installed here, so compilation is checked on Overleaf: no errors, no `??`, tables inside margins, about 10–12 pages.
- Final read of the PDF, with the abstract, Discussion and Conclusion saying the same thing about defenses.
