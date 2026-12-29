# Design

## Context

See `proposal.md` for motivation and scope. Current state from `graphify-out/GRAPH_REPORT.md` and repo files:
- `CMakeLists.txt` defines `project(kpop VERSION 0.2.0 LANGUAGES CXX)` and installs `kpop`, `org.kde.kpop.desktop`, `org.kde.kpop.svg`, `config/extensions.json`, `config/actions`, and `kwin-helper/` (`kwin-kpop-cursor-bridge`).
- `.github/workflows/ci.yml` runs a single `test` job (Arch container, CTest smoke test) on PRs to `main` and `workflow_dispatch`.
- `.github/workflows/release.yml` runs `test` → parallel `arch` (tarball + nFPM `kpop-bin` + `makepkg` `kpop`), `fedora` (nFPM RPM), `debian` (nFPM DEB) → `release` (`gh release create/upload` with `SHA256SUMS.txt` and `CHANGELOG.md` notes). `nfpm` v2.43.1 is downloaded via `curl` without checksum verification.
- `packaging/arch-bin/PKGBUILD` currently has a local filename `source=("kpop-${pkgver}-linux-x86_64.tar.gz")` and `sha256sums=('SKIP')`.
- No `flake.nix`, `CONTRIBUTING.md`, `SECURITY.md`, or `.github/ISSUE_TEMPLATE/` exist yet.

## Goals / Non-Goals

**Goals:**
- Keep `CMakeLists.txt` as the single source of truth for KPop's version across `flake.nix` and `release.yml`.
- Make AUR publishing zero-risk before credentials exist (always generate and validate `PKGBUILD` + `.SRCINFO`; push only when `AUR_SSH_PRIVATE_KEY` is present on a published release).
- Catch workflow, shell script, and Nix regressions automatically on PRs.
- Keep `README.md` clean, concise, and aligned with `v0.2.0` + `nevi`'s structure without breaking existing `<picture>` light/dark screenshots and demo GIFs.

**Non-Goals:**
- No C++/QML runtime changes.
- No AppImage, Flatpak, or Snap packaging (see `proposal.md`).
- No `aarch64-linux` Nix target or Home Manager module.
- No automated push for source AUR package `kpop`.

## Decisions

1. **Single-arch Nix flake (`x86_64-linux`) using `nixpkgs/nixos-unstable` + `kdePackages`**
   - *Rationale:* Mirrors `nevi`'s `flake.nix` simplicity, gets current Qt 6 / KF6 / `layer-shell-qt` / `kirigami` packages, and parses `VERSION` directly from `CMakeLists.txt` via `builtins.match`.
   - *Alternative considered:* Hardcoding version in `flake.nix` — rejected because it creates another file to bump on every release.
   - *Note:* Use `kdePackages.wrapQtAppsHook` so QML imports (`Kirigami`, `QtQuick.Controls`, `org.kde.desktop` style) resolve cleanly under `nix run`.

2. **AUR `kpop-bin` job runs after `release` using `SHA256SUMS.txt` from the published release**
   - *Rationale:* Running `aur` with `needs: [release]` guarantees the tarball URL (`https://github.com/jacostag/kpop/releases/download/v${VERSION}/kpop-${VERSION}-linux-x86_64.tar.gz`) is already live and downloadable before anyone installs from AUR.
   - *Idempotency:* `release` writes a job output `published=true|false` (true when creating a new release, editing a draft, or when `rebuild_existing == true`). `aur` checks that output before pushing.
   - *`.SRCINFO` generation:* Runs `makepkg --printsrcinfo` as a non-root user inside an `archlinux:latest` container (same pattern as the existing `arch` job) and fails if `sha256sums` contains `SKIP`.
   - *Secret gating:* If `AUR_SSH_PRIVATE_KEY` is empty, skip the SSH clone/commit/push cleanly and log a notice; still upload `PKGBUILD` and `.SRCINFO` as a workflow artifact.
   - *Alternative considered:* Updating `packaging/arch-bin/PKGBUILD` via a third-party GitHub Action (`KSXGitHub/github-actions-deploy-aur`) — rejected in favor of a short, auditable `bash` + `ssh`/`git` step with zero extra action supply-chain risk.

3. **CI split into 3 parallel jobs (`lint`, `test`, `nix`)**
   - *Rationale:* Fast feedback — `lint` (`actionlint` + `shellcheck`) finishes in seconds, `test` keeps existing Arch CTest smoke test, `nix` runs `nix flake check && nix build --no-link` via `DeterminateSystems/nix-installer-action` + `DeterminateSystems/magic-nix-cache-action`.
   - *Alternative considered:* Running `actionlint` inside the Arch `test` container — rejected because a separate `ubuntu-latest` job starts much faster and doesn't wait on `pacman -Syu`.

4. **Pinned `NFPM_SHA256` environment variable in `release.yml`**
   - *Rationale:* Single `env.NFPM_SHA256` alongside `env.NFPM_VERSION` verifies `nfpm_${NFPM_VERSION}_Linux_x86_64.tar.gz` via `echo "${NFPM_SHA256}  /tmp/nfpm.tar.gz" | sha256sum -c -` in `arch`, `fedora`, and `debian` before extracting.

5. **Preserve existing `README.md` screenshots and custom actions while adding `nevi`-style structure**
   - *Rationale:* Keeps all existing Light/Dark `<picture>` assets intact while adding badges, ToC, a concise **Why KPop** table, collapsible `<details>` build deps, Update/Uninstall commands, Nix/AUR install snippets, and explicit notes on unsupported sandboxed formats.

## Risks / Trade-offs

- **[Risk] Nix Qt6/KF6 build time in CI** → Mitigation: Use `magic-nix-cache-action` and run `nix` in parallel with `test` and `lint`.
- **[Risk] `flake.lock` drift or upstream `nixos-unstable` breakage** → Mitigation: Commit `flake.lock` once generated and let CI catch regressions before merge.
- **[Risk] `packaging/arch-bin/PKGBUILD` URL change breaks local offline `makepkg`** → Mitigation: Document that `arch-bin/PKGBUILD` targets the GitHub Release tarball URL; the `arch` CI job already uses `nfpm` for `kpop-bin` and `packaging/arch/PKGBUILD` for source builds.
- **[Risk] AUR push fails if `aur.archlinux.org` SSH host key or repo doesn't exist yet** → Mitigation: Use `ssh-keyscan -t ed25519 aur.archlinux.org` and gate push on `secrets.AUR_SSH_PRIVATE_KEY != ''`.
- **[Risk] GitHub Actions `dependabot` bumps `NFPM_VERSION`? (No, it only bumps actions)** → When manually bumping `NFPM_VERSION`, update `NFPM_SHA256` in the same commit; `sha256sum -c` enforces it.

## Open Questions

- None (all scope and behavioral decisions were locked during exploration).
