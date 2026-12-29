# Contributing to KPop

Thanks for helping improve **KPop**. Keep changes focused and small.

## Development Setup

You can install build dependencies from [README.md](README.md#build--install-from-source) or enter a Nix dev shell:

```bash
nix develop
```

Build and run the smoke test:

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure -V
```

## Checks Before Opening a PR

- Run `ctest` above and confirm `kpop_smoke_test` passes.
- If you edit workflows or shell scripts, run:
  ```bash
  actionlint .github/workflows/*.yml
  shellcheck install.sh uninstall.sh
  ```
- Match existing formatting (2-space indentation, C++20, Qt 6 / KF6 conventions).
- Update `CHANGELOG.md` only in release commits (plain English, user-facing changes).
