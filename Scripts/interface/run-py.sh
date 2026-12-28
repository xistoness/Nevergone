#!/usr/bin/env bash
# Runs one editor Python script from Scripts/interface without a window.
# Usage: bash Scripts/interface/run-py.sh build_assets.py

PY_DIR=interface exec bash "$(dirname "${BASH_SOURCE[0]}")/../night/run-py.sh" "$@"
