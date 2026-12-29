#!/usr/bin/env bash
# What a frame of the test building costs, camera by camera, at 1080p without a
# window: the shell and the furnished one, one after the other. Run it alone,
# and compare only numbers taken on the same machine.
# Usage: bash Scripts/building-perf.sh [map...]

source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

OUT="$PROJECT_DIR/Saved/Automation/BuildingPerf"
mkdir -p "$OUT"
require_exe "$EDITOR_CMD" || exit 1

[ $# -eq 0 ] && set -- L_BuildingShell L_BuildingTest

for map in "$@"; do
  log="$OUT/$map.log"
  rm -f "$log"
  MSYS2_ARG_CONV_EXCL="*" timeout 300 "$EDITOR_CMD" "$(winpath "$UPROJECT")" "/Game/Cycle/BuildingKit/Maps/$map" -game -RenderOffscreen -windowed -ForceRes -ResX=1920 -ResY=1080 \
    -unattended -nosplash -nopause -culture=en "$NO_GAMEPAD" -ExecCmds="r.VSync 0,t.MaxFPS 0" -NightShots="$(cygpath -m "$OUT/$map")" -NightShotSet=Kit_ -NightShotSeconds=3 \
    -abslog="$(winpath "$log")" >/dev/null 2>&1
  echo "$map"
  grep -o 'Frames Kit_.*' "$log" || { echo "FAIL: nothing measured (log: $log)"; exit 1; }
done
