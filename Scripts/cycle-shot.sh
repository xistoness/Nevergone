#!/usr/bin/env bash
# Photographs the shelter by day and the campaign's screens, without a window.
# Usage: bash Scripts/cycle-shot.sh Morning|Dusk|Dawn|Out
# Out: the city's one building, as the place somebody was sent to.
# PNG in Saved/Automation/Shots, named Scene_Cycle<part>_*.

PART="${1:-Morning}"
MAP="/Game/Night/Maps/L_Night?game=/Script/Nevergone.CycleShelterGameMode"
[ "$PART" = Out ] && MAP="/Game/Blueprints/Level/LevelPrototype/Level_01/Level_01"
bash "$(dirname "${BASH_SOURCE[0]}")/shot.sh" "$MAP" "Scene_Cycle$PART" -CycleBot="$PART"
