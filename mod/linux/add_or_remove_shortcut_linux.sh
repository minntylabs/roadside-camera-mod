#!/bin/sh
# Linux / Steam Deck, optional: adds a "Roadside Camera Mod" shortcut to the
# desktop's app list (GNOME, KDE and others), with an icon, or removes it.
# Run it from the mod's folder; it asks which of the two you want:
#     sh add_or_remove_shortcut_linux.sh
# or, without the question, with --add or --remove.
# The shortcut starts roadside_linux_launcher in this folder, so keep the
# folder where it is (add the shortcut again if you move it).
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

usage() {
    echo "Usage: sh add_or_remove_shortcut_linux.sh [--add | --remove]" >&2
    exit 1
}

case "${1:-}" in
    --add) choice=a ;;
    --remove) choice=r ;;
    "")
        echo "This adds a \"Roadside Camera Mod\" shortcut to your app list, or removes it."
        echo "(The app list is where your other programs are, not the desktop itself.)"
        printf "Type a to add it or r to remove it, then press Enter: "
        read -r choice || choice=""
        ;;
    *) usage ;;
esac

case "$choice" in
    [aA]|[aA][dD][dD]) ;;
    [rR]|[rR][eE][mM][oO][vV][eE])
        rm -f "$desktop" "$icon"
        refresh_icons
        echo "Shortcut removed from your app list."
        exit 0
        ;;
    *)
        echo "Nothing changed."
        exit 1
        ;;
esac

launcher="$dir/roadside_linux_launcher"
if [ ! -f "$launcher" ]; then
    echo "roadside_linux_launcher is missing: keep this script in the mod's folder." >&2
    exit 1
fi
chmod +x "$launcher"   # some unzip tools drop this permission
# A path in quotes on an Exec line: \ " ` $ need a backslash, itself written
# double in these files, and % is written twice.
exec_path=$(printf '%s' "$launcher" | sed 's/[\\"`$]/\\&/g; s/\\/\\\\/g; s/%/%%/g')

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
Exec="$exec_path"
Path=$dir
Icon=roadside-camera-mod
Terminal=false
Categories=Game;
StartupWMClass=steam_proton
DESK
command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database -q "$apps" || true
echo "Shortcut added: look for \"Roadside Camera Mod\" in your app list."
