# aur-automation Specification

## Purpose

Automates generating, checksum-verifying, and optionally publishing the `kpop-bin` AUR package metadata (`PKGBUILD` and `.SRCINFO`) whenever a GitHub Release is published.

## Requirements

### Requirement: Release workflow generates verified kpop-bin PKGBUILD and .SRCINFO
The release workflow SHALL update `packaging/arch-bin/PKGBUILD` with the release version, the GitHub Release tarball URL, and the real SHA-256 extracted from `SHA256SUMS.txt`, and SHALL generate a matching `.SRCINFO` file without `SKIP` checksums.

#### Scenario: Release produces valid AUR metadata artifact
- **WHEN** the `aur` job runs after the `release` job publishes a version `vX.Y.Z`
- **THEN** it produces `PKGBUILD` and `.SRCINFO` containing `pkgver=X.Y.Z`, the matching `sha256sums` value for `kpop-X.Y.Z-linux-x86_64.tar.gz`, and uploads both as a workflow artifact

### Requirement: AUR push is secret-gated and respects release immutability
The release workflow SHALL push the generated `kpop-bin` files to `aur.archlinux.org/kpop-bin.git` only when `AUR_SSH_PRIVATE_KEY` is configured and a release was newly published or `rebuild_existing` is `true`.

#### Scenario: Missing AUR secret skips push gracefully
- **WHEN** `AUR_SSH_PRIVATE_KEY` is empty or not configured
- **THEN** the `aur` job skips the `git push` step, logs a clear message, and completes successfully

#### Scenario: Already published release skips push unless rebuild_existing is true
- **WHEN** the target release tag already exists as a published release and `rebuild_existing` is `false`
- **THEN** the `aur` job does not push to `aur.archlinux.org/kpop-bin.git`

#### Scenario: Configured secret pushes kpop-bin update
- **WHEN** `AUR_SSH_PRIVATE_KEY` is configured and a new release `vX.Y.Z` is published (or `rebuild_existing` is `true`)
- **THEN** the `aur` job commits `PKGBUILD` and `.SRCINFO` with message `Update kpop-bin to vX.Y.Z` and pushes to `aur.archlinux.org/kpop-bin.git`
