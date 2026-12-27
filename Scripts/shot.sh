#!/usr/bin/env bash
# Photographs a level without a window. Every camera actor tagged "Shot.<name>"
# becomes Saved/Automation/Shots/<name>.png.
# Usage: bash Scripts/shot.sh [map] [name prefix] [extra engine arguments...]

source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

MAP="${1:-/Game/Night/Maps/L_Night}"
SET="${2:-}"
shift $(( $# > 2 ? 2 : $# ))

OUT="$PROJECT_DIR/Saved/Automation/Shots"
LOG="$PROJECT_DIR/Saved/Automation/shot.log"
mkdir -p "$OUT"
rm -f "$OUT/$SET"*.png
require_exe "$EDITOR_CMD" || exit 1

SETARG=()
[ -n "$SET" ] && SETARG=("-NightShotSet=$SET")

MSYS2_ARG_CONV_EXCL="*" timeout 900 "$EDITOR_CMD" "$(winpath "$UPROJECT")" "$MAP" -game -RenderOffscreen -windowed -ForceRes -ResX=1280 -ResY=720 \
  -unattended -nosplash -nopause -culture=en "$NO_GAMEPAD" -NightShots="$(cygpath -m "$OUT")" "${SETARG[@]}" "$@" \
  -abslog="$(winpath "$LOG")" >/dev/null 2>&1

grep -E 'Error: |Ensure' "$LOG" | sed 's/^\[[^]]*\]\[[^]]*\]//' | cut -c1-300 | sort | uniq -c | head -15
ls "$OUT/$SET"*.png 2>/dev/null || { echo "FAIL: no screenshot (log: $LOG)"; exit 1; }
