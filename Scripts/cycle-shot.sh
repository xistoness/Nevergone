#!/usr/bin/env bash
# Photographs the shelter by day and the campaign's screens, without a window.
# Usage: bash Scripts/cycle-shot.sh Morning|Dusk|Dawn|Out
# Out: the building somebody was sent to.
# PNG in Saved/Automation/Shots, named Scene_Cycle<part>_*.

PART="${1:-Morning}"
MAP="/Game/Night/Maps/L_Night?game=/Script/Nevergone.CycleShelterGameMode"
[ "$PART" = Out ] && MAP="/Game/Cycle/BuildingKit/Maps/L_Building"
bash "$(dirname "${BASH_SOURCE[0]}")/shot.sh" "$MAP" "Scene_Cycle$PART" -CycleBot="$PART"
