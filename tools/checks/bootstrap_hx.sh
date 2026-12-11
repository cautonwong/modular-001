#!/usr/bin/env bash
# Bootstrap and verify the pinned `hx` binary.
#
# The firmware build must not use an unverified schema compiler. This script is
# the single place that checks the binary against `tools/hx_release.txt` and the
# checked-in `.sha256` sidecar, and the only place that installs a new one.
#
#   bootstrap_hx.sh --check                 verify the checked-in binary
#   bootstrap_hx.sh --build <eureka-dir>    build the pinned commit, then install
#   bootstrap_hx.sh --install <binary>      install a built binary, then verify
#   bootstrap_hx.sh --self-check            prove the tamper and pin negatives
#
# Exit codes: 0 verified, 1 mismatch or usage, 2 missing input.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
manifest="$root/tools/hx_release.txt"
binary="$root/.local/linux-x86_64/bin/hx"
sidecar="$root/.local/linux-x86_64/bin/hx.sha256"

manifest_value() {
    local key="$1" value
    value="$(sed -n "s/^${key}=//p" "$manifest")"
    printf '%s\n' "${value%%$'\n'*}"
}

sha_of() {
    sha256sum "$1" | awk '{print $1}'
}

fail() {
    echo "bootstrap_hx: $*" >&2
    exit 1
}

check() {
    [ -f "$manifest" ] || { echo "bootstrap_hx: missing $manifest" >&2; exit 2; }
    [ -f "$binary" ] || { echo "bootstrap_hx: missing $binary" >&2; exit 2; }
    [ -f "$sidecar" ] || { echo "bootstrap_hx: missing $sidecar" >&2; exit 2; }
    local expected actual recorded
    expected="$(manifest_value sha256)"
    [ -n "$expected" ] || fail "manifest has no sha256"
    actual="$(sha_of "$binary")"
    recorded="$(awk '{print $1}' "$sidecar")"
    [ "$actual" = "$expected" ] || fail "binary sha256 $actual != manifest $expected"
    [ "$actual" = "$recorded" ] || fail "binary sha256 $actual != sidecar $recorded"
    local commit tools_version
    commit="$(manifest_value eureka_commit)"
    tools_version="$(manifest_value rustc)"
    [ -n "$commit" ] || fail "manifest has no eureka_commit"
    [ -n "$tools_version" ] || fail "manifest has no rustc"
    echo "bootstrap_hx: ok sha256=$actual eureka=$commit rustc=$tools_version"
}

install() {
    local built="$1"
    [ -f "$built" ] || { echo "bootstrap_hx: missing $built" >&2; exit 2; }
    mkdir -p "$(dirname "$binary")"
    cp "$built" "$binary"
    chmod +x "$binary"
    ( cd "$(dirname "$binary")" && sha256sum hx > hx.sha256 )
    check
}

build() {
    local repo="$1"
    [ -d "$repo" ] || { echo "bootstrap_hx: missing $repo" >&2; exit 2; }
    local pinned head
    pinned="$(manifest_value eureka_commit)"
    head="$(git -C "$repo" rev-parse HEAD)"
    if [ "$head" != "$pinned" ]; then
        fail "eureka HEAD $head is not the pinned commit $pinned"
    fi
    local target
    target="${HX_CARGO_TARGET_DIR:-$(mktemp -d)}"
    ( cd "$repo/rust/app" && CARGO_TARGET_DIR="$target" cargo build --release --locked -q )
    install "$target/release/hx"
}

self_check() {
    local tmp
    tmp="$(mktemp -d)"
    trap 'rm -rf "$tmp"' RETURN
    mkdir -p "$tmp/.local/linux-x86_64/bin" "$tmp/tools"
    cp "$manifest" "$tmp/tools/hx_release.txt"
    cp "$binary" "$tmp/.local/linux-x86_64/bin/hx"
    cp "$sidecar" "$tmp/.local/linux-x86_64/bin/hx.sha256"
    if ! "$0" --root "$tmp" --check >/dev/null; then
        echo "bootstrap_hx self-check failed: a valid tree was rejected" >&2
        exit 1
    fi
    printf 'x' >> "$tmp/.local/linux-x86_64/bin/hx"
    if "$0" --root "$tmp" --check >/dev/null 2>&1; then
        echo "bootstrap_hx self-check failed: a corrupted binary passed" >&2
        exit 1
    fi
    cp "$binary" "$tmp/.local/linux-x86_64/bin/hx"
    sed -i 's/^sha256=.*/sha256=0000/' "$tmp/tools/hx_release.txt"
    if "$0" --root "$tmp" --check >/dev/null 2>&1; then
        echo "bootstrap_hx self-check failed: a wrong pin passed" >&2
        exit 1
    fi
    echo "bootstrap_hx self-check ok: valid, tampered binary and wrong pin behave" >&2
}

command="${1:---check}"
case "$command" in
    --check) check ;;
    --install) install "${2:?--install needs a binary path}" ;;
    --build) build "${2:?--build needs a eureka checkout}" ;;
    --self-check) check >/dev/null; self_check ;;
    --root)
        shift
        root="$1"
        manifest="$root/tools/hx_release.txt"
        binary="$root/.local/linux-x86_64/bin/hx"
        sidecar="$root/.local/linux-x86_64/bin/hx.sha256"
        check
        ;;
    *) fail "unknown argument $command" ;;
esac
