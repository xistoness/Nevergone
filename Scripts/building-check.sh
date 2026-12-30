#!/usr/bin/env bash
# Walks generated buildings by itself, with the player's body, and judges them.
#
#   A few seeds of each version: from the way in to the main container and out,
#   then to every container, every bolt, and out. Nobody hunts it and it does not
#   hide: it says that everything can be reached, how long it takes, how many
#   zombies would have seen it on the shortest way, and where a body gets stuck.
#
#   building-check.sh [version ...]      BUILDING_SEEDS=30 for a long measure.
#
# Ends with BUILDING CHECK: PASS or BUILDING CHECK: FAIL. JSON and logs in
# Saved/Automation/Building.

source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

DIR="$PROJECT_DIR/Saved/Automation/Building"
JOBS="${BUILDING_JOBS:-5}"
SEEDS="${BUILDING_SEEDS:-3}"

[ $# -gt 0 ] || set -- Ring Corridor Hall Shed Workshop Homes

rm -rf "$DIR"; mkdir -p "$DIR"

require_exe "$EDITOR_CMD" || { echo "BUILDING CHECK: FAIL (no engine)"; exit 1; }

walk() {
  local name="$1-$2"
  MSYS2_ARG_CONV_EXCL="*" timeout 120 "$EDITOR_CMD" "$(winpath "$UPROJECT")" /Game/Cycle/BuildingKit/Maps/L_Building \
    -game -nullrhi -unattended -nosplash -nopause -culture=en "$NO_GAMEPAD" -benchmark -fps=30 -deterministic $BUILDING_ARGS \
    -BuildingVersion="$1" -BuildingSeed="$2" -BuildingBot="$(cygpath -m "$DIR/$name.json")" -abslog="$(winpath "$DIR/$name.log")" >/dev/null 2>&1
}

for version in "$@"; do
  for seed in $(seq "$SEEDS"); do
    while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n; done
    walk "$version" "$seed" &
  done
done
wait

python "$(cygpath -m "$PROJECT_DIR/Scripts/building/judge.py")" "$(cygpath -m "$DIR")" "$SEEDS" "$@"
