#!/usr/bin/env bash
# Automated installer for KPop on Arch / CachyOS (KDE Plasma 6 Wayland)
set -euo pipefail

APP_BIN="kpop"
PREFIX="${HOME}/.local"
CONFIG_DIR="${HOME}/.config/${APP_BIN}"
KWIN_SCRIPT_ID="kwin-${APP_BIN}-cursor-bridge"

PACKAGES=(
  base-devel
  cmake
  ninja
  extra-cmake-modules
  qt6-base
  qt6-declarative
  layer-shell-qt
  kguiaddons
  kglobalaccel
  knotifications
  kcoreaddons
  kstatusnotifieritem
  qqc2-desktop-style
  wl-clipboard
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
  -DCMAKE_INSTALL_PREFIX="${PREFIX}"
cmake --build build --parallel
cmake --install build

echo "==> [3/5] Installing user configuration, custom scripts & examples"
mkdir -p "${CONFIG_DIR}/scripts" "${CONFIG_DIR}/examples"
if [[ ! -f "${CONFIG_DIR}/extensions.json" ]]; then
  cp -f config/extensions.json "${CONFIG_DIR}/extensions.json"
else
  echo "    Keeping existing ${CONFIG_DIR}/extensions.json (reference copy at ${PREFIX}/share/kpop/extensions.json)"
fi
if compgen -G "scripts/*.sh" > /dev/null; then
  cp -f scripts/*.sh "${CONFIG_DIR}/scripts/"
  chmod +x "${CONFIG_DIR}/scripts/"*.sh
fi
cp -rf examples/* "${CONFIG_DIR}/examples/"
if compgen -G "${CONFIG_DIR}/examples/scripts/*.sh" > /dev/null; then
  chmod +x "${CONFIG_DIR}/examples/scripts/"*.sh
fi

echo "==> [4/5] Installing & enabling Plasma 6 KWin cursor bridge"
kpackagetool6 --type=KWin/Script -u kwin-helper 2>/dev/null || \
  kpackagetool6 --type=KWin/Script -i kwin-helper
kwriteconfig6 --file kwinrc --group Plugins --key "${KWIN_SCRIPT_ID}Enabled" true
qdbus6 org.kde.KWin /KWin reconfigure

echo "==> [5/5] Enabling user systemd service"
mkdir -p "${HOME}/.config/systemd/user"
cp -f "systemd/${APP_BIN}.service" "${HOME}/.config/systemd/user/${APP_BIN}.service"
systemctl --user daemon-reload
systemctl --user enable --now "${APP_BIN}.service"

echo ""
echo "KPop is installed and running on Plasma 6 Wayland."
echo "Highlight text in any non-excluded window or press Meta+Shift+Space to summon the bar."
echo "Customize settings & actions in: ${CONFIG_DIR}/extensions.json (reloads automatically on save)."
