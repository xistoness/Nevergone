#!/usr/bin/env bash
# Plays whole nights by itself, as fast as the CPU goes, and judges them.
#
#   Bot     plays with a person's limits. 5 seeds of each night from 1 to 5,
#           each night with its own share of wins (judge.py). It wins the first
#           two always and the third mostly; of the last two it only tells.
#   NoFire  nobody shoots, night 3. Every one is a defeat.
#   Idle    the player's hands are off, the allies fight, night 3. Lasts
#           longer than NoFire does.
#   All of them: no Error or ensure in the log, no zombie idle for more than
#   30 s without being moved, and the night always ends.
#
# It says that the night works and how hard it is. It does not say it is fun.
# Ends with NIGHT CHECK: PASS or NIGHT CHECK: FAIL. JSON and logs of each night
# in Saved/Automation/Night.

source "$(dirname "${BASH_SOURCE[0]}")/night/nightlib.sh"

JOBS="${NIGHT_JOBS:-5}"

rm -rf "$NIGHT_DIR"; mkdir -p "$NIGHT_DIR"

require_exe "$EDITOR_CMD" || { echo "NIGHT CHECK: FAIL (no engine)"; exit 1; }

# <scenario> <night> <seed>, the long ones first.
for each in "Bot "{5,4,3,2,1}" "{1,2,3,4,5} "Idle 3 "{1,2,3} "NoFire 3 "{1,2}; do
  while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n; done
  set -- $each
  NIGHT_NAME="$1-N$2-$3" run_night "$1" "$3" "" -NightNumber="$2" &
done
wait

python "$(cygpath -m "$PROJECT_DIR/Scripts/night/judge.py")" "$(cygpath -m "$NIGHT_DIR")"
