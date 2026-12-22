#!/bin/sh
# Build the player package: build/roadside-camera-mod/ and build/roadside-camera-mod.zip.
# Contents: roadside.exe (settings window, installer and camera), roadside.ini,
# GameCameras.xml (the game's own replay cameras, copied openly; the installer
# puts the mod's markers into the slots it takes), README.txt and
# for Linux / Steam Deck players roadside_linux_launcher, reopen_linux.sh,
# add_or_remove_shortcut_linux.sh and the icon. Runs on Linux only (the
# launcher is a Linux program).
set -e
here=$(cd "$(dirname "$0")" && pwd)
root=$(dirname "$here")
out="$root/build/roadside-camera-mod"
sh "$here/companion/build.sh"
sh "$here/linux/launcher/build.sh"
# Put the package together in an empty folder: the zip has nothing else in
# it, so no settings or logs of the developer's.
new="$root/build/package/roadside-camera-mod"
rm -rf "$root/build/package" "$out.zip"
mkdir -p "$new"
cp "$here/data/GameCameras.xml" "$new/"
cp "$root/build/roadside.exe" "$here/companion/roadside.ini" "$new/"
cp "$root/build/roadside_linux_launcher" "$here/companion/reopen_linux.sh" "$new/"
cp "$here/linux/add_or_remove_shortcut_linux.sh" "$here/linux/roadside-camera.svg" "$new/"
# The zip keeps these permissions, so that a double-click runs the launcher.
chmod 755 "$new/roadside_linux_launcher" "$new"/*.sh
# Windows line endings for the text files players open in Notepad.
sed 's/$/\r/' "$here/README_PLAYER.txt" > "$new/README.txt"
# The licence sits at the root of the public repo, in public/ in the private one.
lic="$root/LICENSE"; [ -f "$lic" ] || lic="$root/public/LICENSE"
sed 's/$/\r/' "$lic" > "$new/LICENSE.txt"
sed -i 's/\r*$/\r/' "$new/roadside.ini"
(cd "$root/build/package" && zip -qr "$out.zip" roadside-camera-mod)
# The developer runs the mod from $out: their settings and logs stay as they
# are, everything else (race lines too) goes. Files are deleted, not
# overwritten: a reopen_linux.sh still running keeps its own copy.
mkdir -p "$out"
find "$out" -mindepth 1 -maxdepth 1 ! -name roadside.ini ! -name cameras.ini ! -name game_folder.txt ! -name logs ! -name '*.log' \
    -exec rm -rf {} +
if [ -f "$out/roadside.ini" ]; then rm "$new/roadside.ini"; fi
mv "$new"/* "$out/"
rm -rf "$root/build/package"
echo "package: $out.zip"
