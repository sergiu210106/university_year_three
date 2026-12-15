#!/usr/bin/env bash
# Send one prompt of the R1 sequence to Claude Code (claude -p) and log it.
#
#   tools/ask.sh 01-translate
#
# The prompt is prompts/src/<name>.txt. A line "@include <path>" (path relative to labs/8)
# is replaced by that file, fenced, so the model sees the sources inline.
# The first prompt starts a new session; later prompts resume it (prompts/session.id).
# The model works in genai/. Write/Edit are pre-approved; Read/Glob/Grep are not, so reads
# outside genai/ are denied (it cannot see the tests, the plan or the bison version). No shell,
# so it cannot compile or test its code: validation is done by us.
# Output: prompts/<name>.md (prompt as sent + full reply + metadata), prompts/raw/<name>.json.
set -euo pipefail

LAB=$(cd "$(dirname "$0")/.." && pwd)
NAME=${1:?usage: tools/ask.sh <prompt-name>}
SRC="$LAB/prompts/src/$NAME.txt"
[ -f "$SRC" ] || { echo "no prompt $SRC" >&2; exit 1; }
mkdir -p "$LAB/prompts/raw"

PROMPT=$(
  while IFS= read -r line || [ -n "$line" ]; do
    if [[ $line == @include\ * ]]; then
      path=${line#@include }
      printf '===== FILE: %s =====\n' "$path"
      cat "$LAB/$path"
      printf '===== END FILE: %s =====\n' "$path"
    else
      printf '%s\n' "$line"
    fi
  done < "$SRC"
)

RESUME=()
if [ -f "$LAB/prompts/session.id" ]; then
  RESUME=(--resume "$(cat "$LAB/prompts/session.id")")
fi

# LOG_ONLY=1 rewrites prompts/<name>.md from an existing raw reply without sending again
STATUS=0
if [ "${LOG_ONLY:-0}" != 1 ]; then
  cd "$LAB/genai"
  claude -p "$PROMPT" "${RESUME[@]}" \
    --output-format json \
    --permission-mode acceptEdits \
    --allowedTools Write Edit \
    --disallowedTools Bash WebFetch WebSearch Agent \
    < /dev/null > "$LAB/prompts/raw/$NAME.json" || STATUS=$?
fi

RAW="$LAB/prompts/raw/$NAME.json"
python3 - "$RAW" "$LAB/prompts/session.id" <<'EOF'
import json, sys
data = json.load(open(sys.argv[1]))
open(sys.argv[2], "w").write(data["session_id"] + "\n")
EOF

# When the prompt was sent: the raw reply is written when the run ends, duration_ms after the
# start. (The current time would be wrong with LOG_ONLY=1.)
sent_time() {
  python3 - "$RAW" <<'EOF'
import datetime, json, os, sys
start = os.path.getmtime(sys.argv[1]) - json.load(open(sys.argv[1])).get("duration_ms", 0) / 1000
print(datetime.datetime.fromtimestamp(start).astimezone().isoformat(timespec="seconds"))
EOF
}

{
  echo "# Prompt $NAME"
  echo
  echo "Sent with \`claude -p\` ($(claude --version)), $(sent_time)."
  echo "Session: \`$(cat "$LAB/prompts/session.id")\`"
  python3 - "$RAW" <<'EOF'
import json, sys
d = json.load(open(sys.argv[1]))
models = ", ".join(d.get("modelUsage", {}).keys()) or "unknown"
print(f"Model: {models}; turns: {d.get('num_turns')}; "
      f"duration: {d.get('duration_ms', 0) / 1000:.0f} s; session cost so far: ${d.get('total_cost_usd', 0):.2f}")
if d.get("is_error"):
    print()
    print("**The run ended with an error (see the reply); the files in genai/ may be partly edited.**")
EOF
  echo
  echo "## Prompt (as sent; included files shown by name)"
  echo
  echo '````text'
  cat "$SRC"
  echo '````'
  echo
  echo "## Reply"
  echo
  python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["result"])' "$RAW"
} > "$LAB/prompts/$NAME.md"

echo "logged prompts/$NAME.md"
exit "$STATUS"
