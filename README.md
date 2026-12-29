<p align="center">
  <img src="qml/icons/org.kde.kpop.svg" alt="KPop App Icon" width="80" height="80">
</p>

<h1 align="center">KPop — KDE Plasma 6 Wayland Selection Bar</h1>

<p align="center">
  <a href="https://github.com/jacostag/kpop/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/jacostag/kpop/actions/workflows/ci.yml/badge.svg"></a>
  <a href="https://github.com/jacostag/kpop/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/jacostag/kpop"></a>
  <img alt="Qt 6.7+ / KF6" src="https://img.shields.io/badge/Qt%206.7%2B%20%2F%20KF6-Plasma%206%20Wayland-blue">
  <a href="LICENSE"><img alt="License: GPL-3.0-or-later" src="https://img.shields.io/badge/license-GPL--3.0--or--later-green"></a>
</p>

<p align="center">
  Native <strong>C++20 / Qt 6 / KF6 / LayerShellQt</strong> floating selection toolbar for <strong>KDE Plasma 6 on Wayland</strong>, with persistent <code>libei</code> + <code>xdg-desktop-portal</code> RemoteDesktop key injection, a native Breeze Settings window, system tray icon, mouse-shake trigger, and live-reloaded JSON configuration.
</p>

<p align="center">
  <a href="#why-kpop">Why KPop</a> ·
  <a href="#demo">Demo</a> ·
  <a href="#screenshots">Screenshots</a> ·
  <a href="#features">Features</a> ·
  <a href="#installation">Install</a> ·
  <a href="#update--uninstall">Update</a> ·
  <a href="#custom-action-examples">Custom Actions</a> ·
  <a href="#troubleshooting">Troubleshooting</a>
</p>

## Why KPop

| Approach | Wayland native | Zero-polling trigger | Paste-back (`libei`) | Notes |
|---|---|---|---|---|
| Scripts + `ydotool` | Partial | No | Requires daemon/uinput | Brittle positioning and focus stealing |
| Electron / web bars | Heavy | Usually clipboard only | Limited | High idle RAM, non-native styling |
| **KPop** | Yes (`LayerShellQt`) | Yes (`ext-data-control-v1`) | Yes (persistent portal token) | Lightweight C++/Qt6 daemon with on-demand Settings |

### Comparison with PopClip

KPop brings the same instant selection-toolbar workflow to KDE Plasma 6 Wayland as PopClip on macOS.

| Feature | KPop | PopClip |
| :--- | :--- | :--- |
| **Platform** | Linux (KDE Plasma 6 Wayland) | macOS |
| **Price & License** | Free & open source (`GPL-3.0-or-later`) | Paid license (free trial up to 250 actions; also on Setapp) |
| **Trigger Modes** | Highlight, Copy (`Ctrl+C`), Both, Mouse Shake, Global Shortcut | Text highlight, keyboard shortcut |
| **Paste-Back** | Native `libei` + `xdg-desktop-portal` RemoteDesktop (persistent token) | Native macOS accessibility API |
| **Built-in Actions** | Cut, Copy, Paste, Markdown, Count, URL/Search, and overflow `⋮` menu | Cut, Copy, Paste, Search, Open Link, Email, and more |
| **Custom Actions** | Per-file JSON (`~/.config/kpop/actions/`), shell (`$KPOP_TEXT`), URL, KRunner, regex matching, live test box | 300+ extension directory plus custom snippets |
| **App Rules** | Allow/exclusion rules with searchable app picker & quick **Exclude app** menu item | Per-app include/exclude rules |
| **Appearance** | Native Breeze/Kirigami styling, Plasma accent color, blur, custom color overrides | Configurable size, position, and system styling |

## Demo

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/demo_dark.gif">
  <img alt="KPop 10-second Demo" src="docs/screenshots/demo.gif">
</picture>

## Screenshots

### Floating Popup Bar
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/popup-bar_dark.png">
  <img alt="KPop Floating Popup Bar" src="docs/screenshots/popup-bar.png">
</picture>

### Overflow & Quick Actions Menu
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/popup-bar-menu_dark.png">
  <img alt="KPop Overflow and Quick Actions Menu" src="docs/screenshots/popup-bar-menu.png">
</picture>

### Settings — General
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/settings-general_dark.png">
  <img alt="KPop Settings General" src="docs/screenshots/settings-general.png">
</picture>

### Settings — Actions & Custom Actions
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/settings-actions_dark.png">
  <img alt="KPop Settings Actions" src="docs/screenshots/settings-actions.png">
</picture>

### Settings — Appearance & Custom Colors
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/settings-appearance_dark.png">
  <img alt="KPop Settings Appearance" src="docs/screenshots/settings-appearance.png">
</picture>

## Features

- **Zero-Polling Wayland Detection**: Uses `KSystemClipboard` (`ext-data-control-v1`) with Klipper D-Bus fallback (`org.kde.klipper /klipper`).
- **Flexible Trigger Modes**: Text Highlight (Primary Selection), Copy Only (`Ctrl+C`), Both, **Mouse Shake** (Low / Medium / High sensitivity), or **Global Shortcut** (`KGlobalAccel`).
- **Non-Focus-Stealing Floating Bar**: `LayerShellQt` overlay showing up to 7 actions with icon-only Cut, Copy, Paste, Markdown (`M↓`), Count (`+?` inline readout), top floating hover labels, hover-pausable auto-dismiss timer, smart dismiss on window switch or pointer move, and a `⋮` overflow & quick-actions menu (extra actions, **Exclude app**, and **Settings…**).
- **Native Wayland Paste-Back (`libei`)**: Lazy `org.freedesktop.portal.RemoteDesktop` session (`persist_mode = 2`) with a `0600` restore token stored at `~/.config/kpop/portal-token`.
- **System Tray, Rules & Customization**: `KStatusNotifierItem` tray icon (left-click toggles pause/resume, right-click opens Settings), native Kirigami 6 Settings window (launched on demand as a separate process to keep daemon memory low), desktop launcher (`org.kde.kpop.desktop`), custom popup colors with live preview, Allow/Exclusion Rules with searchable app picker, per-file custom actions, manual GitHub update check, and XDG Autostart (`~/.config/autostart/org.kde.kpop.desktop`).

---

## Installation

### Prebuilt Packages (Recommended)

Download the latest packages from **[GitHub Releases (Latest)](https://github.com/jacostag/kpop/releases/latest)**:

#### Arch Linux / CachyOS / EndeavourOS
Install either the source-built package or the `-bin` package:
```bash
sudo pacman -U kpop-*-x86_64.pkg.tar.zst
# or
sudo pacman -U kpop-bin-*-x86_64.pkg.tar.zst
```

#### Fedora KDE
```bash
sudo dnf install ./kpop-*.x86_64.rpm
```

#### Debian Trixie / Ubuntu 25.04+
```bash
sudo apt install ./kpop_*_amd64.deb
```

#### Generic Linux (`tar.gz`)
```bash
sudo tar -C / -xzf kpop-*-linux-x86_64.tar.gz
```
*(Or extract to `~/.local` with `tar --strip-components=1 -C ~/.local -xzf kpop-*-linux-x86_64.tar.gz`.)*

#### AUR (`kpop-bin`, Arch Linux)
Once published to the AUR:
```bash
yay -S kpop-bin
# or
paru -S kpop-bin
```

#### Nix (`x86_64-linux`)

Install permanently into your Nix profile:
```bash
nix profile install github:jacostag/kpop
```

Update or remove later:
```bash
nix profile upgrade kpop
nix profile remove kpop
```

Or run once / enter a development shell without installing:
```bash
nix run github:jacostag/kpop
nix develop github:jacostag/kpop
```

Pin a specific release tag with `github:jacostag/kpop/v0.3.0`. On NixOS, add KPop to `environment.systemPackages` (or `home.packages`) so Plasma can discover the bundled KWin script under `share/kwin/scripts/`.

> **Note on AppImage, Flatpak, and Snap:** These formats are intentionally excluded because KPop integrates directly with the host KDE Plasma 6 Wayland session (`ext-data-control-v1`, `KGlobalAccel`, `kwinrc`, and a KWin 6 script). Sandboxed formats block these hooks without wide-open permissions or `classic` confinement.

#### Start KPop (After Package Install)
Launch **KPop** from the Plasma Application Launcher or run `kpop &`. KPop automatically enables and reloads its KWin 6 cursor bridge on startup, and you can toggle **Autostart** in **Settings → General** (writes `~/.config/autostart/org.kde.kpop.desktop`).

---

### Update & Uninstall

```bash
# Arch / CachyOS / EndeavourOS
sudo pacman -U kpop-*-x86_64.pkg.tar.zst   # update from release
sudo pacman -R kpop                          # or: kpop-bin

# Fedora KDE
sudo dnf upgrade ./kpop-*.x86_64.rpm
sudo dnf remove kpop

# Debian Trixie / Ubuntu 25.04+
sudo apt install ./kpop_*_amd64.deb
sudo apt remove kpop

# Source install
./uninstall.sh
```

---

### Build & Install from Source

<details>
<summary><strong>1. Install Build Dependencies</strong> (Arch, Fedora, Debian/Ubuntu)</summary>

**Arch Linux / CachyOS / EndeavourOS:**
```bash
sudo pacman -S --needed base-devel cmake ninja extra-cmake-modules pkgconf \
  qt6-base qt6-declarative layer-shell-qt kguiaddons kglobalaccel \
  knotifications kconfig kstatusnotifieritem kwindowsystem kirigami \
  qqc2-desktop-style libei
```

**Fedora KDE:**
```bash
sudo dnf install -y gcc-c++ cmake ninja-build extra-cmake-modules pkgconf-pkg-config \
  qt6-qtbase-devel qt6-qtdeclarative-devel layer-shell-qt-devel \
  kf6-kguiaddons-devel kf6-kglobalaccel-devel kf6-knotifications-devel \
  kf6-kconfig-devel kf6-kstatusnotifieritem-devel kf6-kwindowsystem-devel \
  kf6-kirigami-devel kf6-qqc2-desktop-style libei-devel
```

**Debian Trixie / Ubuntu 25.04+:**
```bash
sudo apt update && sudo apt install -y build-essential cmake ninja-build \
  extra-cmake-modules pkg-config qt6-base-dev qt6-declarative-dev \
  liblayershellqtinterface-dev libkf6guiaddons-dev libkf6globalaccel-dev \
  libkf6notifications-dev libkf6config-dev libkf6statusnotifieritem-dev \
  libkf6windowsystem-dev libkirigami-dev libei-dev
```

</details>

#### 2. Compile & Install

**Automated user install (Arch / CachyOS):**
```bash
git clone https://github.com/jacostag/kpop.git
cd kpop
chmod +x install.sh uninstall.sh
./install.sh
```

**General manual build (any distro):**
```bash
git clone https://github.com/jacostag/kpop.git
cd kpop
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build --parallel
cmake --install build
```

Then enable the KWin 6 cursor bridge and start KPop:
```bash
kpackagetool6 --type=KWin/Script -i kwin-helper
kwriteconfig6 --file kwinrc --group Plugins --key kwin-kpop-cursor-bridgeEnabled true
qdbus6 org.kde.KWin /KWin reconfigure
"$HOME/.local/bin/kpop" &
```
Enable **Autostart** in **Settings → General** to launch KPop automatically on Plasma login.

---

## Custom Action Examples

Each custom action is stored as its own JSON file under **`~/.config/kpop/actions/<id>.json`**. You can add or edit them in **Settings → Actions** (with the **Add Custom Action** and **Open Folder** buttons), or drop any `.json` file directly into `~/.config/kpop/actions/` — KPop watches the folder and hot-reloads automatically.

Shell actions receive the highlighted text in the `$KPOP_TEXT` environment variable, and URL actions expand `{{QUERY}}` (URL-encoded) or `{{TEXT}}` (raw).

### 1. Search Arch Wiki (`url` · `open`)
Save as `~/.config/kpop/actions/custom-arch-wiki.json`:
```json
{
  "id": "custom-arch-wiki",
  "name": "Arch Wiki Search",
  "shortLabel": "ArchWiki",
  "category": "custom",
  "enabled": true,
  "iconOnly": false,
  "iconKey": "search",
  "matchRegex": "",
  "executionKind": "url",
  "payload": "https://wiki.archlinux.org/index.php?search={{QUERY}}",
  "outputBehavior": "open"
}
```

### 2. Sort & Deduplicate Multi-Line Text (`shell` · `replace`)
Appears automatically when the selection contains multiple lines:
```json
{
  "id": "custom-sort-lines",
  "name": "Sort Unique Lines",
  "shortLabel": "Sort",
  "category": "custom",
  "enabled": true,
  "iconOnly": false,
  "iconKey": "filter",
  "matchRegex": "[\\s\\S]*\\n[\\s\\S]*",
  "executionKind": "shell",
  "payload": "printf '%s\\n' \"$KPOP_TEXT\" | sort -u",
  "outputBehavior": "replace"
}
```

### 3. Base64 Decode (`shell` · `copy`)
Appears automatically when the selection looks like a Base64 string:
```json
{
  "id": "custom-base64-decode",
  "name": "Base64 Decode",
  "shortLabel": "B64 Dec",
  "category": "custom",
  "enabled": true,
  "iconOnly": false,
  "iconKey": "code",
  "matchRegex": "^[A-Za-z0-9+/]{8,}={0,2}$",
  "executionKind": "shell",
  "payload": "printf '%s' \"$KPOP_TEXT\" | base64 -d",
  "outputBehavior": "copy"
}
```

### 4. Strip Tracking Parameters from URLs (`shell` · `copy`)
```json
{
  "id": "custom-clean-url",
  "name": "Strip Tracking Params",
  "shortLabel": "Clean URL",
  "category": "custom",
  "enabled": true,
  "iconOnly": false,
  "iconKey": "filter",
  "matchRegex": "^https?:\\/\\/.*[?&](utm_|fbclid|gclid)",
  "executionKind": "shell",
  "payload": "python3 -c 'import sys, urllib.parse as u; p=u.urlsplit(sys.argv[1]); q=[(k,v) for k,v in u.parse_qsl(p.query) if not k.startswith((\"utm_\",\"fbclid\",\"gclid\"))]; print(u.urlunsplit((p.scheme,p.netloc,p.path,u.urlencode(q),p.fragment)))' \"$KPOP_TEXT\"",
  "outputBehavior": "copy"
}
```

### 5. Send Selection to Plasma KRunner (`krunner` · `open`)
```json
{
  "id": "custom-krunner",
  "name": "Send to KRunner",
  "shortLabel": "KRunner",
  "category": "custom",
  "enabled": true,
  "iconOnly": false,
  "iconKey": "command",
  "matchRegex": "",
  "executionKind": "krunner",
  "payload": "qdbus6 org.kde.krunner /App query \"$KPOP_TEXT\"",
  "outputBehavior": "open"
}
```

### 6. Open Highlighted File Path in Kate (`shell` · `open`)
```json
{
  "id": "example-open-kate",
  "name": "Open Path in Kate",
  "shortLabel": "Kate",
  "category": "custom",
  "enabled": true,
  "iconOnly": false,
  "iconKey": "folder",
  "matchRegex": "^(~\\/|\\/)([\\w.-]+\\/?)+$",
  "executionKind": "shell",
  "payload": "kate \"$KPOP_TEXT\" >/dev/null 2>&1 &",
  "outputBehavior": "open"
}
```

---

## IPC Controls (CLI & D-Bus)

The running daemon registers `org.kde.kpop` at `/KPop` on the session bus (interface `org.kde.kpop.Daemon`). All commands are fire-and-forget; CLI flags exit `1` if the daemon is not running.

| CLI Flag | D-Bus Method | Behavior |
|---|---|---|
| `kpop --trigger` | `triggerManually()` | Show bar for current selection/clipboard |
| `kpop --trigger-text <text>` | `triggerWithText(text)` | Show bar for `<text>` (bypasses window/length filters) |
| `kpop --dismiss` | `dismiss()` | Hide the bar |
| `kpop --toggle` | `toggleAutoPopup()` | Toggle auto-popup on/off |
| `kpop --enable` / `--disable` | `setAutoPopupEnabled(bool)` | Enable or disable auto-popup |
| `kpop --reload` | `reloadConfig()` | Reload config and custom actions |
| `kpop --run <actionId>` | `runAction(actionId)` | Run action on current text (falls back to selection/clipboard) |
| `kpop --run-text <id> <text>` | `runActionOnText(id, text)` | Run action directly on `<text>` |
| `kpop --settings` | `openSettings()` | Open or raise Settings window |
| `kpop --quit` | `quit()` | Exit the daemon cleanly |

Example using `qdbus6`:
```bash
qdbus6 org.kde.kpop /KPop org.kde.kpop.Daemon.toggleAutoPopup
qdbus6 org.kde.kpop /KPop org.kde.kpop.Daemon.runActionOnText tx-uppercase "hello kde"
```

---

## Troubleshooting

- Run in foreground with live logs: `pkill -x kpop; kpop`
- Open Settings from CLI: `kpop --settings` (or `qdbus6 org.kde.kpop /KPop openSettings`)
- Reset saved RemoteDesktop portal token: `rm -f ~/.config/kpop/portal-token` and restart `kpop`

---

## License

Licensed under the [GNU General Public License v3.0 or later](LICENSE) (`GPL-3.0-or-later`).

Built with the help of AI Google Gemini.
