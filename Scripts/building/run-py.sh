#!/usr/bin/env bash
# Runs one editor Python script from Scripts/building without a window.
# Usage: bash Scripts/building/run-py.sh import_kit.py

PY_DIR=building exec bash "$(dirname "${BASH_SOURCE[0]}")/../night/run-py.sh" "$@"
