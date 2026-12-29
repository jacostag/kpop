# nix-packaging Specification

## Purpose

Provides a reproducible `x86_64-linux` Nix flake package and development shell for KPop, keeping its version synchronized with `CMakeLists.txt` and verified automatically in CI.

## Requirements

### Requirement: Nix flake exposes x86_64-linux package and dev shell
The repository SHALL provide a root `flake.nix` that exposes `packages.x86_64-linux.default` and `devShells.x86_64-linux.default`. The package version SHALL be derived from `project(kpop VERSION ...)` in `CMakeLists.txt` rather than hardcoded.

#### Scenario: Package builds cleanly on x86_64-linux
- **WHEN** a user runs `nix build` on `x86_64-linux`
- **THEN** the flake builds a Release `kpop` binary and installs desktop, icon, config, and KWin script files under `$out/share/`

#### Scenario: Dev shell provides build dependencies
- **WHEN** a user runs `nix develop` on `x86_64-linux`
- **THEN** the shell includes CMake, Ninja, pkg-config, Qt 6, KF6, LayerShellQt, Kirigami, and libei development dependencies

### Requirement: CI verifies Nix flake evaluation and build
The CI workflow SHALL evaluate and build the Nix flake on pull requests targeting `main` and on manual dispatch.

#### Scenario: Flake check passes in CI
- **WHEN** a pull request modifies repository files targeting `main`
- **THEN** the CI Nix job runs `nix flake check` and `nix build` and fails if evaluation or compilation fails
