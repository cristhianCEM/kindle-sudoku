#!/bin/sh
# Direct launcher for kTerm (useful for debugging or --probe / --rotate / --no-grab)
# Usage inside kTerm: sh /mnt/us/games/kindle-sudoku/kterm_run.sh [--rotate] [--probe]

APP_DIR="/mnt/us/games/kindle-sudoku"
SRC_BIN="$APP_DIR/kindle_sudoku"
RUN_BIN="/var/tmp/kindle_sudoku"

if command -v killall >/dev/null 2>&1; then
    killall kindle_sudoku 2>/dev/null || true
fi
rm -f "$RUN_BIN" 2>/dev/null || true
cp -f "$SRC_BIN" "$RUN_BIN" || { RUN_BIN="/tmp/kindle_sudoku"; rm -f "$RUN_BIN" 2>/dev/null || true; cp -f "$SRC_BIN" "$RUN_BIN"; }
chmod +x "$RUN_BIN"

mkdir -p /mnt/us/sudokus 2>/dev/null || true

lipc-set-prop com.lab126.powerd preventScreenSaver 1 2>/dev/null || true
trap 'lipc-set-prop com.lab126.powerd preventScreenSaver 0 2>/dev/null || true' EXIT INT TERM

cd "$APP_DIR" || exit 1
exec "$RUN_BIN" "$@"
