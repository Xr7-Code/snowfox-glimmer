#!/usr/bin/env bash
set -euo pipefail
BIN_DIR="${SNOWFOX_BIN_DIR:-/usr/local/bin}"
rm -f "$BIN_DIR/snowfox-glimmer" /usr/local/share/applications/snowfox-glimmer.desktop
echo "Glimmer Fox removed. Your save file (~/.local/share/snowfox-glimmer.save) was kept."
