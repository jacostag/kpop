#!/usr/bin/env bash
set -euo pipefail

mode="${1:-}"

case "${mode}" in
  package)
    packager="${2:?Usage: verify-and-package.sh package <archlinux|rpm|deb> <version> <target>}"
    version="${3:?Usage: verify-and-package.sh package <archlinux|rpm|deb> <version> <target>}"
    target="${4:?Usage: verify-and-package.sh package <archlinux|rpm|deb> <version> <target>}"

    : "${NFPM_VERSION:?NFPM_VERSION must be set}"
    : "${NFPM_SHA256:?NFPM_SHA256 must be set}"

    bin="stage/usr/bin/kpop"
    test -f "${bin}" || { echo "Missing staged binary: ${bin}" >&2; exit 1; }

    file_out=$(file "${bin}")
    grep -q "stripped" <<< "${file_out}"
    if grep -q "not stripped" <<< "${file_out}"; then
      echo "Binary is not stripped" >&2
      exit 1
    fi
    if grep -Eq '\.debug_|\.symtab' < <(readelf -S "${bin}"); then
      echo "Binary has debug/symtab sections" >&2
      exit 1
    fi
    if grep -q "kpop smoke-test" < <(strings "${bin}"); then
      echo "Binary contains smoke-test marker" >&2
      exit 1
    fi

    curl -fsSL -o /tmp/nfpm.tar.gz \
      "https://github.com/goreleaser/nfpm/releases/download/v${NFPM_VERSION}/nfpm_${NFPM_VERSION}_Linux_x86_64.tar.gz"
    echo "${NFPM_SHA256}  /tmp/nfpm.tar.gz" | sha256sum -c -
    tar -xzf /tmp/nfpm.tar.gz -C /usr/local/bin nfpm

    if [[ "${packager}" == "archlinux" ]]; then
      sed -e "s/\${VERSION}/${version}/g" -e "s/^name: kpop$/name: kpop-bin/" nfpm.yaml > /tmp/nfpm.yaml
    else
      sed "s/\${VERSION}/${version}/g" nfpm.yaml > /tmp/nfpm.yaml
    fi
    nfpm package --config /tmp/nfpm.yaml --packager "${packager}" --target "${target}"
    ;;

  verify-installed)
    kpop_bin=$(command -v kpop)
    ldd "${kpop_bin}" | tee /tmp/ldd-check.txt
    if grep -q "not found" /tmp/ldd-check.txt; then
      echo "Missing shared library in ldd output" >&2
      exit 1
    fi

    set +e
    QT_QPA_PLATFORM=offscreen "${kpop_bin}" --run >/dev/null 2>&1
    rc=$?
    set -e
    if [[ "${rc}" -ne 1 ]]; then
      echo "Expected 'kpop --run' to exit 1, got ${rc}" >&2
      exit 1
    fi
    ;;

  *)
    echo "Usage: $0 <package|verify-installed> ..." >&2
    exit 1
    ;;
esac
