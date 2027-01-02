#!/usr/bin/env bash
# What a frame of a building costs, at 1080p without a window: every room of
# each version of the generated ones, or every camera of the test building's
# maps. Run it alone, and compare only numbers taken on the same machine.
# Usage: bash Scripts/building-perf.sh [Ring|Corridor|Hall|Shed|Workshop|Homes|L_BuildingShell|L_BuildingTest...]
# BUILDING_SEED=7, BUILDING_ARGS=-BuildingHorde=true (with the horde in). Logs and pictures in Saved/Automation/BuildingPerf.

source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

OUT="$PROJECT_DIR/Saved/Automation/BuildingPerf"
mkdir -p "$OUT"
require_exe "$EDITOR_CMD" || exit 1

[ $# -eq 0 ] && set -- Ring Corridor Hall Shed Workshop Homes

for what in "$@"; do
  log="$OUT/$what.log"
  rm -f "$log"
  case "$what" in
    L_*) map="$what"; more=(-NightShotSet=Kit_ -NightShotSeconds=3) ;;
    *) map=L_Building; more=(-NightShotSet=Scene_BuildingRooms -NightShotSeconds=2 "-BuildingVersion=$what" "-BuildingSeed=${BUILDING_SEED:-7}" $BUILDING_ARGS) ;;
  esac
  MSYS2_ARG_CONV_EXCL="*" timeout 300 "$EDITOR_CMD" "$(winpath "$UPROJECT")" "/Game/Cycle/BuildingKit/Maps/$map" -game -RenderOffscreen -windowed -ForceRes -ResX=1920 -ResY=1080 \
    -unattended -nosplash -nopause -culture=en "$NO_GAMEPAD" -ExecCmds="r.VSync 0,t.MaxFPS 0" -NightShots="$(cygpath -m "$OUT/$what")" "${more[@]}" \
    -abslog="$(winpath "$log")" >/dev/null 2>&1
  echo "$what"
  grep -o 'Frames .*' "$log" || { echo "FAIL: nothing measured (log: $log)"; exit 1; }
done
