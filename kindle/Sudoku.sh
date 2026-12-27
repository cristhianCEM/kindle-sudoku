#!/bin/sh
# Name: Sudoku
# Author: Kindle Classic Suite
# Icon: data:image/png;base64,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
# DontUseFBInk

# Scriptlet launcher for modern Kindle jailbreaks (5.16.3+ / Universal Hotfix / Jobman).
# Place this file in /mnt/us/documents/Sudoku.sh and the folder in /mnt/us/games/kindle-sudoku/
# Custom puzzles live in /mnt/us/sudokus/ (outside documents/, so Kindle won't index them as books!)

APP_DIR="/mnt/us/games/kindle-sudoku"
SRC_BIN="$APP_DIR/kindle_sudoku"
RUN_BIN="/var/tmp/kindle_sudoku"

if [ ! -f "$SRC_BIN" ]; then
    echo "Missing binary: $SRC_BIN" > /tmp/kindle_sudoku.log
    eips 2 2 "Sudoku: falta $SRC_BIN" 2>/dev/null || true
    exit 0
fi

# Kill any stale previous instance so EVIOCGRAB can never remain stuck
if command -v killall >/dev/null 2>&1; then
    killall kindle_sudoku 2>/dev/null || true
else
    for p in $(pidof kindle_sudoku 2>/dev/null); do
        kill "$p" 2>/dev/null || true
    done
fi
sleep 0 2>/dev/null || true

# /mnt/us is mounted noexec on modern Kindle firmware (5.16+), so run from /var/tmp
rm -f "$RUN_BIN" 2>/dev/null || true
cp -f "$SRC_BIN" "$RUN_BIN" || { RUN_BIN="/tmp/kindle_sudoku"; rm -f "$RUN_BIN" 2>/dev/null || true; cp -f "$SRC_BIN" "$RUN_BIN"; }
chmod +x "$RUN_BIN"

mkdir -p /mnt/us/sudokus 2>/dev/null || true

# Prevent Kindle screensaver while playing (restored on exit)
PREV_SS="$(lipc-get-prop com.lab126.powerd preventScreenSaver 2>/dev/null || echo 0)"
lipc-set-prop com.lab126.powerd preventScreenSaver 1 2>/dev/null || true

cleanup() {
    lipc-set-prop com.lab126.powerd preventScreenSaver "${PREV_SS:-0}" 2>/dev/null || true
    lipc-set-prop com.lab126.appmgrd start app://com.lab126.booklet.home 2>/dev/null || true
}
trap cleanup EXIT INT TERM

cd "$APP_DIR" || exit 0
"$RUN_BIN" > /tmp/kindle_sudoku.log 2>&1
exit 0
