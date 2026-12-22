#!/bin/sh
# Checks roadside_linux_launcher and add_or_remove_shortcut_linux.sh on
# made-up Steam folders, with a stand-in for Proton and for the pop-up tools.
# Needs no Steam and no game. Usage: sh linux_test.sh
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
