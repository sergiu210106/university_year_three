#!/usr/bin/env bash
# Grammar-file handling: run the oracle and genai on inputs/lab2.txt with each grammar
# directory in tests/grammars/ (broken, non-LL(1), missing files, a different language)
# and compare stdout and exit code. Prints OK/DIFF per case.
set -uo pipefail
LAB=$(cd "$(dirname "$0")/.." && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
failed=0
for dir in "$LAB"/tests/grammars/*/; do
  name=$(basename "$dir")
  for impl in oracle genai; do
    mkdir -p "$WORK/$impl" && cd "$WORK/$impl" && rm -rf out
    if [ $impl = oracle ]; then cmd=(python3 "$LAB/tools/oracle.py"); else cmd=("$LAB/genai/minidsl"); fi
    "${cmd[@]}" "$LAB/inputs/lab2.txt" --out out --grammars "$dir" > stdout 2> stderr
    echo $? > status
  done
  if cmp -s "$WORK/oracle/stdout" "$WORK/genai/stdout" && cmp -s "$WORK/oracle/status" "$WORK/genai/status"; then
    printf 'OK     %-14s %s\n' "$name" "$(tail -1 "$WORK/oracle/stdout" | sed "s|$LAB/||g" | cut -c1-70)"
  else
    printf 'DIFF   %s\n' "$name"
    failed=1
  fi
done
exit $failed
