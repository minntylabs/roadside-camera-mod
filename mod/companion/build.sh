#!/bin/sh
# Build the Windows companion programs with mingw-w64 (static, no DLLs needed).
set -e
cd "$(dirname "$0")"
out=../../build
mkdir -p "$out"
CXX=${CXX:-x86_64-w64-mingw32-g++}
WINDRES=${WINDRES:-x86_64-w64-mingw32-windres}
command -v "$WINDRES" >/dev/null || WINDRES=windres   # its name in MSYS2
FLAGS="-O2 -s -static -std=c++17 -Wall"
OBJ="$out/obj"   # compiled fresh every time, several files at once
rm -rf "$OBJ"
mkdir -p "$OBJ"
export CXX FLAGS OBJ
# Tells in the log which build is running (src/version.h).
version=$(git describe --tags --always --dirty 2>/dev/null || echo "unknown version")
echo "#define MOD_VERSION \"$version\"" > "$OBJ/build_version.h"
FLAGS="$FLAGS -I$OBJ"
JOBS=$(( ($(nproc) + 1) / 2 ))
ls src/*.cpp tests/*.cpp | xargs -P "$JOBS" -I{} sh -c '$CXX $FLAGS -c -o "$OBJ/$(basename "$1" .cpp).o" "$1"' _ {}
$WINDRES -I src -o "$OBJ/roadside_res.o" src/roadside.rc   # the icon

# link <program> <flags> <file names without .cpp>
link() {
    exe=$1; extra=$2; shift 2
    objs=""
    for f in "$@"; do objs="$objs $OBJ/$f.o"; done
    $CXX $FLAGS -o "$out/$exe" $objs $extra
}
CORE="gameproc memscan livecam"
INSTALL="modfiles slotconfig slots installer names files gamedir zipread strtable camfile"
LOG="activity logqueue logfiles"
CAMERA="director searchpace searchthread camcheck camsearch gameclock frameclock roadside spots shotplan zoommix roadview gamebalance racepath pathstore style camtype shottype shake shakesearch gamecams carbox carsize camswitch camwatch camtrail"
link probe.exe "" probe carfind $CORE
# roadside.exe: the settings window + camera thread + installer, no console.
link roadside.exe "-mwindows -lws2_32 -lcomctl32 -lcomdlg32" roadside_res roadside_main window giveway focushelp gamewatch win_ui win_slots win_types win_shots proton engine racelines finewait slowsteps version $LOG \
    $CAMERA $INSTALL $CORE
link path_test.exe -lws2_32 path_test racelines gameclock gameproc pathstore racepath spots shotplan zoommix roadview gamebalance style camtype shottype slotconfig slots
link director_test.exe -lws2_32 director_test $CAMERA slotconfig slots camfile $LOG $CORE
link view_test.exe "" view_test racepath shotplan zoommix roadview gamebalance camtype shottype slots
link carbox_test.exe "" carbox_test carbox carsize gamecams camfile slots
link giveway_test.exe "" giveway_test giveway focushelp
link pace_test.exe "" pace_test searchpace frameclock
link log_test.exe "" log_test slowsteps version $LOG
link share_test.exe -lws2_32 share_test pathstore racepath spots shotplan zoommix roadview gamebalance camtype shottype slots
link config_test.exe "" config_test slotconfig slots camtype shottype
link handoff_test.exe "-mwindows" handoff_test proton
link installer_test.exe "" installer_test $INSTALL camtype shottype
cp roadside.ini reopen_linux.sh "$out/"
echo "built $out/probe.exe $out/roadside.exe $out/path_test.exe (+ roadside.ini)"
