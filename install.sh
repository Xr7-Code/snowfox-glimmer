#!/usr/bin/env bash
# Glimmer Fox - installer (for `snowfox stash` and standalone use)
set -euo pipefail

SRC_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN_DIR="${SNOWFOX_BIN_DIR:-/usr/local/bin}"
APP_DIR="/usr/local/share/applications"

if [[ $EUID -ne 0 ]]; then
    echo "Please run as root: sudo ./install.sh" >&2
    exit 1
fi

# 1. build dependencies and a font
need=()
for p in gcc make libc6-dev libsdl2-dev libsdl2-ttf-dev fonts-dejavu-core; do
    dpkg-query -W -f='${Status}' "$p" 2>/dev/null | grep -q "install ok installed" || need+=("$p")
done
if [[ ${#need[@]} -gt 0 ]]; then
    echo "Installing: ${need[*]}"
    apt-get update -qq
    DEBIAN_FRONTEND=noninteractive apt-get install -y "${need[@]}"
fi

# 2. build and install
make -B -C "$SRC_DIR"
install -D -m 0755 "$SRC_DIR/snowfox-glimmer" "$BIN_DIR/snowfox-glimmer"

# 3. Rofi entry
mkdir -p "$APP_DIR"
cat > "$APP_DIR/snowfox-glimmer.desktop" <<DESKTOP
[Desktop Entry]
Name=Glimmer Fox
Comment=Collect crystals, light up the dark (1-4 players)
Exec=$BIN_DIR/snowfox-glimmer --fullscreen
Icon=applications-games
Type=Application
Categories=Game;
Keywords=glimmer;fox;game;
DESKTOP
chmod 0644 "$APP_DIR/snowfox-glimmer.desktop"
echo "Installed. Start with: snowfox glimmer  (or Rofi: Glimmer Fox)"
