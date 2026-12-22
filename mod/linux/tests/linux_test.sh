#!/bin/sh
# Checks roadside_linux_launcher and add_or_remove_shortcut_linux.sh on
# made-up Steam folders, with a stand-in for Proton and for the pop-up tools.
# Needs no Steam and no game. Usage: sh linux_test.sh
# With WINE set to a wine program (Proton's files/bin/wine) and the mod built,
# also checks in an empty Wine prefix that Steam stays out of its session.
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
sh "$here/../launcher/build.sh" || exit 1
top=$(mktemp -d)
trap 'rm -rf "$top"' EXIT
fails=0
check() {   # check <name> <command...>
    name=$1; shift
    if "$@"; then echo "ok    $name"; else echo "FAIL  $name"; fails=$((fails + 1)); fi
}
has() { grep -qF -- "$2" "$1"; }

mod="$top/my mod"
tools="$top/tools"
mkdir -p "$mod" "$tools"
cp "$root/build/roadside_linux_launcher" "$here/../add_or_remove_shortcut_linux.sh" "$here/../roadside-camera.svg" "$mod/"
: > "$mod/roadside.exe"
printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s/shown"\n' "$top" > "$tools/zenity"
chmod +x "$tools/zenity"

# steam <Steam folder> [other library]: an empty Steam.
steam() {
    mkdir -p "$1/steamapps"
    { printf '"libraryfolders"\n{\n\t"0"\n\t{\n\t\t"path"\t\t"%s"\n\t}\n' "$1"
      [ -z "$2" ] || printf '\t"1"\n\t{\n\t\t"path"\t\t"%s"\n\t\t"apps"\n\t\t{\n\t\t\t"2483190"\t\t"123"\n\t\t}\n\t}\n' "$2"
      printf '}\n'; } > "$1/steamapps/libraryfolders.vdf"
}
game() { mkdir -p "$1/steamapps"; : > "$1/steamapps/appmanifest_2483190.acf"; }
# started <library> <proton folder> <files|dist>: the game has run with that Proton.
started() {
    c="$1/steamapps/compatdata/2483190"
    mkdir -p "$c/pfx"
    printf '9.0-200\n%s/%s/share/fonts/\n%s/%s/lib/\n/some/steam\n17.0\nTrue\n' "$2" "$3" "$2" "$3" > "$c/config_info"
}
proton() {
    mkdir -p "$1"
    { echo '#!/bin/sh'
      echo "{ printf '%s\\n' \"\$0\" \"\$@\"; echo \"data=\$STEAM_COMPAT_DATA_PATH\"; echo \"steam=\$STEAM_COMPAT_CLIENT_INSTALL_PATH\"; } > '$top/ran'"
    } > "$1/proton"
    chmod +x "$1/proton"
}
# run <home> [VAR=value...] [-- options]: from another folder, as a double-click may.
run() {
    home=$1; shift
    set_vars=""
    rm -f "$top/ran" "$top/shown" "$mod/roadside_linux_launcher.log"
    while [ $# -gt 0 ] && [ "$1" != "--" ]; do set_vars="$set_vars $1"; shift; done
    [ $# -eq 0 ] || shift
    # shellcheck disable=SC2086
    (cd / && env -i PATH="$tools:/usr/bin:/bin" HOME="$home" DISPLAY=:made-up $set_vars \
        "$mod/roadside_linux_launcher" "$@" 2>"$top/err")
}
says() { ! [ -e "$top/ran" ] && has "$top/shown" "$1" && has "$top/err" "$1"; }

# --- finding and starting ---
h="$top/one"; s="$h/.local/share/Steam"; p="$s/steamapps/common/Proton - Experimental"
steam "$s"; game "$s"; started "$s" "$p" files; proton "$p"
run "$h" -- --reopened --minimized
printf '%s\n' "$p/proton" runinprefix "$mod/roadside.exe" --reopened --minimized \
    "data=$s/steamapps/compatdata/2483190" "steam=$s" > "$top/want"
check "one Steam folder: exact command, options and settings" cmp -s "$top/ran" "$top/want"
check "nothing written when all is well" [ ! -e "$mod/roadside_linux_launcher.log" ]

h="$top/two"; s="$h/.steam/root"; lib="$top/other drive/Steam Library"; p="$top/tools of mine/GE-Proton9 1"
steam "$s" "$lib"; game "$lib"; started "$lib" "$p" dist; proton "$p"
run "$h"
check "second library, own Proton (dist), spaces: Proton" has "$top/ran" "$p/proton"
check "second library: its compatdata" has "$top/ran" "data=$lib/steamapps/compatdata/2483190"
check "second library: Steam's own folder" has "$top/ran" "steam=$s"

h="$top/leftover"; steam "$h/.local/share/Steam"; mkdir -p "$h/.steam"; ln -s "$top/two/.steam/root" "$h/.steam/steam"
run "$h"
check "an empty Steam folder first: the real one is used" has "$top/ran" "$p/proton"

proton "$top/mine"
run "$top/nobody" STEAM="$top/one/.local/share/Steam" PROTON="$top/mine/proton"
check "STEAM and PROTON settings win" has "$top/ran" "$top/mine/proton"

# --- each problem ---
mkdir -p "$top/nobody"
run "$top/nobody"; check "no Steam" says "Steam was not found"
mkdir -p "$top/flat/.var/app/com.valvesoftware.Steam"
run "$top/flat"; check "Flatpak Steam only" says "does not support that yet"
mkdir -p "$top/snap/snap/steam/common"
run "$top/snap"; check "Snap Steam only" says "does not support that yet"
steam "$top/nogame/.local/share/Steam"
run "$top/nogame"; check "no game" says "was not found in your Steam games"
steam "$top/new/.local/share/Steam"; game "$top/new/.local/share/Steam"
run "$top/new"; check "game never started" says "once through Steam"
s="$top/gone/.local/share/Steam"; steam "$s"; game "$s"; started "$s" "$top/deleted proton" files
run "$top/gone"; check "Proton gone" says "$top/deleted proton/proton"
check "Proton gone: exit code" [ "$(run "$top/gone"; echo $?)" = 1 ]
mkdir -p "$top/noexec"; echo x > "$top/noexec/proton"
run "$top/one" PROTON="$top/noexec/proton"; check "Proton can't start" says "Could not start Proton"
mv "$mod/roadside.exe" "$mod/away"
run "$top/one"; check "roadside.exe missing" says "roadside.exe is missing"
mv "$mod/away" "$mod/roadside.exe"

# --- no working pop-up tool ---
rm -f "$top/shown"
(cd / && env -i PATH=/nowhere HOME="$top/nobody" DISPLAY=:made-up "$mod/roadside_linux_launcher" 2>/dev/null)
check "no pop-up tool: written to the log file" has "$mod/roadside_linux_launcher.log" "Steam was not found"
mkdir "$top/bad"
printf '#!/bin/sh\nexit 1\n' > "$top/bad/zenity"
printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s/shown"\n' "$top" > "$top/bad/kdialog"
chmod +x "$top/bad/"*
(cd / && env -i PATH="$top/bad:/bin" HOME="$top/nobody" DISPLAY=:made-up "$mod/roadside_linux_launcher" 2>/dev/null)
check "zenity fails: kdialog is used" has "$top/shown" "Steam was not found"

# --- asking Steam to start the game ---
h="$top/one"; s="$h/.local/share/Steam"
# The stand-in Steam notes how it was started, then stays open (Steam was
# closed) or, if "$top/steam-open" exists, ends at once as Steam's command does.
printf '#!/bin/sh\necho "$@" > "%s/asked"\nenv > "%s/steam-env"\nls -l /proc/$$/fd > "%s/steam-files"\nps -o sid= -p $$ | tr -d " " > "%s/steam-sid"\necho $$ > "%s/steam-pid"\n[ -e "%s/steam-open" ] || exec sleep 300\n' \
    "$top" "$top" "$top" "$top" "$top" "$top" > "$s/steam.sh"
chmod +x "$s/steam.sh"
stop_steam() { [ ! -e "$top/steam-pid" ] || kill "$(cat "$top/steam-pid")" 2>/dev/null; rm -f "$top"/steam-pid "$top"/asked "$top"/steam-env; }
trap 'stop_steam; rm -rf "$top"' EXIT
wait_for() { n=0; while [ ! -s "$1" ] && [ $n -lt 100 ]; do sleep 0.1; n=$((n + 1)); done; [ -s "$1" ]; }
ask() {   # as roadside.exe does, with what Proton adds; PATH has no steam of its own
    (cd "$mod" && exec 7>"$top/session" && env -i PATH="$1/x/Proton 9/files/bin/:/nowhere:$tools" HOME="$h" DISPLAY=:made-up \
        XDG_RUNTIME_DIR=/run/mine DXVK_HUD=fps WINEPREFIX=/p WINEDEBUG=-all WINESERVERSOCKET=7 LD_LIBRARY_PATH=/proton/lib \
        ORIG_LD_LIBRARY_PATH="$2" LD_PRELOAD= STEAM_COMPAT_DATA_PATH=/d SteamGameId=1 PROTON_USE_XALIA=1 DXVK_LOG_LEVEL=none \
        "$mod/roadside_linux_launcher" --start-game >"$top/answer" 2>&1)
}
ln -sf "$(command -v env)" "$(command -v ls)" "$(command -v ps)" "$(command -v tr)" "$(command -v sleep)" "$tools/"
ask "$top" ""
check "Steam closed: asked, and the launcher does not wait" has "$top/answer" "ok"
check "Steam closed: is running" wait_for "$top/steam-pid"
check "Steam closed: stays open" kill -0 "$(cat "$top/steam-pid")"
check "Steam gets the game's address" [ "$(cat "$top/asked")" = "steam://rungameid/2483190" ]
check "Steam has a session of its own" [ "$(cat "$top/steam-sid")" = "$(cat "$top/steam-pid")" ]
check "Steam holds nothing open of the mod's" [ "$(grep -c -e "$top/session" -e "$top/answer" "$top/steam-files")" = 0 ]
check "Steam gets none of Proton's settings" [ "$(grep -cE '^(WINE|LD_|ORIG_|STEAM_COMPAT|SteamGameId|PROTON_|DXVK_LOG)' "$top/steam-env")" = 0 ]
check "Steam's PATH is without Proton" [ "$(sed -n 's/^PATH=//p' "$top/steam-env")" = "/nowhere:$tools" ]
check "Steam keeps the player's own settings" [ "$(grep -cE '^(XDG_RUNTIME_DIR=/run/mine|DXVK_HUD=fps|DISPLAY=:made-up)$' "$top/steam-env")" = 3 ]
stop_steam
: > "$top/steam-open"
ask "$top" /my/lib
check "Steam open: asked" has "$top/answer" "ok"
check "Steam open: gets the address" wait_for "$top/steam-pid"
check "the player's own LD_LIBRARY_PATH is back" has "$top/steam-env" "LD_LIBRARY_PATH=/my/lib"
stop_steam; rm "$top/steam-open"
cp "$s/steam.sh" "$tools/steam"; mv "$s/steam.sh" "$top/away"
ask "$top" ""
check "a steam command on PATH is used" wait_for "$top/steam-pid"
stop_steam; rm "$tools/steam"
ask "$top" ""
check "no Steam to ask: says so" has "$top/answer" "Steam was not found"
printf '#!/no/such/shell\n' > "$s/steam.sh"; chmod +x "$s/steam.sh"
ask "$top" ""
check "Steam can't start: says so" has "$top/answer" "could not start"
mv "$top/away" "$s/steam.sh"

# --- reopening the mod later ---
# Stand-ins, so that no real program is looked at or ended; short waits.
mkdir "$top/fake"
printf '#!/bin/sh\ncase "$*" in *SteamLaunch*) [ -e "%s/launching" ] ;; *forzahorizon6*) [ -e "%s/game" ] ;; *) exit 1 ;; esac\n' "$top" "$top" > "$top/fake/pgrep"
printf '#!/bin/sh\nexit 0\n' > "$top/fake/pkill"
printf '#!/bin/sh\nexec %s 0.02\n' "$(command -v sleep)" > "$top/fake/sleep"
chmod +x "$top/fake/"*
cp "$here/../../companion/reopen_linux.sh" "$mod/"
later() {
    rm -f "$top/ran"
    env -i PATH="$top/fake:/usr/bin:/bin" HOME="$h" WINEPREFIX=/p "$mod/roadside_linux_launcher" --reopen-later "$top/answer" >/dev/null
}
: > "$top/launching"
later
check "reopen later: answers" has "$top/answer" "ok"
wait_for "$mod/reopen.log"; sleep 3   # over 60 of the script's short "seconds"
check "a slow start by Steam: the mod stays away" [ ! -e "$top/ran" ]
rm "$top/launching"
check "the start was stopped: the mod reopens" wait_for "$top/ran"
check "reopened as after a handoff" has "$top/ran" "--reopened"
: > "$top/launching"; later; sleep 1; : > "$top/game"
check "the game runs: the mod reopens" wait_for "$top/ran"
check "...minimised" has "$top/ran" "--minimized"
rm -f "$top/game" "$top/launching"; sleep 1
rm "$mod/reopen_linux.sh"
later
check "reopen_linux.sh missing: says so" has "$top/answer" "reopen_linux.sh is missing"

# --- the same from a program under Wine ---
if [ -n "${WINE:-}" ]; then
    server="$(dirname "$WINE")/wineserver"
    in_wine() { env -u DISPLAY -u WAYLAND_DISPLAY HOME="$h" WINEPREFIX="$top/pfx" WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=" STEAM="$s" "$@"; }
    in_wine "$WINE" wineboot -i >/dev/null 2>&1
    in_wine timeout 60 "$server" -w
    from_mod() {   # from_mod start|reopen
        rm -f "$top/answer"
        in_wine timeout 60 "$WINE" "$root/build/handoff_test.exe" "Z:$mod" "Z:$top/answer" "$1" >/dev/null 2>&1
        cat "$top/answer" 2>/dev/null
    }
    check "Wine: start the game: answered at once" [ "$(from_mod start)" = "ok
quick" ]
    check "Wine: Steam is running" wait_for "$top/steam-pid"
    check "Wine: its session ends (wineserver -w) ..." in_wine timeout 60 "$server" -w
    check "Wine: ...while Steam stays open" kill -0 "$(cat "$top/steam-pid")"
    check "Wine: Steam gets no Wine settings" [ "$(grep -cE '^(WINE|LD_)' "$top/steam-env")" = 0 ]
    stop_steam
    printf '#!/bin/sh\necho x >> "%s/reopens"\nsleep 45\n:\n' "$top" > "$mod/reopen_linux.sh"
    check "Wine: reopen later: answered at once" [ "$(from_mod reopen)" = "ok
quick" ]
    check "Wine: ...and started once" [ "$(wc -l < "$top/reopens")" = 1 ]
    mv "$mod/roadside_linux_launcher" "$top/away"
    # A launcher that does its work but never answers, with an earlier script still there.
    printf '#!/bin/sh\nsetsid sh "%s/reopen_linux.sh" </dev/null >/dev/null 2>&1 &\n' "$mod" > "$mod/roadside_linux_launcher"
    chmod +x "$mod/roadside_linux_launcher"
    check "Wine: no answer, but the script runs: ok" [ "$(from_mod reopen | head -1)" = ok ]
    check "Wine: ...and started once" [ "$(wc -l < "$top/reopens")" = 2 ]
    printf '#!/bin/sh\n' > "$mod/roadside_linux_launcher"
    check "Wine: no answer and only the earlier script: says so" [ "$(from_mod reopen | head -1)" = "roadside_linux_launcher did not answer" ]
    rm "$mod/roadside_linux_launcher"
    check "Wine: launcher missing: says so" [ "$(from_mod start | head -1)" = "roadside_linux_launcher is missing from the mod's folder" ]
    mv "$top/away" "$mod/roadside_linux_launcher"
    rm "$mod/reopen_linux.sh"
    check "Wine: script missing: says so" [ "$(from_mod reopen | head -1)" = "reopen_linux.sh is missing from the mod's folder" ]
    in_wine "$server" -k
else
    echo "skipped: the checks under Wine (WINE is not set)"
fi

# --- the shortcut ---
data="$top/data"; entry="$data/applications/roadside-camera-mod.desktop"
short() { XDG_DATA_HOME="$data" sh "$mod/add_or_remove_shortcut_linux.sh" "$@" >"$top/out" 2>&1; }
chmod -x "$mod/roadside_linux_launcher"
echo a | short
check "asks, adds: starts the launcher" has "$entry" "Exec=\"$mod/roadside_linux_launcher\""
check "says where it went" has "$top/out" "app list"
check "gives the launcher its permission back" [ -x "$mod/roadside_linux_launcher" ]
check "icon added" [ -f "$data/icons/hicolor/scalable/apps/roadside-camera-mod.svg" ]
echo x | short; check "another answer: nothing changed" [ -f "$entry" ]
echo r | short; check "asks, removes" [ ! -e "$entry" ]
check "icon removed" [ ! -e "$data/icons/hicolor/scalable/apps/roadside-camera-mod.svg" ]
short --add; check "--add" [ -f "$entry" ]
short --remove; check "--remove" [ ! -e "$entry" ]
mv "$mod" "$top/100% \$mod"; mod="$top/100% \$mod"
short --add
check "odd characters in the folder name" has "$entry" "$top/100%% \\\\\$mod/roadside_linux_launcher"
if command -v desktop-file-validate >/dev/null; then check "entry is valid" desktop-file-validate "$entry"; fi

[ $fails = 0 ] && echo "all passed" || { echo "$fails failed"; exit 1; }
