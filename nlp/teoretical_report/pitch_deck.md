# Presentation Plan: Hidden Markov Models in NLP

Speaker guide for the Canva deck "Hidden Markov Models in NLP" (15 slides).
Whoever added a slide presents it; the speaker notes on each slide say who.

- **Petru:** slides 1–6 and 10–11
- **Sergiu:** slides 7–9 and 12–15
- **Target length:** about 15 minutes, plus questions. Times below are a guide; cut the "if short on time" lines first.

## The story in one sentence

HMMs give a simple probabilistic model of tag sequences. Viterbi decodes it efficiently, TnT's details make it a strong POS tagger, it should be trained by counting rather than by EM, and it is still a competitive baseline next to neural taggers.

## Flow and hand-offs

| # | Slide | Speaker | Time |
|---|---|---|---|
| 1 | Title | Petru | 0:30 |
| 2 | A brief history | Petru | 1:00 |
| 3 | Applications in NLP | Petru | 1:00 |
| 4 | Hidden states and observation sequences | Petru | 1:00 |
| 5 | Visual HMM representation | Petru | 1:00 |
| 6 | Calculating the sequence probability | Petru | 1:00 |
| | **Hand-off to Sergiu** | | |
| 7 | The three basic HMM problems | Sergiu | 1:15 |
| 8 | Viterbi step by step | Sergiu | 1:45 |
| 9 | Viterbi in practice | Sergiu | 1:00 |
| | **Hand-off to Petru** | | |
| 10 | More context and morphological information | Petru | 1:15 |
| 11 | Smoothing through linear interpolation | Petru | 1:15 |
| | **Hand-off to Sergiu** | | |
| 12 | TnT: the full tagger and its results | Sergiu | 1:15 |
| 13 | Counting vs Baum–Welch | Sergiu | 1:15 |
| 14 | HMM vs neural taggers | Sergiu | 1:00 |
| 15 | Conclusion | Sergiu | 0:45 |

There are three hand-offs. Use one bridging sentence each time (given below) so the switch sounds planned.

---

## Slide by slide

### 1. Title (Petru)
- Introduce both speakers and the topic: HMMs, applied to part-of-speech tagging.
- Say the plan: what an HMM is, how we decode it, how to make it a good tagger, and how it compares today.

### 2. A brief history (Petru)
- Baum and colleagues: mathematical foundations, late 1960s–early 1970s.
- Jelinek (IBM) and Baker (CMU): speech recognition in the 1970s.
- Rabiner's 1989 tutorial made HMMs standard; NLP adopted them for word sequences.

### 3. Applications in NLP (Petru)
- POS tagging: words are observed, tags are hidden.
- Point at the diagram: *The/DT cat/NN chases/VBZ mice/NNS*.
- Mention other uses: named entity recognition (Nymble) and language modelling for speech.

### 4. Hidden states and observation sequences (Petru)
- Coin example: we see heads/tails, not which coin produced them.
- Map it back: coin = tag (hidden), outcome = word (observed).

### 5. Visual HMM representation (Petru)
- Three kinds of parameters: initial P(DT), transitions P(NN | DT), emissions P(dog | DT→NN).
- These are Rabiner's λ = (A, B, π).

### 6. Calculating the sequence probability (Petru)
- Multiply initial × emission × transition along the path: P = 0.056448.
- Key point: this scores **one** tag sequence. A tagger has to find the **best** one among all of them.

**Hand-off (Petru):** "That's the probability of one tagging. Sergiu will show how we find the best one without trying every possibility."

### 7. The three basic HMM problems (Sergiu)
- Rabiner's three questions: evaluation (Forward), decoding (Viterbi), learning (Baum–Welch).
- Decoding **is** POS tagging. Learning without tags comes back later with Merialdo.
- Why dynamic programming: brute force for 5 states and 100 words is about 10⁷² operations; Forward needs about 3,000.

### 8. Viterbi step by step (Sergiu)
- Walk the trellis left to right on "The young scientist".
- *The*: only DET can emit it, so V₁(DET) = 0.40 · 0.80 = 0.32.
- *young*: ADJ gets 0.0672, NOUN gets 0.0176.
- *scientist*: compare 0.0672 · 0.75 (from ADJ) with 0.0176 · 0.40 (from NOUN). ADJ wins, giving 0.04284.
- Follow the backpointers: DET → ADJ → NOUN.
- Stress the idea: keep only the best path into each state.

### 9. Viterbi in practice (Sergiu)
- Cost: O(T·N²) for a bigram model. A trigram model treats tag pairs as states, so O(T·N³). With 17 UPOS tags this is still cheap.
- Underflow: multiplying many small probabilities hits zero in floating point, so we work with log-probabilities (sums instead of products).
- *If short on time:* skip the Merialdo line in the footer.

**Hand-off (Sergiu):** "So decoding is solved. Petru will now show how to make the model itself better for tagging."

### 10. More context and morphological information (Petru)
- Trigram transitions: more context, but more parameters to estimate, so more data is needed.
- Suffix analysis for unknown words: *-able* → adjective. It is statistical evidence, not a rule.

### 11. Smoothing through linear interpolation (Petru)
- Mix unigram, bigram and trigram estimates with weights λ₁ + λ₂ + λ₃ = 1.
- Walk through the numerical example: P = 0.46.
- Deleted interpolation picks the λs from the data instead of by hand.

**Hand-off (Petru):** "These are exactly the ideas in TnT. Sergiu will show how well they work together."

### 12. TnT: the full tagger and its results (Sergiu)
- Brants' point: the basic HMM equations leave decisions open, and getting those details right is what makes it good.
- List the five components on the left quickly; we already covered three of them.
- Results on WSJ: 97.0% known words, 85.5% unknown, 96.7% overall, which matches Maximum Entropy (96.6%).
- Takeaway: **unknown words are the bottleneck.**

### 13. Counting vs Baum–Welch (Sergiu)
- The question: can we train on untagged text, which is cheap, instead of tagged text?
- Read the chart top to bottom:
  - All tagged data: EM only makes it worse (97.0 → 95.2).
  - 100 tagged sentences: EM helps for about three iterations, then it starts to hurt.
  - No tagged data: EM helps but stays below even 100 tagged sentences.
- Why: EM maximises the probability of the words, not tagging accuracy.
- Caveat: his dictionary already contained the test words, so his numbers are optimistic.
- So we train by counting.

### 14. HMM vs neural taggers (Sergiu)
- On 22 languages, TnT is the best of the non-neural baselines (94.61%).
- Neural taggers win (96.1–96.5%), but the gain comes from character inputs, i.e. rare and unknown words. That is the same weakness TnT patches with suffixes.
- TnT is better with little data and more robust when many training labels are wrong.
- Point out the axis starts at 90% so nobody misreads the gaps.

### 15. Conclusion (Sergiu)
- One line per paper: Rabiner = what an HMM is, Brants = how to build a strong tagger, Merialdo = how to train it, Plank = where it stands today.
- Close: HMMs are interpretable, fast and still a strong baseline, especially with little data.
- Thank the audience and invite questions.

---

## Likely questions and who answers

| Question | Answer | Who |
|---|---|---|
| Why an HMM and not a neural tagger? | Interpretable, trains in seconds, no GPU, and competitive on small data (Plank et al.). | Sergiu |
| Why not train with Baum–Welch, since it needs no labels? | Merialdo: with enough tagged data it lowers accuracy. EM optimises the likelihood of the words, not accuracy. | Sergiu |
| What does Viterbi give that picking the best tag per word doesn't? | The best whole sequence versus the best individual tags. In practice the difference is tiny (Merialdo: at most 16 errors in 45,583 words). | Sergiu |
| Why log-space? | Products of many small probabilities underflow; logs turn them into sums. | Sergiu |
| How are unknown words handled? | TnT's suffix model: P(tag \| last letters), learned from rare words and smoothed from short to long suffixes, plus capitalisation. | Petru |
| Why does the trigram model need smoothing? | Most tag trigrams are rare or unseen; one zero makes the whole sentence probability zero. | Petru |
| How are the λs chosen? | Deleted interpolation: leave each trigram out (the −1 trick) and see which estimate predicts it best. | Petru |
| What accuracy should we expect? | About 96–97% on news text (WSJ), low 90s on UD English web text (TnT got 92.66%). | Sergiu |

## Checklist before presenting

- [ ] Run through once together and time it; trim the "if short on time" parts if over.
- [ ] Each speaker rehearses their hand-off sentence.
- [ ] Open the deck in Canva presenter view so the speaker notes are visible.
- [ ] Decide whether to restyle slides 7–9 and 12–15 to match Petru's background and font.
- [ ] Agree who answers which kind of question (table above).
