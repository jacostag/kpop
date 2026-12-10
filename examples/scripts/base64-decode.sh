#!/usr/bin/env bash
# Example KPop extension: decode Base64 text from $KPOP_TEXT
set -euo pipefail

SELECTED_TEXT="${1:-${KPOP_TEXT:-}}"
if [[ -z "$SELECTED_TEXT" ]]; then
  exit 0
fi

printf '%s' "$SELECTED_TEXT" | base64 -d
