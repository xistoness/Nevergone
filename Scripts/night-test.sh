#!/usr/bin/env bash
# Runs only the night's automation tests. Usage: bash Scripts/night-test.sh [filter]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
run_automation "Nevergone.Night.${1:-}" "NightTests"
