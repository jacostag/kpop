# KPop — KDE Plasma 6 Wayland Selection Bar

Native C++20 / Qt 6 / KF6 / LayerShellQt floating selection toolbar for KDE Plasma 6 on Wayland, with persistent `libei` + `xdg-desktop-portal` RemoteDesktop key injection and live-reloaded JSON configuration.

## How It Works on Plasma 6 Wayland

1. **Zero-Polling Selection Detection**: `SelectionMonitor` subscribes to `KSystemClipboard::changed(QClipboard::Selection)` (`KF6::GuiAddons`), using Wayland's `ext-data-control-v1` protocol natively.
2. **Wayland-Safe Cursor Positioning**: The KWin 6 script (`kwin-helper`) relays `workspace.cursorPos` and the active window's `resourceClass` to `org.kde.kpop` `/KPop` over D-Bus.
3. **Non-Focus-Stealing Floating Bar**: `qml/PopBar.qml` runs on `LayerShellQt::Window` (`LayerOverlay` or `LayerTop`) with `KeyboardInteractivityNone`, keeping focus in your editor so highlighted text stays selected.
4. **Native Wayland Paste-Back (`libei`)**: `EiKeyInjector` connects lazily on first Cut/Paste/Replace via `org.freedesktop.portal.RemoteDesktop` (`persist_mode = 2`) and saves the `restore_token` in `~/.config/kpop/portal-token` so Plasma only prompts once. If declined or unavailable, it falls back cleanly to clipboard + `KNotification`.

## Build & Install

```bash
chmod +x install.sh uninstall.sh
./install.sh
```

Or build and run unit tests manually:

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build --parallel
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

## Customizing Settings & Actions

Edit `~/.config/kpop/extensions.json` — `kpop` watches this file with `QFileSystemWatcher` and reloads settings and actions automatically when saved:

- `searchEngineUrl`: URL template using `{{QUERY}}` (default: DuckDuckGo).
- `trigger`: `autoPopupEnabled`, `debounceMs`, `minChars`, `maxChars`, `shortcutFallback`, `dismissTimeoutMs`.
- `wayland`: `layerLevel` (`overlay` | `top`), `cursorOffsetY`, `popupTheme` (`system` | `breeze-dark` | `breeze-light`), `pasteBackend` (`libei` | `ydotool` | `wlcopy`).
- `excludedWindowClasses`: KWin `resourceClass` names where auto-popup is suppressed (default: KeePassXC, Konsole, Bitwarden).
- `actions`: Enable/disable built-in actions or add custom `url`, `transform`, `shell`, `krunner`, or `klipper` entries.

See `examples/extensions.examples.json` and `examples/scripts/` (also copied to `~/.config/kpop/examples/`) for ready-to-use search presets and custom shell actions (Base64 decode, URL encode, Sort Lines, Arch Wiki, Open in Kate).

## Troubleshooting

- Service status: `systemctl --user status kpop.service`
- Live logs: `journalctl --user -u kpop.service -f`
- Verify D-Bus object: `qdbus6 org.kde.kpop /KPop`
- Reset saved RemoteDesktop portal token: `rm -f ~/.config/kpop/portal-token && systemctl --user restart kpop.service`
