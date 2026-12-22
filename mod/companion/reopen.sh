#!/bin/sh
# Linux / Steam Deck only. roadside.exe starts this (proton.h) when Steam
# begins starting the game: Proton will not start the game while any
# other program runs in the game's Wine session (Steam's game start runs
# "wineserver -w" first), so roadside.exe closes, leaving its files in
# the game, and this script reopens it once the game is running.
# The reopened roadside.exe joins the game's Wine session, which Steam
# shuts down when the game closes, leaving roadside.exe stranded (it can
# no longer work or remove its files): so once the game has closed, this
# script ends it and opens it again (it takes over its files on start).
# Usage (by roadside.exe, not by hand): sh reopen.sh
here=$(cd "$(dirname "$0")" && pwd)
log="$here/reopen.log"

# Detach from roadside.exe so its Wine session can end without us.
if [ -z "${RCM_DETACHED:-}" ]; then
    RCM_DETACHED=1 setsid sh "$0" "$@" </dev/null >/dev/null 2>&1 &
    exit 0
fi
say() { echo "$(date '+%H:%M:%S') $*" >>"$log"; }
: >"$log"

# Start from a clean slate: drop the Wine settings inherited from roadside.exe.
for v in $(env | sed -n 's/^\(WINE[A-Za-z0-9_]*\)=.*/\1/p'); do unset "$v"; done
unset LD_LIBRARY_PATH LD_PRELOAD

# Wine shows Windows programs with their Windows path (e.g. "Z:\...\roadside.exe").
running() { pgrep -f "^[A-Za-z]:\\\\.*\\\\$1( |\$)" >/dev/null; }

say "roadside.exe is closing so the game can start"
i=0
while running roadside.exe && [ $i -lt 60 ]; do sleep 0.5; i=$((i + 1)); done

# Usage: reopen [--minimized]
reopen() { "$here/run_proton.sh" "$here/roadside.exe" --reopened "$@" >>"$log" 2>&1 & }

# Wait for the game (first starts after updates can be slow: up to 5 minutes).
i=0
while ! running forzahorizon6.exe && [ $i -lt 300 ]; do sleep 1; i=$((i + 1)); done
if ! running forzahorizon6.exe; then
    say "game did not start within 5 minutes: reopening roadside.exe anyway"
    reopen
    exit 0
fi
say "game running after ${i} s: reopening roadside.exe"
sleep 3
reopen --minimized   # under the game, without taking its keyboard (it may pause when it loses it)

# Wait for the game to close, then give roadside.exe a fresh start if the
# player kept it open.
while running forzahorizon6.exe; do sleep 2; done
sleep 3
running roadside.exe || exit 0
say "game closed: restarting roadside.exe outside the game's ended session"
pkill -f "^[A-Za-z]:\\\\.*\\\\roadside\.exe( |\$)"
i=0
while running roadside.exe && [ $i -lt 20 ]; do sleep 0.5; i=$((i + 1)); done
running roadside.exe && pkill -9 -f "^[A-Za-z]:\\\\.*\\\\roadside\.exe( |\$)"
sleep 1
reopen
