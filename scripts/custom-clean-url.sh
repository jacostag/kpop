#!/usr/bin/env bash
# Custom KPop extension: Strip Tracking Params
# Output behavior: copy
set -euo pipefail

SELECTED_TEXT="${1:-${KPOP_TEXT:-}}"
if [[ -z "$SELECTED_TEXT" ]]; then
  exit 0
fi

python3 -c 'import sys, urllib.parse as u; p=u.urlsplit(sys.argv[1]); q=[(k,v) for k,v in u.parse_qsl(p.query) if not k.startswith(("utm_","fbclid","gclid"))]; print(u.urlunsplit((p.scheme,p.netloc,p.path,u.urlencode(q),p.fragment)))' "$SELECTED_TEXT"
