#!/usr/bin/env bash
# Validates the excursion's content (collision, montage slots, bodies) without
# a window and without saving anything. Usage: bash Scripts/validate.sh
# Exit code 0 only when nothing is wrong besides the faults listed as known in
# DefaultGame.ini, [/Script/NevergoneEditor.ExcursionValidationSettings].

source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

LOG="$PROJECT_DIR/Saved/Automation/validate.log"
mkdir -p "$(dirname "$LOG")"
rm -f "$LOG"
require_exe "$EDITOR_CMD" || exit 1

timeout 600 "$EDITOR_CMD" "$(winpath "$UPROJECT")" -run=NevergoneEditor.ExcursionValidation \
  -unattended -nosplash -nopause -nullrhi -culture=en -abslog="$(winpath "$LOG")" >/dev/null 2>&1

grep -oE '\[ExcursionValidation\].*' "$LOG" | cut -c1-600

# The verdict is in the log: the editor's own exit code also counts the known
# faults. Without a verdict, it never got to check anything.
if grep -q 'VALIDATION: PASS' "$LOG"; then exit 0; fi
grep -q 'VALIDATION: FAIL' "$LOG" 2>/dev/null || echo "FAIL: the validation did not finish (log: $LOG)"
exit 1
