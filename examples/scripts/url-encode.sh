#!/usr/bin/env bash
# Example KPop extension: percent-encode text from $KPOP_TEXT
set -euo pipefail

SELECTED_TEXT="${1:-${KPOP_TEXT:-}}"
if [[ -z "$SELECTED_TEXT" ]]; then
  exit 0
fi

python3 -c 'import sys, urllib.parse; print(urllib.parse.quote(sys.argv[1], safe=""))' "$SELECTED_TEXT"
