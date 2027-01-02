#!/usr/bin/env bash
# How much a shot costs by day, measured by the robot of building-check.sh: it
# goes to the main container with nobody hunting it, fires, and runs for the way
# out with everybody hunting it. It neither hides nor turns back, so a person does
# better: it compares numbers of shots and buildings, and passes nothing.
#
#   building-shots.sh [version ...]      BUILDING_SEEDS=20 BUILDING_SHOTS="0 1 3 4 6"
#                                      BUILDING_STAY=10 (seconds it stays there after the last shot)
#
# JSON and logs in Saved/Automation/BuildingShots.

source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

DIR="$PROJECT_DIR/Saved/Automation/BuildingShots"
JOBS="${BUILDING_JOBS:-5}"
SEEDS="${BUILDING_SEEDS:-10}"
SHOTS="${BUILDING_SHOTS:-0 1 3 4 6}"

[ $# -gt 0 ] || set -- Ring Corridor Hall Shed Workshop Homes

rm -rf "$DIR"; mkdir -p "$DIR"

require_exe "$EDITOR_CMD" || exit 1

run() {
  local name="$1-$2-$3"
  MSYS2_ARG_CONV_EXCL="*" timeout 150 "$EDITOR_CMD" "$(winpath "$UPROJECT")" /Game/Cycle/BuildingKit/Maps/L_Building \
    -game -nullrhi -unattended -nosplash -nopause -culture=en "$NO_GAMEPAD" -benchmark -fps=30 $BUILDING_ARGS \
    -BuildingVersion="$1" -BuildingSeed="$3" -BuildingShots="$2" -BuildingShotsStay="${BUILDING_STAY:-0}" -BuildingReturn=Nothing -BuildingLying=false \
    -BuildingBot="$(cygpath -m "$DIR/$name.json")" -abslog="$(winpath "$DIR/$name.log")" >/dev/null 2>&1
}

for version in "$@"; do
  for shots in $SHOTS; do
    for seed in $(seq "$SEEDS"); do
      while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n; done
      run "$version" "$shots" "$seed" &
    done
  done
done
wait

python - "$(cygpath -m "$DIR")" "$SEEDS" "$SHOTS" "$@" <<'PY'
import json, os, sys
folder, seeds, shots, versions = sys.argv[1], int(sys.argv[2]), sys.argv[3].split(), sys.argv[4:]
print('Out alive (of them bitten), mean seconds of the run, mean of who had come in')
print('%-10s' % 'building' + ''.join('%26s' % (s + ' shots') for s in shots))
for v in versions:
    row = '%-10s' % v
    for s in shots:
        all_ = [json.load(open(p)) for p in (os.path.join(folder, '%s-%s-%d.json' % (v, s, n)) for n in range(1, seeds + 1)) if os.path.exists(p)]
        if not all_: row += '%26s' % 'nothing'; continue
        m = lambda k: sum(r[k] for r in all_) / len(all_)
        row += '%26s' % ('%d/%d (%d) %4.0fs %4.1f in' % (sum(r['bAlive'] for r in all_), len(all_), sum(r['bAlive'] and r['bites'] > 0 for r in all_), m('runSeconds'), m('outsiders')))
    print(row)
PY
