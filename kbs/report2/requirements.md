# Report 2 — Systematic Literature Review: Requirements

What Report 2 must contain and how it is submitted, gathered from the course material in one place.
Sections 1–2 are **what the professor asks for** (each line cites its source). Section 3 is what the
SLR guidelines and example papers expect without the task stating it. Sections 4–5 are **our own
decisions**, kept separate so they are never mistaken for requirements.

Sources: `information/task.md`, `information/slr_steps.md`, `../course/notes.docx` (version of 2026-12-13), `information/slr-guidelines.pdf` (Kitchenham &
Charters 2007, v2.3), `information/slr-ex1.pdf` (Pachouly et al. 2022), `information/slr-ex2.pdf` (Giray et al. 2023).

---

## 1. Hard requirements (format, submission, grading)

| # | Requirement | Source |
|---|---|---|
| R1 | Report 2 is a **Systematic Literature Review (SLR)** on a topic of your choice, **ideally related to Report 1** | task.md |
| R2 | Written in **LaTeX on Overleaf** | task.md |
| R3 | Uses the course **latex-template** (`../course/latex-template.zip`: IEEEtran conference, `maindoc.tex` + `OurBiblio.bib`; Report 1 already uses it) | task.md |
| R4 | Add **radu.gaceanu@ubbcluj.ro as a collaborator** on the Overleaf project | task.md |
| R5 | Follow the SLR process in `slr_steps.md` and/or `slr-guidelines.pdf` (see section 2) | task.md, slr_steps.md |
| R6 | Upload through the form **https://forms.cloud.microsoft/e/Gg5v1EbuZb?origin=lprLink** | task.md |
| R7 | Deadline: **no later than week 12, i.e. before the holiday** | task.md |
| R8 | A late submission or presentation costs **1 point** | notes.docx |
| R9 | Weighting: **30%** of the grade | notes.docx |
| R10 | Report 2 becomes **part of the final report** (Reports 1 + 2 + Technical), submitted in the exam session | notes.docx |
| R11 | Grading spirit: what matters is learning the topic and the SLR process; the aim is "a good start of a possible future SLR paper", not a perfect full SLR | notes.docx, slr_steps.md |
| R12 | **Report 2 is reused in the final report (Report 4)** as its **related work**, and also feeds its abstract, introduction, conclusions and future work. Write it so those parts can be lifted into a full research paper | notes.docx (Report 4) |
| R13 | **One chance only**: Reports 1–3 are semester activity and cannot be re-evaluated in the exam or re-exam session (only Report 4 can be resubmitted) | notes.docx (Report 4) |

## 2. SLR process requirements (from `slr_steps.md`)

### 2.1 Planning the review
- [ ] **1.1 Need for the review**: why the topic needs a systematic synthesis (motivation, core terms, objectives).
- [ ] **1.2 Research questions (RQs)**: the example has 5–6 RQs covering techniques, datasets, metrics, preprocessing, trends over time, threats to validity / open challenges.
- [ ] **Goal + scope keywords**: one goal sentence; keywords grouped as *Domain*, *Approach* and *Outcome*.
- [ ] **1.3 Review protocol**: a document describing how the review is done, containing:
  - [ ] databases searched (examples given: IEEE Xplore, ACM DL, SpringerLink, ScienceDirect, Scopus, Web of Science)
  - [ ] search string(s)
  - [ ] inclusion criteria (IC) and exclusion criteria (EC)
  - [ ] data extraction procedure
  - [ ] synthesis procedure
  - [ ] quality-assessment checklist

### 2.2 Search strategy
- [ ] The search string is built from **concepts taken from the RQs**: OR within a concept group, AND between groups. The example has Domain AND Approach.
- [ ] Run it on each chosen database (adapting the syntax per database).

### 2.3 Inclusion / exclusion criteria
The example's criteria show what kind is expected:
- IC: the study proposes/evaluates an approach for the topic; reports quantitative results; a publication-year window (example: 2015–2025).
- EC: purely theoretical with no empirical evaluation; adjacent-but-different problem; duplicate or earlier version of an extended paper; full text not available.

### 2.4 Study selection: report the count after every step
| Step | Action | Count to report |
|---|---|---|
| 1 | Initial search, all results from all databases | N₁ |
| 2 | Remove duplicates | N₂ |
| 3 | Screen titles + abstracts against IC/EC | N₃ |
| 4 | Full-text review | N₄ |
| 5 | Final inclusion list | N₅ (= the papers reported on) |

**Explicit relaxation (slr_steps.md):** in step 4 you full-text review **only as many papers as you are comfortable handling**, and only those need to be in the report.

### 2.5 Data extraction and synthesis
- [ ] A **data-extraction form** (e.g. Excel), one row per included paper. The suggested fields, adapted to our topic: publication year, venue (conference/journal), authors, methods/algorithms, datasets/benchmarks, preprocessing/feature methods, metrics, results, tools, threats to validity, key findings.
- [ ] **Combine** the extracted data to find trends and **draw charts**.

### 2.6 Reporting structure (suggested structure of an SLR paper)
1. **Introduction**
2. **Review Methodology**: RQs, search strategy, IC/EC, data extraction and synthesis
3. **Results**: overview of selected studies, methods used, datasets and metrics, trends and findings
4. **Discussion**: insights and implications, limitations and threats to validity
5. **Conclusions and future work**

### 2.7 Role of the protocol and the spreadsheet

**The protocol (the plan, written before searching).** Kitchenham §5.4: *"A review protocol specifies the methods that will be used to undertake a specific systematic review. A pre-defined protocol is necessary to reduce the possibility of researcher bias."* Without it, which papers get picked and how they are read can drift towards what the reviewer expects to find. Fixing the rules first is what makes the review **systematic and reproducible**: anyone who reruns the same string with the same criteria should reach roughly the same set.
- *Contents:* need for the review, RQs, databases, search string, IC/EC, quality-assessment checklist, extraction fields, synthesis plan.
- *Where it goes:* it is a working document (`protocol.md`). Its content becomes the report's **Review Methodology** section almost verbatim. Any change made while running the review (e.g. refining the string) is recorded and reported.

**The spreadsheet (the data-extraction form, filled in while reading).** Kitchenham §6.4: the forms *"must be designed to collect all the information needed to address the review questions and the study quality criteria"*, and *"should be defined and piloted when the study protocol is defined"*.
- *Structure:* one row per included paper, one column per field: bibliographic data, one or more columns per RQ, quality-assessment scores, notes.
- *Why:* it forces every paper to be read for the same things, so papers can be compared. It is also the single source the **Results** section is built from: every table, count and chart in the report is a group-by or count over its columns. The RQ answers then come from data, not from memory.
- *Where it goes:* a working file (`extraction.xlsx`/`.csv`). The report shows it condensed as the **table of included studies**, per-RQ tables and charts. The full sheet can go in an appendix or be linked.

**Submission:** both are uploaded in the MS form together with the report PDF (decision 2026-12-13): `slr/protocol.pdf` and `slr/extraction.xlsx` (sheets: extraction, screening, search log). They are also visible through the Methodology and Results sections.

## 3. Expected by the guidelines and examples (not stated in the task)

Kitchenham's guidelines and both example SLRs include these. Adding them makes the report look like a real SLR.
- [ ] **Selection flow diagram** (PRISMA-style) showing N₁ → N₅ and the number excluded per step and reason.
- [ ] **Quality-assessment questions** (e.g. 4–6 yes/partly/no questions) with a **score per paper** (Kitchenham §6.5). Required here, since arXiv preprints are included (see 4.2).
- [ ] **Table of included studies** (ID, reference, year, venue, type).
- [ ] **One Results subsection per RQ**, each answering its RQ explicitly.
- [ ] **Threats to validity of the review itself**: search coverage, selection bias, single-reviewer extraction, publication bias.
- [ ] **Search log**: the date of each search, the exact string per database, and hits per database (for reproducibility).

## 4. Our decisions (agreed 2026-12-13)

| # | Decision | Rationale |
|---|---|---|
| D1 | **Topic: indirect prompt injection (IPI) against LLM-integrated applications and agents**, covering attacks, defenses, benchmarks and evaluation metrics | Directly related to Report 1 (R1). The narrow log/SOC niche has about 5–10 papers, too few for an SLR, so the lack of log/SOC coverage becomes a **finding** (the gap the thesis fills) |
| D2 | **Sources: arXiv** (as grey literature), **OpenAlex, IEEE Xplore and ACM DL**. SpringerLink, ScienceDirect and Scopus are covered only through OpenAlex (protocol §3.1). If the IEEE and ACM exports are not done by Dec 17, the review uses arXiv and OpenAlex only and says so | Springer, Elsevier and Scopus have no open search interface. Most IPI work is on arXiv. Preprints are flagged in quality assessment (a "peer-reviewed?" QA question) and in the threats to validity |
| D3 | **About 15 papers** in the final full-text-reviewed set | Uses the step-4 relaxation: enough for trend tables and charts, and feasible by the deadline |
| D4 | **Deadline: week 12 = next week (Dec 14–20, 2026). Submit as early as possible, target Dec 18** | The user confirmed week 12 is next week. Fast-track schedule in section 8 |
| D5 | Overleaf project based on `latex-template.zip`, same setup as `../report1/latex/` | R2, R3 |
| D6 | **Length: no fixed target. Present every SLR step in enough detail.** Expect about **10–12 IEEEtran pages plus references** | The professor sets no page count. Estimate: the two example SLRs are 33 pp (146 studies) and 26 pp (102 studies) in Elsevier journal format. With ~15 studies the Results part shrinks a lot, while Introduction, Methodology and Discussion keep most of their length. For scale, a synthesis of SE SLRs reports a median of 57 reviewed papers [arXiv:2307.06056] |

## 5. Link to the thesis (Bachelor-s repo)

The SLR reviews **literature, not the app**. The repo shapes it only in these ways:

- **The SLR RQs should feed the thesis RQs** (`docs/Propunere_Licenta_EN.md` in Bachelor-s):
  - Thesis RQ1: susceptibility of small local models (attack-class ordering)
  - Thesis RQ2: optimization-based vs LLM-driven attacks under field constraints
  - Thesis RQ3: transferability of optimized payloads
  - Thesis RQ4: trained defenses vs inference-time defenses vs detectors, and their utility cost

  So the SLR RQs should cover: attack classes and delivery channels, attack-generation methods (handcrafted vs optimization vs LLM-driven), defenses, benchmarks and metrics, and the application settings studied.
- **Known-paper validation set ("quasi-gold standard", Kitchenham):** the 13 papers in Bachelor-s `docs/bibliography_summary.md` are Greshake et al. 2023, Poisoning the Watchtower, LogJack, GCG, PAIR, StruQ, SecAlign, Meta-SecAlign, Spotlighting, ASTRA, InjecAgent, AgentDojo and the LLM-for-SOC survey. The search string must **retrieve the in-scope ones**, and is refined if it misses some. They are **not added by hand** (that would break reproducibility).
- **Not used:** the app's code and experiment results (`logsub/`, `notebooks/results/*.csv`) belong to the **Technical report**, not the SLR.

## 6. Unspecified: confirm with the professor

- [ ] **Presentation**: probably none. The notes' Report 2 section asks only for an upload, while Reports 1 and 3 explicitly mention presenting. Confirm
- [x] ~~Exact date~~: week 12 = next week (D4)
- [x] ~~Length~~: no target; enough detail per step, about 10–12 pp (D6)
- [x] ~~arXiv~~: included (D2)
- [x] ~~Protocol/spreadsheet submitted separately?~~: yes, both are uploaded in the MS form with the report (§2.7)

## 7. Deliverables checklist

- [ ] Overleaf project created from the template; radu.gaceanu@ubbcluj.ro added as collaborator
- [x] Review protocol (need, RQs, databases, search string, IC/EC, QA checklist, extraction/synthesis plan)
- [ ] Search log: date, exact string and hits per database (**IEEE and ACM missing**)
- [ ] Selection counts N₁…N₅ and the flow diagram
- [ ] Data-extraction spreadsheet (15 rows) and quality-assessment scores (**filled in; author check of the subset open**: `slr/data/verification_*.csv`)
- [x] Charts/tables of the synthesis
- [ ] Report PDF in the 5-part structure (section 2.6) with bibliography
- [ ] Protocol PDF and extraction spreadsheet exported for the form
- [ ] Uploaded through the form (R6) before the deadline: report PDF, protocol, spreadsheet

## 8. Fast-track schedule (week 12)

| Day | Work | Output |
|---|---|---|
| Sun 13 | Protocol: need, RQs, concept groups and search string, IC/EC, QA questions, extraction fields; create Overleaf and add collaborator | `protocol.md`, Overleaf project |
| Mon 14 | Run the searches on every database plus arXiv; log the counts; check the string against the known-paper set (§5); deduplicate; screen titles and abstracts | search log, N₁–N₃ |
| Tue 15 – Wed 16 | Full-text review and extraction for ~15 papers; QA scores | `extraction` sheet, N₄–N₅ |
| Thu 17 | Synthesis: tables and charts per RQ; write Methodology and Results | figures, 2 sections |
| Fri 18 | Introduction, Discussion and threats, Conclusions; final read-through; **submit** | PDF uploaded |
| Sat 19 – Sun 20 | Buffer | |

