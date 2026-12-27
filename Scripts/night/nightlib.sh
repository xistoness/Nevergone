#!/usr/bin/env bash
# Runs one accelerated night: no rendering, fixed time step, JSON at the end.
# Sourced by night-check.sh. Usage: run_night <scenario> <seed> [map] [extra...]
# NIGHT_NAME names its files (<scenario>-<seed>).

source "$(dirname "${BASH_SOURCE[0]}")/../common.sh"
NIGHT_DIR="$PROJECT_DIR/Saved/Automation/Night"

run_night() {
  local scenario="$1" seed="$2" map="${3:-/Game/Night/Maps/L_Night}"
  local name="${NIGHT_NAME:-$scenario-$seed}"
  local json="$NIGHT_DIR/$name.json" log="$NIGHT_DIR/$name.log"
  shift $(( $# > 3 ? 3 : $# ))
  mkdir -p "$NIGHT_DIR"
  rm -f "$json" "$log"
  # -benchmark with -fps: every frame is 1/30 s of game, as fast as the CPU goes.
  MSYS2_ARG_CONV_EXCL="*" timeout "${NIGHT_TIMEOUT:-900}" "$EDITOR_CMD" "$(winpath "$UPROJECT")" "$map" -game -nullrhi -unattended -nosplash -nopause \
    -culture=en "$NO_GAMEPAD" -benchmark -fps=30 -deterministic -NightScenario="$scenario" -NightSeed="$seed" \
    -NightReport="$(cygpath -m "$json")" "$@" -abslog="$(winpath "$log")" >/dev/null 2>&1
  [ -f "$json" ]
}

# sheet <prefix>: the screenshots starting with it, on one image.
sheet() {
  local dir="$PROJECT_DIR/Saved/Automation/Shots"
  powershell -NoProfile -ExecutionPolicy Bypass -File "$(winpath "$PROJECT_DIR/Scripts/night/sheet.ps1")" "$(winpath "$dir")\\$1*.png" "$(winpath "$dir")\\sheet-$1.png" "${2:-2}" "${3:-800}"
}
