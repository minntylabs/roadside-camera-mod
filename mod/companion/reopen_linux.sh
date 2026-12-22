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
# Started by roadside_linux_launcher --reopen-later, which roadside.exe runs:
# on its own, outside the Wine session, without Proton's settings.
here=$(cd "$(dirname "$0")" && pwd)
log="$here/reopen.log"

say() { echo "$(date '+%H:%M:%S') $*" >>"$log"; }
: >"$log"

# Wine shows Windows programs with their Windows path (e.g. "Z:\...\roadside.exe").
running() { pgrep -f "^[A-Za-z]:\\\\.*\\\\$1( |\$)" >/dev/null; }

say "roadside.exe is closing so the game can start"
i=0
while running roadside.exe && [ $i -lt 60 ]; do sleep 0.5; i=$((i + 1)); done

# Usage: reopen [--minimized]
reopen() { "$here/roadside_linux_launcher" --reopened "$@" >>"$log" 2>&1 & }

# Steam's own process for a game start ("reaper"): it is there from before the
# game runs until after it closes, and goes if the start fails or is stopped.
launching() { pgrep -f "SteamLaunch AppId=2483190( |\$)" >/dev/null; }

# Wait for the game for as long as Steam is starting it (first starts after
# updates can be slow). Reopening earlier would put roadside.exe back in the
# way of the start.
i=0 gone=0
while ! running forzahorizon6.exe && [ $gone -lt 10 ]; do
    sleep 1
    i=$((i + 1))
    if launching; then gone=0; else gone=$((gone + 1)); fi
done
if ! running forzahorizon6.exe; then
    say "Steam stopped starting the game after ${i} s: reopening roadside.exe"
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
