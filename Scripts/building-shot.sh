#!/usr/bin/env bash
# Photographs a generated building, without a window.
# Usage: bash Scripts/building-shot.sh <Ring|Corridor|Hall|Shed|Workshop|Homes> [seed] [All|Passages|Rooms|Exit|Refuge|Broken|Marks|Bodies|Surprises|Pistol|Top] [more switches]
# PNG and log in Saved/Automation/Shots/<version>_<seed>.
VERSION="${1:-Ring}"; SEED="${2:-7}"
cd "$(dirname "${BASH_SOURCE[0]}")/.." || exit 1
SHOT_OUT="$PWD/Saved/Automation/Shots/${VERSION}_$SEED" bash Scripts/shot.sh /Game/Cycle/BuildingKit/Maps/L_Building "Scene_Building${3:-All}" "-BuildingVersion=$VERSION" "-BuildingSeed=$SEED" "${@:4}"
