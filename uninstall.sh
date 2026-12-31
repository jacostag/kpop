#!/usr/bin/env bash
set -euo pipefail

APP_BIN="kpop"
KWIN_SCRIPT_ID="kwin-${APP_BIN}-cursor-bridge"

echo "==> Stopping KPop and removing autostart entry"
pkill -x "${APP_BIN}" 2>/dev/null || true
rm -f "${HOME}/.config/autostart/org.kde.${APP_BIN}.desktop"
# Clean up legacy systemd user unit if present from older installs
systemctl --user disable --now "${APP_BIN}.service" 2>/dev/null || true
rm -f "${HOME}/.config/systemd/user/${APP_BIN}.service"
systemctl --user daemon-reload 2>/dev/null || true

echo "==> Disabling and removing KWin cursor helper"
kwriteconfig6 --file kwinrc --group Plugins --key "${KWIN_SCRIPT_ID}Enabled" false || true
kpackagetool6 --type=KWin/Script -r "${KWIN_SCRIPT_ID}" 2>/dev/null || true
qdbus6 org.kde.KWin /KWin reconfigure || true

echo "==> Removing installed binary and desktop entry"
rm -f "${HOME}/.local/bin/${APP_BIN}"
rm -f "${HOME}/.local/share/applications/org.kde.${APP_BIN}.desktop"
rm -f "${HOME}/.local/share/icons/hicolor/scalable/apps/org.kde.${APP_BIN}.svg"
rm -rf "${HOME}/.local/share/${APP_BIN}"

echo "Done. User configuration remains in ~/.config/${APP_BIN} if you want to keep your actions."
