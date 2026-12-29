# repo-hygiene Specification

## Purpose

Brings KPop's documentation, community health files, CI linting, and release tool downloads up to modern open-source standards matching the polish of `anthonyamaro15/nevi`.

## Requirements

### Requirement: README presents badges, navigation, accurate instructions, and packaging scope
`README.md` SHALL display CI, Release, Qt6/KF6, and License badges, a Table of Contents, a comparison table, collapsible `<details>` build dependencies, Nix and AUR install snippets, an Update / Uninstall section, and an explicit note explaining why AppImage, Flatpak, and Snap are not provided. It SHALL include `libkf6windowsystem-dev` in Debian/Ubuntu build dependencies and describe the `⋮` overflow and quick-actions menu accurately.

#### Scenario: User reads Debian/Ubuntu build instructions
- **WHEN** a user expands the Debian/Ubuntu source build dependencies in `README.md`
- **THEN** `libkf6windowsystem-dev` is listed alongside the other KF6 development packages

#### Scenario: User checks supported package formats
- **WHEN** a user reads the Installation section in `README.md`
- **THEN** they find Arch/AUR (`kpop-bin`), Fedora RPM, Debian/Ubuntu DEB, Nix flake, and generic `tar.gz` instructions plus a brief note on why AppImage, Flatpak, and Snap are excluded

### Requirement: Repository provides community contribution, security, and issue template files
The repository SHALL include `CONTRIBUTING.md`, `SECURITY.md`, and `.github/ISSUE_TEMPLATE/bug_report.yml` with fields for distro, KDE Plasma version, Wayland/KWin details, and reproduction steps.

#### Scenario: User opens a new bug report on GitHub
- **WHEN** a user selects the Bug Report template on GitHub Issues
- **THEN** the form prompts for KPop version, distro, Plasma 6 version, trigger/backend details, and reproduction steps

### Requirement: CI lints workflows and shell scripts
The CI workflow SHALL run `actionlint` on `.github/workflows/*.yml` and `shellcheck` on `install.sh` and `uninstall.sh` on pull requests targeting `main` and manual dispatch.

#### Scenario: Workflow or script lint failure blocks CI
- **WHEN** a pull request introduces an invalid workflow directive or `shellcheck` error in `install.sh` or `uninstall.sh`
- **THEN** the CI lint job fails with diagnostic output

### Requirement: Release workflow verifies pinned nFPM download checksum
Every job in `.github/workflows/release.yml` that downloads the pinned `nfpm` release archive SHALL verify its SHA-256 checksum before extracting the binary.

#### Scenario: Tampered or mismatched nFPM archive fails build
- **WHEN** the downloaded `nfpm` tarball's SHA-256 does not match the pinned checksum in `release.yml`
- **THEN** `sha256sum -c` fails and the job aborts before running `nfpm`
