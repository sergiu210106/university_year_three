# SLR Protocol — Indirect Prompt Injection Against LLM-Integrated Applications and Agents: Attacks, Defenses and Evaluation

**Author:** Sergiu-Florian Tuduce, Babeș-Bolyai University
**Course:** Knowledge-Based Systems, Theoretical Report 2 (SLR)
**Protocol version:** 1.5, 2026-12-15 (v1.0 defined before the searches were run; changes in §9)
**Guideline followed:** Kitchenham & Charters, *Guidelines for performing Systematic Literature Reviews in Software Engineering*, v2.3, EBSE-2007-01

---

## 1. Background and need for the review

LLMs are increasingly embedded in applications that read external content: retrieval-augmented assistants, e-mail and browsing assistants, tool-using agents, and security copilots that read logs. Because an LLM receives its instructions and the data it processes in one token stream, text inside that data can be followed as an instruction. This is **indirect prompt injection (IPI)** (Greshake et al., 2023). Since 2023 the literature has grown very quickly (several hundred papers, most of them arXiv preprints). It proposes attacks, defenses and benchmarks with different threat models and incompatible metrics.

A systematic synthesis is needed because:
1. there is no consolidated view of **through which channels** injections arrive and **which settings** have been studied, so it is unclear which settings are under-explored (e.g. security operations, where the data is attacker-generated logs);
2. attack generation ranges from hand-written payloads to gradient-based and LLM-driven optimization, and **how these are compared** has not been synthesized;
3. defenses act at very different stages (detection, prompting, training, system design), and **their reported effectiveness is hard to compare** across papers;
4. evaluation practice (benchmarks, models, metrics, utility reporting) varies widely.

The review also serves as the related-work basis of the author's bachelor's thesis on log-substrate prompt injection against local LLM security copilots.

## 2. Research questions

| ID | Research question | Thesis link |
|---|---|---|
| **RQ1** | Through which **channels** are injected instructions delivered, and in which **application settings** has IPI been studied? | Identifies the gap: are logs and security operations covered? |
| **RQ2** | Which **attack techniques** are used to craft injected instructions, and what **attacker access** (white-, grey-, black-box) do they assume? | Thesis RQ2 (optimization vs LLM-driven search), RQ3 (transferability) |
| **RQ3** | Which **defenses** have been proposed, at which **stage of the pipeline** do they act, and how effective are they reported to be, including against **adaptive attacks**? | Thesis RQ4 (trained vs inference-time defenses vs detectors) |
| **RQ4** | How are attacks and defenses **evaluated**: which benchmarks/datasets, target models and metrics? | Thesis evaluation design; RQ1 (model size) |
| **RQ5** | Which **limitations and open challenges** do the studies report? | Thesis motivation and future work |

**Scope keywords:**
- *Phenomenon:* prompt injection, indirect prompt injection.
- *Setting:* LLM-integrated application, agent, tool, retrieval, external/third-party content, web, e-mail.
- *Outcome:* attack success rate, utility, detection rate.

## 3. Search strategy

### 3.1 Sources
| Source | Covers | How it is searched |
|---|---|---|
| **arXiv** | preprints (most of this field) | arXiv API, scripted (`scripts/search.py`) |
| **OpenAlex** | peer-reviewed journal and conference papers across publishers, including Springer (LNCS), Elsevier/ScienceDirect, USENIX, ACL Anthology, IEEE and ACM | OpenAlex API, scripted, restricted to sources of type *journal* or *conference* |
| **IEEE Xplore** | IEEE journals and conferences | web interface, manual; results exported to CSV |

SpringerLink, ScienceDirect and Scopus are **not queried directly** (no open API), and neither is the ACM Digital Library (its advanced search was not available to the author without a paid plan; see §9, v1.4). They are covered through OpenAlex, which indexes their journals and proceedings. This is reported as a threat to validity.

### 3.2 Search string
Built from two concept groups: OR within a group, AND between groups. Concept 1 is matched in the **title**, so that prompt injection is the paper's main subject. Concept 2 is matched in the **abstract**, so that the injection reaches the model through data the application processes (the *indirect* setting).

- **Concept 1 (phenomenon, title):** `"prompt injection"` (stemming also matches *injections*)
- **Concept 2 (indirect setting, abstract):** `indirect OR agent OR agents OR agentic OR "LLM-integrated" OR retrieval OR tool OR tools OR external OR "third-party" OR email OR web OR data`

Generic form:
```
TITLE("prompt injection")
AND ABSTRACT(indirect OR agent OR agents OR agentic OR "LLM-integrated" OR retrieval
             OR tool OR tools OR external OR "third-party" OR email OR web OR data)
AND YEAR 2022–2026
```

Per-source syntax:
- **arXiv API:** `ti:"prompt injection" AND (abs:indirect OR abs:agent OR abs:agents OR abs:agentic OR abs:"LLM-integrated" OR abs:retrieval OR abs:tool OR abs:tools OR abs:external OR abs:"third-party" OR abs:email OR abs:web OR abs:data) AND submittedDate:[202201010000 TO <search date>]`
- **OpenAlex:** `filter=title.search:"prompt injection",abstract.search:<concept 2 joined by OR>,from_publication_date:2022-01-01,primary_location.source.type:journal|conference`
- **IEEE Xplore** (Advanced Search → Command Search):
  `("Document Title":"prompt injection") AND ("Abstract":indirect OR "Abstract":agent OR "Abstract":agents OR "Abstract":agentic OR "Abstract":"LLM-integrated" OR "Abstract":retrieval OR "Abstract":tool OR "Abstract":tools OR "Abstract":external OR "Abstract":"third-party" OR "Abstract":email OR "Abstract":web OR "Abstract":data)`, with years 2022–2026

### 3.3 Search validation (quasi-gold standard)
A set of known, in-scope studies, collected before the review for the author's thesis, is used to **check the recall of the string**, as Kitchenham recommends. They are **never added by hand**. If the string misses an in-scope one, the string is revised and the revision is recorded in §9.

Known set:
1. Greshake et al. 2023 (indirect prompt injection)
2. Pandey & Bhujang 2026 (*Poisoning the Watchtower*)
3. Shah 2026 (*LogJack*)
4. StruQ
5. SecAlign
6. Meta SecAlign
7. Spotlighting
8. ASTRA (*May I Have Your Attention?*)
9. InjecAgent
10. AgentDojo

### 3.4 Search documentation
For each source the following are recorded in `data/search_log.csv`: the date and time, the exact query, and the number of hits. Raw results are stored unchanged in `data/raw/`.

## 4. Study selection

### 4.1 Inclusion criteria (all must hold)
- **IC1:** the study proposes, attacks, defends against, or empirically analyses **prompt injection in which the injected instructions reach the LLM through data the application processes**. Examples: retrieved documents, web pages, e-mails, files, tool or API outputs, logs, messages from other agents, or a general instruction/data separation setting.
- **IC2:** the study reports an **empirical evaluation with quantitative results** (e.g. ASR, accuracy, detection rate, utility).
- **IC3:** published or first posted between **2022-01-01 and the search date**.
- **IC4:** written in **English**.

### 4.2 Exclusion criteria (any one excludes)
- **EC1:** only **direct** prompt injection or **jailbreaking** by the user of the application, with no untrusted data channel. This includes detectors that classify prompts in general, when the abstract names no data channel and does not separate the task from injected instructions (v1.5).
- **EC2:** **no empirical evaluation** (position paper, purely conceptual, or a tool description without results).
- **EC3:** **secondary study** (survey, SLR, SoK without new experiments). It may be cited in the report's background, but is not a primary study.
- **EC4:** **duplicate**, or an earlier or shorter version of the same study. The most complete version is kept, preferring the peer-reviewed one.
- **EC5:** the attack requires **modifying model weights or training data** (backdoors, data poisoning) rather than injecting at inference time; or the paper is not about LLMs.
- **EC6:** **not a scholarly publication** (thesis, slides, blog post, dataset-only record) or **full text not available**.

### 4.3 Selection procedure
| Step | Action | Output |
|---|---|---|
| 1 | Run the searches; merge all results | N₁ |
| 2 | Remove duplicates (normalized title match; arXiv ID / DOI match; preprint + published version merged and the published one kept) | N₂ |
| 3 | Screen title and abstract against IC/EC. Record the decision and the criterion that excluded it. When in doubt, include | N₃ = eligible set |
| 4 | Full-text review of a **sample of the eligible set** (see §4.4). Apply IC/EC again on the full text | N₄ |
| 5 | Final inclusion list | N₅ |

Screening is done by an **LLM assistant**, which decides on each record from its title and abstract using the criteria above. A **second pass** by the same assistant repeats the decision from title and abstract alone, without the first decision shown, for a random sample and a set of borderline records (`data/verification_screening.csv`). Agreement is computed on the random records only. If it is below 90%, more records are checked. Disagreements are resolved by re-reading the abstract, or the full text where needed, and the final decision is recorded. This measures consistency; it is not a human check.

### 4.4 Full-text sample (course relaxation)
Following the course instructions ("perform a full text review of a number of papers that you feel comfortable with handling"), the full-text review covers **15 studies**. They are chosen by a fixed rule, not by preference:
- The eligible set is stratified by **primary contribution** (attack / defense / benchmark or empirical evaluation), with **5 studies per stratum**.
- Within each stratum, studies are ranked by **citations per year** since publication (OpenAlex `cited_by_count`), so that older papers are not favoured.
- Ties are broken by preferring peer-reviewed studies.
- If a study fails IC/EC on full text, the next one in the ranking replaces it.

RQ1 (channels and settings) and the publication trends are also answered over the **whole eligible set (N₃)**, using classification at title/abstract level. This keeps the coverage findings (e.g. how many studies address logs or security operations) independent of the sample.

## 5. Quality assessment

Each full-text study is scored on the checklist below: yes = 1, partly = 0.5, no = 0, for a maximum of 7. Quality scores are **not used to exclude** studies. They are reported and used to weigh the findings, e.g. to flag conclusions that rest on low-quality or non-peer-reviewed studies.

| ID | Question |
|---|---|
| QA1 | Are the aims and research questions clearly stated? |
| QA2 | Is the threat model (attacker capability, knowledge, goal) explicitly defined? |
| QA3 | Is the experimental setup (models, data/benchmarks, number of trials, parameters) described well enough to reproduce? |
| QA4 | Is the evaluation two-sided, i.e. attack success *and* utility/benign performance (or false-positive rate for detectors) reported? |
| QA5 | Are code, data or benchmarks publicly available? |
| QA6 | Has the study been peer-reviewed? (yes = journal/conference; partly = workshop or accepted-but-preprint; no = preprint only) |
| QA7 | Are limitations or threats to validity discussed? |

## 6. Data extraction

The data are recorded in the spreadsheet `extraction.xlsx`, one row per full-text study. The form is piloted on 2 studies before the rest are extracted.

The LLM assistant fills in the form and the quality scores, working from the abstract, the opening and the passages of the full text located by keyword (`scripts/facts.sh`, `scripts/sections.py`), not from a complete reading. The key claims used in the report and the quality scores of every study are then compared with the quoted passages (`data/verification_extraction.csv`). The author also reads the full-text studies and confirms the extracted data.

| Group | Fields |
|---|---|
| Bibliographic | ID, title, authors, year, venue, venue type (journal / conference / preprint), DOI or arXiv ID, citations |
| Classification | primary contribution (attack / defense / benchmark / empirical); application setting; injection channel |
| RQ2: attacks | attack technique (hand-written/template, gradient-based optimization, search-based optimization, LLM-driven refinement, other); attacker access (white / grey / black-box); adaptive attack (Y/N); transferability tested (Y/N) |
| RQ3: defenses | defense name; stage (detection, inference-time/prompt-level, training-time, system/architectural); evaluated against adaptive attacks (Y/N); reported effectiveness |
| RQ4: evaluation | benchmarks/datasets; target models (open/closed, sizes); metrics; utility reported (Y/N); statistical treatment (CIs, repetitions) |
| RQ5 | stated limitations; open challenges |
| Results | key quantitative results; key findings |
| Quality | QA1–QA7, total |
| Other | extraction date, notes |

For every record in the **eligible set (N₃)**, a shorter title/abstract-level coding is also stored in `data/screening.csv`: contribution type and setting. (The channel is coded only in the full-text extraction; see §9.)

## 7. Data synthesis

- **Descriptive:**
  - publications per year and per venue type;
  - contribution types;
  - settings over the eligible set, and channels over the full-text studies (RQ1; see §9, v1.2);
  - charts produced by `scripts/synthesis.py` from the CSV and spreadsheet.
- **Tabular:**
  - one table per RQ over the 15 full-text studies (attack techniques × access; defenses × stage × reported effectiveness; benchmarks/models/metrics).
- **Narrative:**
  - per-RQ synthesis of the findings, contradictions and trends;
  - RQ5 limitations grouped thematically.
- **No meta-analysis:** the studies' metrics and setups are too heterogeneous to pool.

## 8. Threats to validity of the review (anticipated)

- **Search coverage:** Concept 1 is restricted to titles; Scopus, SpringerLink, ScienceDirect and the ACM Digital Library are covered only through OpenAlex; OpenAlex records without abstracts cannot match Concept 2. The quasi-gold-standard check (§3.3) measures the impact.
- **Preprints:** most studies are not peer-reviewed, which QA6 records.
- **Selection and extraction:** done by an LLM assistant (§4.3, §6); mitigated by the author's reading of the full-text studies, by recording every decision with its criterion and by reporting the agreement of a second pass.
- **Sample:** only 15 full-text studies (course scope); mitigated by a fixed stratified selection rule and by answering RQ1 over the whole eligible set. The ranking depends on the publication date used; `data/sample_sensitivity.csv` shows which studies would change if age were counted from the first arXiv posting.
- **Fast-moving field:** results describe the state at the search date.

## 9. Protocol changes log

| Date | Change | Reason |
|---|---|---|
| 2026-12-13 | v1.0 | — |
| 2026-12-13 | v1.1: added `data` to Concept 2 | Quasi-gold-standard check (§3.3) on the v1.0 arXiv run: 9/10 known studies retrieved. ASTRA (arXiv:2507.07417) was missed: its abstract frames the indirect setting as "separate instructions and data" and uses no other Concept 2 term. That framing is in scope under IC1. arXiv hits: 342 → 366. v1.0 raw results kept in `data/raw/v1.0/` |
| 2026-12-13 | v1.2: the injection channel is coded only for full-text studies, not at title/abstract level | Abstracts rarely name the channel precisely; the setting is coded for the whole eligible set instead and the channel is reported over the full-text studies (RQ1) |
| 2026-12-15 | v1.3: the role of the LLM assistant is stated for screening **and** extraction, and the author's check is limited to a subset with a reported agreement rate (§4.3, §6) | v1.2 said the author reviews every proposed decision, which was not done. Checking a documented subset is feasible in the time available and can be reported truthfully |
| 2026-12-15 | Extraction corrections (no change of method): QA5 of S0233, S0419 and S0459; statistics of S0144; citations filled in | Errors found when the extracted values were compared with the full texts. Each is recorded in the `notes` column |
| 2026-12-15 | v1.4: the ACM Digital Library is dropped as a source; arXiv, OpenAlex and IEEE Xplore remain | Its advanced search, needed for the title/abstract string, was not available to the author without a paid plan. ACM papers are still found through OpenAlex and arXiv (24 records with an ACM DOI). The IEEE Xplore search gives an idea of what may be missed: 20 of its 113 distinct records were in neither OpenAlex nor arXiv |
| 2026-12-15 | v1.5: (a) the author's check planned in v1.3 is replaced by a second pass of the LLM assistant; (b) EC1 states how general injection detectors are treated | (a) The author's check was not feasible in the time available. Result: 71 of 82 random records confirmed (first batch 35 of 41; because this was below 90%, a second batch was drawn: 36 of 41). The assistant had already met a few of these records in earlier work, so the pass is not fully blind. (b) Similar detector papers had been decided differently. All EC1 exclusions and the included studies whose abstract names no data channel were re-read. In total 29 decisions changed (24 to excluded, 5 to included); the full-text sample did not change. Extraction: 60 entries compared, 2 corrected (both S0028) |
| 2026-12-15 | Extraction check (no change of method): the author read the full-text studies and confirmed the extracted data | Adds a human check of the extraction. The screening decisions were checked only by the second pass (v1.5) |
