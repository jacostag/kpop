# Tasks

## 1. Nix Flake Packaging

- [x] 1.1 Create `flake.nix` exposing `packages.x86_64-linux.default` (version parsed from `CMakeLists.txt`, wrapped with `kdePackages.wrapQtAppsHook`) and `devShells.x86_64-linux.default`, and verify Nix syntax/structure (or `nix flake check` if `nix` is installed locally).
- [x] 1.2 Add a parallel `nix` job to `.github/workflows/ci.yml` running `nix flake check` and `nix build --no-link` with Nix caching, and verify with `actionlint`.

## 2. AUR `kpop-bin` Automation & Release Hardening

- [x] 2.1 Update `packaging/arch-bin/PKGBUILD` to point `source` at the GitHub Release tarball URL (`https://github.com/jacostag/kpop/releases/download/v${pkgver}/kpop-${pkgver}-linux-x86_64.tar.gz`) and verify `pkgver` matches `CMakeLists.txt`.
- [x] 2.2 Pin `NFPM_SHA256` for `nfpm_${NFPM_VERSION}_Linux_x86_64.tar.gz` in `.github/workflows/release.yml` and verify `sha256sum -c` runs before extracting in `arch`, `fedora`, and `debian` jobs.
- [x] 2.3 Add `published` job output to `release` and add the `aur` job (`needs: [release]`) in `.github/workflows/release.yml` that updates `PKGBUILD` + generates/validates `.SRCINFO` (no `SKIP` checksum), uploads them as an artifact, and pushes to `aur.archlinux.org/kpop-bin.git` only when `AUR_SSH_PRIVATE_KEY` is configured and `published == 'true'`. Verify with `actionlint`.

## 3. CI Linting & Community Health Files

- [x] 3.1 Add a parallel `lint` job to `.github/workflows/ci.yml` running `actionlint` on `.github/workflows/*.yml` and `shellcheck` on `install.sh` and `uninstall.sh`, and run both locally to verify zero warnings/errors.
- [x] 3.2 Add `CONTRIBUTING.md`, `SECURITY.md`, and `.github/ISSUE_TEMPLATE/bug_report.yml` (capturing KPop version, distro, Plasma 6 version, Wayland/trigger backend, and repro steps) and verify valid YAML syntax for the issue template.

## 4. README Polish & Repo Metadata

- [x] 4.1 Update `README.md` (`nevi`-style): add CI / Release / Qt6+KF6 / License badges, compact Table of Contents, concise **Why KPop** comparison table, collapsible `<details>` build dependencies (adding `libkf6windowsystem-dev` to Debian/Ubuntu), Nix flake & AUR `kpop-bin` install snippets, **Update / Uninstall** section, explicit note explaining why AppImage/Flatpak/Snap are excluded, and fix the `⋮` overflow/quick-actions menu description. Verify all local image/link paths exist.
- [x] 4.2 Set GitHub repository topics (`kde`, `plasma6`, `wayland`, `qt6`, `kf6`, `libei`, `layershellqt`, `clipboard`) via `gh repo edit` and verify with `gh repo view`.

## 5. Integration & Validation

- [x] 5.1 Run `actionlint` on `.github/workflows/*.yml` and `shellcheck install.sh uninstall.sh` together and confirm zero errors.
- [x] 5.2 Inspect `git status` and `git diff` to confirm no C++/QML files were touched and unrelated untracked files (`kdropshelf-bin-0.1.4-1-x86_64.pkg.tar.zst`) remain untouched.

## Workflow follow-up

- Optionally add `graphify-out/` to `.gitignore` if you do not want generated graph artifacts tracked.
- Create `kpop-bin` on `aur.archlinux.org` and add `AUR_SSH_PRIVATE_KEY` to GitHub repository secrets when ready to enable live AUR pushes.
- Archive the change with `openspec-archive-change` after implementation and CI verification pass.
