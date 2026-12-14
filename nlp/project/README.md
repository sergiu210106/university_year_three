# Romanian POS Tagger with Hidden Markov Models

Part-of-speech tagger for **Romanian** based on a second-order Hidden Markov Model, following TnT (Brants, 2000) and the HMM framework of Rabiner (1989).

## Dataset

**Romanian Reference Treebank (UD_Romanian-RRT)** – manually annotated Romanian sentences, part of Universal Dependencies.
Download: https://github.com/UniversalDependencies/UD_Romanian-RRT

- **Size:** 9,524 sentences, 218,464 tokens (punctuation ~13%)
- **Genres:** literature, law, medical, news, academic, science, Wikipedia, translated FrameNet sentences
- **Format:** CoNLL-U, one token per line with form, lemma, UPOS, XPOS and morphological features
- **Tags:** 16 UPOS tags observed (NOUN, VERB, ADJ, ADP, ...)
- **Ambiguity:** the same word can have different tags depending on context (e.g. *mare*: adjective or noun)
- **Morphology:** rich inflection (one verb lemma can have 20+ forms), which motivates suffix analysis and lemmatization
- **Used here:** form, lemma and tag columns; official train/dev/test split; diacritics normalized to comma-below (`ș`, `ț`)

## Methods

- Hidden Markov Model (second order, trigram tags)
- Maximum likelihood estimation from tagged corpus
- Linear interpolation with deleted interpolation
- Suffix analysis for unknown words (successive abstraction)
- Capitalization feature
- Viterbi decoding (log-space, optional beam search)
- Baum-Welch re-estimation (optional, unlabeled text)
- Lemmatization (lexicon lookup + suffix rules)

## Evaluation

- Accuracy: overall, known words, unknown words
- Baselines: most-frequent-tag, bigram HMM
- Lemma accuracy

## Comparison with State of the Art

Reference results from the TnT paper (Brants, 2000), which this project follows. Accuracy in %, 10 runs, 90% train / 10% test.

| System | Corpus | Known words | Unknown words | Overall |
|--------|--------|-------------|---------------|---------|
| TnT (trigram HMM) | Penn Treebank (English), 2.9% unknown | 97.0 | 85.5 | 96.7 |
| TnT (trigram HMM) | NEGRA (German), 11.9% unknown | 97.7 | 89.0 | 96.7 |
| **This project (HMM + suffix analysis)** | UD_Romanian-RRT | _TBD_ | _TBD_ | _TBD_ |

- TnT is a simple and fast model (30,000-60,000 tokens/second in the original paper).
- Accuracy on unknown words is clearly lower than on known words, which is why suffix analysis matters.
- Numbers are for English and German; Romanian results depend on the corpus and tagset and are not directly comparable.
