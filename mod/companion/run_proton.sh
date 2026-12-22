#!/bin/sh
# Run a companion .exe next to the game under Proton (Linux/Steam Deck):
# same prefix and Proton build as the game, so it joins the game's Wine
# session and can open the game process. Usage: run_proton.sh prog.exe [args]
#
# Uses `proton runinprefix` (plain wine), NOT `proton run`: `run` first
# re-syncs the prefix (rewrites d3d12/dxgi/nvapi DLLs in system32 while the
# game has them loaded) and starts a second steam.exe in the game's
# session; every game crash so far came 1-2 min after a `proton run`.
set -e
STEAM=${STEAM:-$HOME/.local/share/Steam}
PROTON=${PROTON:-"$STEAM/steamapps/common/Proton - Experimental/proton"}
export STEAM_COMPAT_DATA_PATH="$STEAM/steamapps/compatdata/2483190"
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$STEAM"
# Wine needs the program's absolute path (a relative one fails silently).
prog=$(realpath "$1"); shift
exec "$PROTON" runinprefix "$prog" "$@"
