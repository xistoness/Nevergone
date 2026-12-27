#!/usr/bin/env bash
# Runs one editor Python script from Scripts/cycle without a window.
# Usage: bash Scripts/cycle/run-py.sh build_assets.py

PY_DIR=cycle exec bash "$(dirname "${BASH_SOURCE[0]}")/../night/run-py.sh" "$@"
