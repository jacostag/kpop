# Changelog

All notable changes to **KPop** are documented in this file.

## [v0.4.0] - 2026-12-29

### Added
- **CLI & D-Bus Controls**: You can now control the running KPop daemon from scripts, keybinds, or other tools using CLI flags (`--trigger`, `--trigger-text`, `--dismiss`, `--toggle`, `--enable`, `--disable`, `--reload`, `--run`, `--run-text`, `--quit`) or session D-Bus calls.

## [v0.3.0] - 2026-12-29

### Added
- **Nix Flake & AUR Packaging**: Added a Nix flake (`nix build` / `nix develop`) and automated `kpop-bin` AUR release updates.

### Changed
- **Refreshed Docs & Checks**: Reorganized the README with clearer install, update, and uninstall steps, and added automated checks for workflows and shell scripts.

### Fixed
- **Safer Custom Shell Actions**: Shell commands now pass selected text exclusively through `$KPOP_TEXT` (removing raw `{{TEXT}}` substitution) and automatically time out after 30 seconds if a command hangs.

## [v0.2.0] - 2026-12-27

### Added
- **Smart Popup Menu & Overflow**: The floating bar now shows up to 7 actions and tucks any extra actions into the new **⋮** menu, along with quick options to exclude the current app or open Settings.
- **Custom Action Tools**: Adding or editing custom actions now includes an icon picker, ready-made presets (Wrap Quotes, Backticks, Translate URL, Open in Terminal), a live **Test** box to check your regex and output, and a confirmation prompt before deleting.
- **Wayland & Input Status**: Moved LayerShell level and paste-back backend settings into **General → Wayland & Input** with a live status indicator showing whether your paste-back method is ready.
- **Action Icons & Real Live Preview**: Every action in Settings now shows its icon, reorder arrows disable automatically at the top/bottom of each section, and the Appearance preview mirrors your actual enabled actions.

### Changed
- **Smarter Auto-Dismiss**: The floating bar now closes automatically when you switch windows or move the pointer far away (while not hovering over it).
- **Native Plasma Look**: The popup bar now follows your Plasma accent color, adds subtle translucency with compositor blur-behind, and shows hover tooltips for abbreviated button labels.
- **More Reliable Custom Commands**: Shell actions now run in the background without freezing the bar, alert you if a command fails, and keep intentional leading indentation when replacing text.
- **Cleaner Controls**: Inactive trigger options are now dimmed when automatic triggers are turned off.
- **Streamlined Packaging**: Switched Linux binary packages (Arch `-bin`, Fedora RPM, and Debian/Ubuntu DEB) to declarative nFPM packaging with cleaner automated checks.

## [v0.1.5] - 2026-12-14

### Added
- **Check for Updates**: Added an Updates section in Settings to check GitHub for newer versions and open the release page with one click.
- **Built-in Custom Action Examples**: Ready-to-use example custom actions are now included out of the box, with each custom action saved in its own file for easier editing and sharing.

### Changed
- **Native KDE Settings Design**: Rebuilt the Settings window to follow native KDE Plasma 6 styling and removed the redundant bottom config bar.
- **Simpler Autostart**: Replaced the background systemd service with standard Plasma desktop autostart — no manual service setup required.
- **Lower Memory Usage**: The popup bar is lighter while idle, and closing the Settings window now releases its memory completely.
- **Cleaner, Smaller Releases**: Release packages now ship smaller, stripped binaries with `SHA256SUMS.txt` checksums included.

### Fixed
- **Popup Positioning**: Centered the floating toolbar directly above your selected text instead of up and to the left.

## [v0.1.4] - 2026-12-10

### Added
- **Custom Breeze App Icon (`org.kde.kpop.svg`)**: Native `128×128` vector icon depicting KPop's floating selection pill toolbar over highlighted text, installed to `hicolor/scalable/apps/` and used across Kickoff, KRunner, Settings, and Plasma notifications.
- **Theme-Aware Pill Tray Icons**: Four dedicated `22×22` SVGs (`Enabled` & `Disabled` × `Light` & `Dark`) with live Plasma palette detection (`QEvent::ApplicationPaletteChange`) so the tray icon switches automatically with your Plasma theme.
- **Automated CI Smoke Tests**: Added `--smoke-test` CLI mode and `ctest` target (`kpop_smoke_test`) wired into `.github/workflows/ci.yml` and as a `test` gate before packaging in `.github/workflows/release.yml`.
- **10-Second Framed Demo GIFs**: Added Light & Dark `<picture>` looping demo GIFs in `README.md`.

## [v0.1.3] - 2026-12-10

### Added
- **Edit Custom Actions**: Added an **Edit** button in **Settings → Actions** to modify existing custom actions in place.
- **Multi-Monitor & Screen-Edge Clamping**: Binds `PopBar` to the cursor's active `QScreen`, clamps to screen-local `availableGeometry()`, and flips below the cursor near the top screen edge.
- **New Smart Detectors & Transforms**: Added **Unix Timestamp → Date**, **Minify JSON**, **URL Decode**, and **URL Encode** (with `v2 → v3` config migration).
- **License**: Added `GPL-3.0-or-later` `LICENSE` file.

### Fixed
- **Dark-Mode SVG Icon Tinting**: Added `TintedIconProvider` (`image://kpop-icon/...`) so `M↓`, `+?`, and `⋮` tint cleanly on Breeze Dark and Custom popup themes.
- **Shutdown Crash (`SIGSEGV`)**: Removed duplicate `QMenu` deletion in `TrayController::~TrayController()` (already owned by `KStatusNotifierItem`).

## [v0.1.2] - 2026-12-10

### Fixed
- **KWin Script Upgrade Reload**: Unloads and reloads `kwin-kpop-cursor-bridge` on startup (`unloadScript` → `reconfigure` → `Scripting.start`) so package upgrades immediately activate the updated KWin JS without relogging.

### Changed
- Added Breeze Dark (`*_dark.png`) screenshots and Light/Dark `<picture>` support in `README.md`.

## [v0.1.1] - 2026-12-10

### Fixed
- **Mouse Shake Trigger**: Moved cursor-shake reversal detection into KWin 6 JS (`kwin-kpop-cursor-bridge`), added `"EnabledByDefault": true`, and auto-enabled/configured the KWin bridge via `KF6::ConfigCore`.

## [v0.1.0] - 2026-12-10

### Added
- Initial public release of **KPop** — native C++20 / Qt 6 / KF6 / LayerShellQt floating selection toolbar for KDE Plasma 6 Wayland with persistent `libei` RemoteDesktop paste-back, Klipper D-Bus fallback, native Breeze Settings window, system tray icon, Allow/Exclusion Rules, custom actions, global shortcut recorder, mouse shake trigger, and multi-distro Linux packages (Arch, Arch `-bin`, Fedora RPM, Debian/Ubuntu DEB, `tar.gz`).
