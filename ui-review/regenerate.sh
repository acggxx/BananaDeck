#!/usr/bin/env bash
# Re-render the UI review screenshots from the real device drawing code.
# Needs: zig on PATH, and a Python 3 with Pillow (override with PYTHON=...).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

if [[ -n "${ZIG:-}" ]]; then
  ZIG_BIN="$ZIG"
elif command -v zig >/dev/null 2>&1; then
  ZIG_BIN="$(command -v zig)"
else
  echo "error: zig not found. Install it or set ZIG=/path/to/zig." >&2
  exit 1
fi

if [[ -n "${PYTHON:-}" ]]; then
  PY_BIN="$PYTHON"
elif command -v python3 >/dev/null 2>&1 && python3 -c 'import PIL' >/dev/null 2>&1; then
  PY_BIN="$(command -v python3)"
elif command -v python >/dev/null 2>&1 && python -c 'import PIL' >/dev/null 2>&1; then
  PY_BIN="$(command -v python)"
else
  echo "error: no Python with Pillow found. Set PYTHON=/path/to/python." >&2
  exit 1
fi

if ! "$PY_BIN" -c 'import PIL' >/dev/null 2>&1; then
  echo "error: $PY_BIN does not have Pillow installed (python -m pip install pillow)." >&2
  exit 1
fi

mkdir -p build ui-review/screens ui-review/sheets

echo "==> compile review harness against device/src"
"$ZIG_BIN" c++ -std=c++17 -O2 \
  -I device/src -I device/third_party \
  ui-review/source/main_review.cpp device/src/app.cpp device/src/ui_kit.cpp \
  device/src/canvas.cpp device/src/qrcode.cpp \
  -o build/bananadeck_review

echo "==> render all screens / states / themes / languages"
./build/bananadeck_review --fonts device/assets/fonts --out ui-review/screens

echo "==> convert, verify, build boards"
"$PY_BIN" ui-review/source/postprocess.py

echo "Done. View ui-review/sheets/overview-zh-pink.png or the local PNGs under ui-review/screens/."
