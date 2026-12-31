#!/usr/bin/env bash
# Automated installer for KPop on Arch / CachyOS (KDE Plasma 6 Wayland)
set -euo pipefail

APP_BIN="kpop"
PREFIX="${HOME}/.local"
CONFIG_DIR="${HOME}/.config/${APP_BIN}"
AUTOSTART_DIR="${HOME}/.config/autostart"
KWIN_SCRIPT_ID="kwin-${APP_BIN}-cursor-bridge"

PACKAGES=(
  base-devel
  cmake
  ninja
  extra-cmake-modules
  pkgconf
  qt6-base
  qt6-declarative
  layer-shell-qt
  kguiaddons
  kglobalaccel
  knotifications
  kconfig
  kstatusnotifieritem
  kwindowsystem
  kirigami
  qqc2-desktop-style
  libei
)

echo "==> [1/5] Checking build & Wayland dependencies"
MISSING=()
for pkg in "${PACKAGES[@]}"; do
  if ! pacman -Q "$pkg" >/dev/null 2>&1; then
    MISSING+=("$pkg")
  fi
done
if [[ ${#MISSING[@]} -gt 0 ]]; then
  sudo pacman -S --needed "${MISSING[@]}"
else
  echo "    All required Arch/CachyOS packages are already installed."
fi

echo "==> [2/5] Configuring & compiling Qt 6 / KF6 / LayerShellQt / libei binary"
cmake -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=OFF \
  -DCMAKE_INSTALL_PREFIX="${PREFIX}"
cmake --build build --parallel
cmake --install build --strip

echo "==> [3/5] Installing user configuration"
mkdir -p "${CONFIG_DIR}"
if [[ ! -f "${CONFIG_DIR}/extensions.json" ]]; then
  cp -f config/extensions.json "${CONFIG_DIR}/extensions.json"
else
  echo "    Keeping existing ${CONFIG_DIR}/extensions.json (reference copy at ${PREFIX}/share/kpop/extensions.json)"
fi

echo "==> [4/5] Installing & enabling Plasma 6 KWin cursor bridge"
kpackagetool6 --type=KWin/Script -u kwin-helper 2>/dev/null || \
  kpackagetool6 --type=KWin/Script -i kwin-helper
kwriteconfig6 --file kwinrc --group Plugins --key "${KWIN_SCRIPT_ID}Enabled" true
qdbus6 org.kde.KWin /KWin reconfigure

echo "==> [5/5] Enabling XDG autostart and launching KPop"
systemctl --user disable --now "${APP_BIN}.service" 2>/dev/null || true
rm -f "${HOME}/.config/systemd/user/${APP_BIN}.service"
mkdir -p "${AUTOSTART_DIR}"
cp -f "build/org.kde.${APP_BIN}.desktop" "${AUTOSTART_DIR}/org.kde.${APP_BIN}.desktop"
pkill -x "${APP_BIN}" 2>/dev/null || true
nohup "${PREFIX}/bin/${APP_BIN}" >/dev/null 2>&1 &

echo ""
echo "KPop is installed and running on Plasma 6 Wayland."
echo "Highlight text in any non-excluded window or press Meta+Shift+Space to summon the bar."
echo "Custom actions are stored per file under: ${CONFIG_DIR}/actions/ (hot-reloaded automatically)."
