#!/usr/bin/env bash
# Differential test: run the oracle (Lab 7 Python) and the C implementations on programs
# and compare stdout, exit code, PIF.txt and ST.txt.
#
#   tools/compare.sh [-p] [-i genai,yacc] program...
#     -p   pass --productions-only
#     -i   implementations to compare with the oracle (default: those that are built)
#
# Prints one line per program (OK / DIFF <impl>: <what>) and exits 1 if anything differed.
# Each run happens in its own empty directory, so the printed "out/PIF.txt" paths agree.
set -uo pipefail

LAB=$(cd "$(dirname "$0")/.." && pwd)
FLAGS=()
IMPLS=""
while getopts "pi:" opt; do
  case $opt in
    p) FLAGS+=(--productions-only) ;;
    i) IMPLS=${OPTARG//,/ } ;;
    *) exit 2 ;;
  esac
done
shift $((OPTIND - 1))
[ $# -gt 0 ] || { echo "usage: tools/compare.sh [-p] [-i impls] program..." >&2; exit 2; }

if [ -z "$IMPLS" ]; then
  for impl in genai yacc; do [ -x "$LAB/$impl/minidsl" ] && IMPLS+="$impl "; done
fi

command_for() {
  case $1 in
    oracle) echo "python3 $LAB/tools/oracle.py" ;;
    *) echo "$LAB/$1/minidsl" ;;
  esac
}

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

run() {  # impl program
  local dir="$WORK/$1"
  rm -rf "$dir"; mkdir -p "$dir"
  ( cd "$dir" && $(command_for "$1") "$2" --out out --grammars "$LAB/grammars" "${FLAGS[@]}" \
      > stdout 2> stderr; echo $? > status )
}

failed=0
for program in "$@"; do
  path=$(realpath "$program")
  run oracle "$path"
  line="OK"
  for impl in $IMPLS; do
    run "$impl" "$path"
    for f in status stdout stderr out/PIF.txt out/ST.txt; do
      a="$WORK/oracle/$f" b="$WORK/$impl/$f"
      if [ -e "$a" ] || [ -e "$b" ]; then
        if ! cmp -s "$a" "$b"; then
          [ "$line" = OK ] && line="DIFF"
          line+=" $impl:$f"
        fi
      fi
    done
  done
  if [ "$line" = OK ]; then
    printf 'OK     %s\n' "$program"
  else
    printf 'DIFF   %s %s\n' "$program" "${line#DIFF }"
    failed=1
  fi
done
exit $failed
