#!/bin/sh
# Build the player package: build/roadside-camera-mod/ and build/roadside-camera-mod.zip.
# Contents: roadside.exe (settings window, installer and camera), roadside.ini,
# GameCameras.xml (the game's own replay cameras, copied openly; the installer
# puts the mod's markers into the slots it takes), README.txt and
# run_proton.sh, add_launcher.sh and the icon for Linux / Steam Deck players.
set -e
here=$(cd "$(dirname "$0")" && pwd)
root=$(dirname "$here")
out="$root/build/roadside-camera-mod"
sh "$here/companion/build.sh"
# Put the package together in an empty folder: the zip has nothing else in
# it, so no settings or logs of the developer's.
new="$root/build/package/roadside-camera-mod"
rm -rf "$root/build/package" "$out.zip"
mkdir -p "$new"
cp "$here/data/GameCameras.xml" "$new/"
cp "$root/build/roadside.exe" "$here/companion/roadside.ini" "$new/"
cp "$here/companion/run_proton.sh" "$here/companion/reopen.sh" "$new/"
cp "$here/linux/add_launcher.sh" "$here/linux/roadside-camera.svg" "$new/"
# Windows line endings for the text files players open in Notepad.
sed 's/$/\r/' "$here/README_PLAYER.txt" > "$new/README.txt"
# The licence sits at the root of the public repo, in public/ in the private one.
lic="$root/LICENSE"; [ -f "$lic" ] || lic="$root/public/LICENSE"
sed 's/$/\r/' "$lic" > "$new/LICENSE.txt"
sed -i 's/\r*$/\r/' "$new/roadside.ini"
(cd "$root/build/package" && zip -qr "$out.zip" roadside-camera-mod)
# The developer runs the mod from $out: their settings and logs stay as they
# are, everything else (race lines too) goes. Files are deleted, not
# overwritten: a reopen.sh still running keeps its own copy.
mkdir -p "$out"
find "$out" -mindepth 1 -maxdepth 1 ! -name roadside.ini ! -name cameras.ini ! -name game_folder.txt ! -name logs ! -name '*.log' \
    -exec rm -rf {} +
if [ -f "$out/roadside.ini" ]; then rm "$new/roadside.ini"; fi
mv "$new"/* "$out/"
rm -rf "$root/build/package"
echo "package: $out.zip"
