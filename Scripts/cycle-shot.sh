#!/usr/bin/env bash
# Photographs the shelter by day and the campaign's screens, without a window.
# Usage: bash Scripts/cycle-shot.sh Morning|Dusk|Dawn
# PNG in Saved/Automation/Shots, named Scene_Cycle<part>_*.

PART="${1:-Morning}"
bash "$(dirname "${BASH_SOURCE[0]}")/shot.sh" "/Game/Night/Maps/L_Night?game=/Script/Nevergone.CycleShelterGameMode" "Scene_Cycle$PART" -CycleBot="$PART"
