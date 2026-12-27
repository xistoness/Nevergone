#!/usr/bin/env bash
# What a frame of the night costs: the bot plays one whole night, rendered
# offscreen at 1080p, as fast as the machine goes. Run it alone, and compare
# only numbers taken on the same machine.
# Usage: bash Scripts/night-perf.sh [name] [seed] [night]

source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

NAME="${1:-now}"
SEED="${2:-1}"
NIGHT="${3:-1}"
OUT="$PROJECT_DIR/Saved/Automation/Perf"
JSON="$OUT/$NAME-$SEED.json"
LOG="$OUT/$NAME-$SEED.log"

mkdir -p "$OUT"
rm -f "$JSON" "$LOG"
require_exe "$EDITOR_CMD" || exit 1

MSYS2_ARG_CONV_EXCL="*" timeout 1500 "$EDITOR_CMD" "$(winpath "$UPROJECT")" /Game/Night/Maps/L_Night -game -RenderOffscreen -windowed -ForceRes -ResX=1920 -ResY=1080 \
  -unattended -nosplash -nopause -culture=en "$NO_GAMEPAD" -benchmark -fps=30 -deterministic -NightScenario=Bot -NightSeed="$SEED" -NightNumber="$NIGHT" \
  -NightReport="$(cygpath -m "$JSON")" -abslog="$(winpath "$LOG")" >/dev/null 2>&1

[ -f "$JSON" ] || { echo "FAIL: no report (log: $LOG)"; exit 1; }
echo "$NAME seed $SEED: $(grep -iE 'frameMs|"seconds"' "$JSON" | tr -d ' \t\r\n')"
