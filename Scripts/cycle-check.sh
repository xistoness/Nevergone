#!/usr/bin/env bash
# Plays whole campaigns by itself, day after day: the excursions by rule, the
# nights for real, as fast as the CPU goes.
#
#   Story   what has to happen, happens: a bite and a rescue on the first day,
#           the player at home on the second, a death out there on the third.
#   Random  takes its chances. Four seeds.
#
# Every morning somebody else goes out alone, and it is told at dusk.
#
# It is about the days, the saves and the excursions, not about how hard a night
# is: only a share of the horde comes (HORDE), and every campaign has to reach
# day 4.
#
# After every part of the day the campaign is closed and opened again, and has
# to come back the same. Ends with CYCLE CHECK: PASS or CYCLE CHECK: FAIL. JSON
# and logs of each campaign in Saved/Automation/Cycle.

source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

DIR="$PROJECT_DIR/Saved/Automation/Cycle"
JOBS="${CYCLE_JOBS:-5}"
HORDE="${CYCLE_HORDE:-0.4}"

rm -rf "$DIR"; mkdir -p "$DIR"

require_exe "$EDITOR_CMD" || { echo "CYCLE CHECK: FAIL (no engine)"; exit 1; }

play() {
  local plan="$1" seed="$2" days="$3" name="$1-$2"
  MSYS2_ARG_CONV_EXCL="*" timeout 900 "$EDITOR_CMD" "$(winpath "$UPROJECT")" "/Game/Night/Maps/L_Night?game=/Script/Nevergone.CycleShelterGameMode" \
    -game -nullrhi -unattended -nosplash -nopause -culture=en "$NO_GAMEPAD" -benchmark -fps=30 -deterministic -NightScenario=Bot -NightSeed="$seed" -NightHorde="$HORDE" \
    -CycleBot="$plan" -CycleSeed="$seed" -CycleDays="$days" -CycleReport="$(cygpath -m "$DIR/$name.json")" -abslog="$(winpath "$DIR/$name.log")" >/dev/null 2>&1
}

for each in "Story 1 4" "Random 1 5" "Random 2 5" "Random 3 5" "Random 4 5"; do
  while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n; done
  play $each &
done
wait

python "$(cygpath -m "$PROJECT_DIR/Scripts/cycle/judge.py")" "$(cygpath -m "$DIR")"
