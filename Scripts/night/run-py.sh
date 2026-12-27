#!/usr/bin/env bash
# Runs one editor Python script from Scripts/night without a window.
# Usage: bash Scripts/night/run-py.sh build_map.py
# Prints only what the script logs with the [night] prefix, plus errors.

source "$(dirname "${BASH_SOURCE[0]}")/../common.sh"

SCRIPT="$PROJECT_DIR/Scripts/${PY_DIR:-night}/$1"
LOG="$PROJECT_DIR/Saved/Automation/py-$(basename "$1" .py).log"
mkdir -p "$(dirname "$LOG")"
require_exe "$EDITOR_CMD" || exit 1

MSYS2_ARG_CONV_EXCL="*" timeout 900 "$EDITOR_CMD" "$(winpath "$UPROJECT")" -run=pythonscript -script="$(cygpath -m "$SCRIPT")" \
  -unattended -nosplash -nopause -nullrhi -culture=en -abslog="$(winpath "$LOG")" >/dev/null 2>&1

grep -E '\[night\]|LogPython: Error|Error: ' "$LOG" | grep -vE 'Callstack|LogInit: Display|Error: *$' | sed 's/^\[[^]]*\]\[[^]]*\]//' | cut -c1-600 | head -${LINES_MAX:-120}

if grep -q '\[night\] DONE' "$LOG"; then echo "OK: $1"; exit 0; fi
echo "FAIL: $1 did not reach DONE (log: $LOG)"
exit 1
