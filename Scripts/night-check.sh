#!/usr/bin/env bash
# Plays whole nights by itself, as fast as the CPU goes, and judges them.
#
#   Bot     plays with a person's limits. 4 seeds of nights 1, 3 and 5, each
#           with its own share of wins and its own length (judge.py).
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

JOBS="${NIGHT_JOBS:-4}"

rm -rf "$NIGHT_DIR"; mkdir -p "$NIGHT_DIR"

require_exe "$EDITOR_CMD" || { echo "NIGHT CHECK: FAIL (no engine)"; exit 1; }

# <scenario> <night> <seed>, the long ones first.
for each in "Bot 5 1" "Bot 5 2" "Bot 5 3" "Bot 5 4" "Bot 3 1" "Bot 3 2" "Bot 3 3" "Bot 3 4" "Idle 3 1" "Idle 3 2" "Idle 3 3" \
  "Bot 1 1" "Bot 1 2" "Bot 1 3" "Bot 1 4" "NoFire 3 1" "NoFire 3 2"; do
  while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n; done
  set -- $each
  NIGHT_NAME="$1-N$2-$3" run_night "$1" "$3" "" -NightNumber="$2" &
done
wait

python "$(cygpath -m "$PROJECT_DIR/Scripts/night/judge.py")" "$(cygpath -m "$NIGHT_DIR")"
