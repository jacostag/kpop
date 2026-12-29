# Proposal

## Why

KPop already ships `.deb`, `.rpm`, Arch (`kpop` / `kpop-bin`), and `.tar.gz` releases via `nfpm` and GitHub Actions, but Nix users have no flake, `kpop-bin` is not published to the AUR automatically on release, CI does not lint workflows/scripts (`actionlint` / `shellcheck`), and the repository lacks the polished README and community docs seen in projects like `anthonyamaro15/nevi`.

## What Changes

- Add a root `flake.nix` exposing `packages.x86_64-linux.default` and `devShells.x86_64-linux.default` with version derived from `CMakeLists.txt`, and verify it in CI (`nix flake check` / `nix build`).
- Add an `aur` job to `.github/workflows/release.yml` for **`kpop-bin` only**: updates `packaging/arch-bin/PKGBUILD` with the release version and real SHA-256 from `SHA256SUMS.txt`, generates and validates `.SRCINFO`, and pushes to `aur.archlinux.org/kpop-bin.git` only when `AUR_SSH_PRIVATE_KEY` is configured on a newly published (or `rebuild_existing`) release.
- Pin the SHA-256 checksum for the downloaded `nfpm` tarball in `.github/workflows/release.yml`.
- Add an `actionlint` + `shellcheck` lint job to `.github/workflows/ci.yml`.
- Upgrade `README.md` (`nevi`-style): CI / Release / Qt6+KF6 / License badges, compact Table of Contents, brief **Why KPop** comparison table, collapsible `<details>` build dependencies, **Update / Uninstall** section, Nix & AUR install snippets, explicit note on unsupported sandboxed formats (AppImage, Flatpak, Snap), and fixes for `libkf6windowsystem-dev` + `⋮` overflow menu drift.
- Add community files: `CONTRIBUTING.md`, `SECURITY.md`, and `.github/ISSUE_TEMPLATE/bug_report.yml`.
- Add recommended GitHub repository topics (`kde`, `plasma6`, `wayland`, `qt6`, `kf6`, `libei`, `layershellqt`, `clipboard`) as a documented manual/CLI task.

### Non-Goals (Explicitly Out of Scope)

- **AppImage**: deferred due to heavy Qt6/KF6/QML bundling and fragile KWin script/ABI handling.
- **Flatpak & Snap**: excluded because sandboxing blocks `ext-data-control-v1`, `kwinrc` / KWin script installation, and `KGlobalAccel` without wide-open permissions or `classic` confinement.
- **AUR `kpop` (source) auto-push**: excluded (`kpop-bin` only on AUR; GitHub Releases continues attaching the source-built Arch `.pkg.tar.zst`).
- **Nix `aarch64-linux` and Home Manager module**: deferred.

## Capabilities

### New Capabilities
- `nix-packaging`: Reproducible `x86_64-linux` Nix flake package and development shell verified by CI.
- `aur-automation`: Automated `kpop-bin` `PKGBUILD` and `.SRCINFO` generation with real tarball checksums and secret-gated AUR publishing on release.
- `repo-hygiene`: Standardized README structure, accurate docs, community health files, workflow/script linting in CI, and verified release tooling downloads.

### Modified Capabilities
- None (no existing specs under `openspec/specs/`).

## Impact

- New files: `flake.nix`, `CONTRIBUTING.md`, `SECURITY.md`, `.github/ISSUE_TEMPLATE/bug_report.yml`.
- Updated files: `.github/workflows/ci.yml`, `.github/workflows/release.yml`, `packaging/arch-bin/PKGBUILD`, `README.md`.
- External integration (optional, secret-gated): `aur.archlinux.org/kpop-bin.git` via `AUR_SSH_PRIVATE_KEY` repository secret.
- No C++/QML runtime code changes (`src/`, `qml/`, `CMakeLists.txt`, `kwin-helper/` remain untouched).
