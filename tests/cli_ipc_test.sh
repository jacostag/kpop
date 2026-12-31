#!/usr/bin/env bash
set -euo pipefail

KPOP_BIN="${1:?Usage: cli_ipc_test.sh <path-to-kpop>}"
export QT_QPA_PLATFORM=offscreen
export QT_QUICK_BACKEND=software

TMP_DIR=$(mktemp -d)
PID=""
cleanup() {
  if [[ -n "${PID}" ]] && kill -0 "${PID}" 2>/dev/null; then
    kill "${PID}" 2>/dev/null || true
    wait "${PID}" 2>/dev/null || true
  fi
  rm -rf "${TMP_DIR}"
}
trap cleanup EXIT

export XDG_CONFIG_HOME="${TMP_DIR}"

expect_exit_1() {
  set +e
  "${KPOP_BIN}" "$@" >/dev/null 2>&1
  local rc=$?
  set -e
  if [[ "${rc}" -ne 1 ]]; then
    echo "Expected exit 1 for 'kpop $*', got ${rc}" >&2
    exit 1
  fi
}

# Fail-fast checks when daemon is not running or required arguments are missing
expect_exit_1 --toggle
expect_exit_1 --run
expect_exit_1 --trigger-text
expect_exit_1 --run-text foo

"${KPOP_BIN}" &
PID=$!

ready=false
for _ in $(seq 1 30); do
  if "${KPOP_BIN}" --toggle >/dev/null 2>&1; then
    ready=true
    break
  fi
  sleep 0.1
done
if [[ "${ready}" != "true" ]]; then
  echo "Timed out waiting for kpop D-Bus daemon" >&2
  exit 1
fi

"${KPOP_BIN}" --trigger-text "hello"
"${KPOP_BIN}" --dismiss
"${KPOP_BIN}" --disable
"${KPOP_BIN}" --enable
"${KPOP_BIN}" --reload
"${KPOP_BIN}" --run-text tx-count "hello world"
"${KPOP_BIN}" --quit

wait "${PID}"
rc=$?
PID=""
if [[ "${rc}" -ne 0 ]]; then
  echo "kpop daemon exited with status ${rc} after --quit" >&2
  exit 1
fi

echo "kpop cli-ipc-test PASSED"
