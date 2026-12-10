# KPop — KDE Plasma 6 Wayland Selection Bar

Native C++20 / Qt 6 / KF6 / LayerShellQt floating selection toolbar for KDE Plasma 6 on Wayland, with persistent `libei` + `xdg-desktop-portal` RemoteDesktop key injection, a native Breeze Settings window, system tray icon, and live-reloaded JSON configuration.

## Features

- **Zero-Polling Wayland Detection**: Uses `KSystemClipboard` (`ext-data-control-v1`) with Klipper D-Bus fallback (`org.kde.klipper /klipper`).
- **Flexible Trigger Modes**: Text Highlight (Primary Selection), Copy Only (`Ctrl+C`), Both, Mouse Shake (with Low/Medium/High sensitivity), or Global Shortcut (`KGlobalAccel`).
- **Non-Focus-Stealing Floating Bar**: `LayerShellQt` overlay with icon-only Cut, Copy, Paste, Markdown (`M↓`), Count (`+?` inline readout), top floating hover labels, hover-pausable auto-dismiss timer, and a `⋮` Settings button.
- **Native Wayland Paste-Back (`libei`)**: Lazy `org.freedesktop.portal.RemoteDesktop` session (`persist_mode = 2`) with `0600` restore token at `~/.config/kpop/portal-token`.
- **System Tray & Breeze Settings**: `KStatusNotifierItem` tray icon (left-click toggles pause/resume, right-click opens Settings), desktop launcher (`org.kde.kpop.desktop`), custom popup colors with live preview, Allow/Exclusion Rules with app selector, custom actions, and `systemd --user` autostart toggle.

## Build & Install

```bash
chmod +x install.sh uninstall.sh
./install.sh
```

Or build manually:

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build --parallel
cmake --install build
```

## Troubleshooting

- Service status: `systemctl --user status kpop.service`
- Live logs: `journalctl --user -u kpop.service -f`
- Open Settings from CLI: `qdbus6 org.kde.kpop /KPop openSettings`
- Reset saved RemoteDesktop portal token: `rm -f ~/.config/kpop/portal-token && systemctl --user restart kpop.service`
