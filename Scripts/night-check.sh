#!/usr/bin/env bash
# Plays whole nights by itself, as fast as the CPU goes, and judges them.
#
#   Bot     5 seeds: plays with a person's limits. Wins 3 to 5 of them, and a
#           win takes 8 to 15 minutes of game.
#   NoFire  3 seeds: nobody shoots. Every one is a defeat.
#   Idle    3 seeds: the player's hands are off, the allies fight. Lasts longer
#           than NoFire does.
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

for night in "Bot 1" "Bot 2" "Bot 3" "Bot 4" "Bot 5" "NoFire 1" "NoFire 2" "NoFire 3" "Idle 1" "Idle 2" "Idle 3"; do
  while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n; done
  run_night $night &
done
wait

python "$(cygpath -m "$PROJECT_DIR/Scripts/night/judge.py")" "$(cygpath -m "$NIGHT_DIR")"
