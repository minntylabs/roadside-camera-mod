#!/bin/sh
# Linux / Steam Deck: add "Roadside Camera Mod" to the desktop's app list
# (GNOME, KDE and others), with an icon. Run once from the mod's folder:
#     sh add_launcher.sh            (add or update)
#     sh add_launcher.sh --remove   (take it away again)
# The launcher runs roadside.exe in the game's Proton prefix via
# run_proton.sh in this folder, so keep the folder where it is (re-run this
# script if you move it).
set -e
dir=$(cd "$(dirname "$0")" && pwd)
apps=${XDG_DATA_HOME:-$HOME/.local/share}/applications
theme=${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor
icons=$theme/scalable/apps
desktop="$apps/roadside-camera-mod.desktop"
icon="$icons/roadside-camera-mod.svg"

# Desktops trust icon-theme.cache while it is as new as the theme folder, and a file added in a
# subfolder doesn't change that folder's date, so a new icon stays invisible. Rebuild an existing
# cache; otherwise touch the folder, which makes desktops ignore an old cache and look again.
refresh_icons() {
    [ -d "$theme" ] || return 0
    if [ -f "$theme/icon-theme.cache" ]; then
        for tool in gtk-update-icon-cache gtk4-update-icon-cache; do
            if command -v "$tool" >/dev/null 2>&1 && "$tool" -q -f -t "$theme" 2>/dev/null; then
                return 0
            fi
        done
    fi
    touch "$theme" || true
}

if [ "$1" = "--remove" ]; then
    rm -f "$desktop" "$icon"
    refresh_icons
    echo "Launcher removed."
    exit 0
fi

mkdir -p "$apps" "$icons"
cp "$dir/roadside-camera.svg" "$icon"
refresh_icons
# StartupWMClass matches the window Proton opens (class steam_proton), so the dock groups the running
# window under this icon instead of a generic Wine one.
cat > "$desktop" <<DESK
[Desktop Entry]
Type=Application
Name=Roadside Camera Mod
Comment=Replay cameras for Forza Horizon 6
Exec=sh "$dir/run_proton.sh" "$dir/roadside.exe"
Path=$dir
Icon=roadside-camera-mod
Terminal=false
Categories=Game;
StartupWMClass=steam_proton
DESK
command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database -q "$apps" || true
echo "Launcher added: look for \"Roadside Camera Mod\" in your app list."
