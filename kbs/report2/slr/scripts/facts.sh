#!/bin/sh
# Print the abstract and keyword-in-context lines that the extraction form needs.
# Usage: sh scripts/facts.sh S0046
f=data/fulltext/$1.txt
echo "=== HEAD"; sed -n '1,45p' "$f" | tr '\n' ' ' | cut -c1-2600; echo
for k in 'github\.com|zenodo|open science|artifacts?\b|publicly available|release (our|the|code)' 'threat model' 'white-box|black-box|gray-box|grey-box' 'adaptive' 'transfer' 'Llama|Mistral|Qwen|Vicuna|GPT-4|GPT-3\.5|Claude|Gemini' 'utility' 'limitation' 'confidence interval|standard deviation|std|repeat|seeds?\b'; do
  echo "=== $k"; grep -a -n -i -E "$k" "$f" | grep -v -i 'arxiv preprint\|In Proceedings\|\[[0-9]*\] ' | head -8 | cut -c1-220
done
