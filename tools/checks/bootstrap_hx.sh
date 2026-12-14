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
# `--build` and `--install` accept a trailing `--repin`: without it a binary
# whose sha256 differs from `tools/hx_release.txt` is refused and the installed
# binary is left untouched, so a failed build cannot leave the tree in a state
# that fails `--check`.
#
# The build remaps the checkout and target paths to fixed prefixes. Rust embeds
# source paths in the binary, so without the remap the same commit built from a
# different directory hashes differently and the pin could never be rebuilt.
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
    local built="$1" repin="${2:-}"
    if [ -n "$repin" ] && [ "$repin" != "--repin" ]; then
        fail "third argument must be --repin (got: $repin)"
    fi
    [ -f "$built" ] || { echo "bootstrap_hx: missing $built" >&2; exit 2; }
    local expected actual
    expected="$(manifest_value sha256)"
    actual="$(sha_of "$built")"
    if [ "$actual" != "$expected" ]; then
        if [ "$repin" != "--repin" ]; then
            fail "built sha256 $actual != manifest $expected; pass --repin to record a new pin"
        fi
        sed -i "s/^sha256=.*/sha256=$actual/" "$manifest"
        echo "bootstrap_hx: repinned $expected -> $actual" >&2
    fi
    mkdir -p "$(dirname "$binary")"
    cp "$built" "$binary"
    chmod +x "$binary"
    ( cd "$(dirname "$binary")" && sha256sum hx > hx.sha256 )
    check
}

build() {
    local repo="$1" repin="${2:-}"
    if [ -n "$repin" ] && [ "$repin" != "--repin" ]; then
        fail "third argument must be --repin (got: $repin)"
    fi
    [ -d "$repo" ] || { echo "bootstrap_hx: missing $repo" >&2; exit 2; }
    local pinned head
    pinned="$(manifest_value eureka_commit)"
    head="$(git -C "$repo" rev-parse HEAD)"
    if [ "$head" != "$pinned" ]; then
        fail "eureka HEAD $head is not the pinned commit $pinned"
    fi
    local target created=0
    if [ -n "${HX_CARGO_TARGET_DIR:-}" ]; then
        target="$HX_CARGO_TARGET_DIR"
    else
        target="$(mktemp -d)"
        created=1
        # set -e makes every failure path exit; the trap keeps the scratch
        # target dir from leaking when cargo, install or check fails.
        cleanup_target="$target"
        trap 'rm -rf "$cleanup_target"' EXIT
    fi
    local cargo_home="${CARGO_HOME:-$HOME/.cargo}"
    ( cd "$repo/rust/app" && \
      CARGO_HOME="$cargo_home" \
      RUSTFLAGS="${RUSTFLAGS:+$RUSTFLAGS }--remap-path-prefix=$repo=/hfp/eureka --remap-path-prefix=$target=/hfp/target --remap-path-prefix=$cargo_home=/hfp/cargo" \
      CARGO_TARGET_DIR="$target" cargo build --release --locked -q )
    install "$target/release/hx" "$repin"
    if [ "$created" = 1 ]; then
        rm -rf "$target"
        trap - EXIT
    fi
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
    # A binary whose sha does not match the pin is refused, and the installed
    # binary is left untouched: a failed build must not break --check.
    cp "$manifest" "$tmp/tools/hx_release.txt"
    mkdir -p "$tmp/tools/checks"
    cp "$0" "$tmp/tools/checks/bootstrap_hx.sh"
    printf 'not the pinned binary\n' > "$tmp/other"
    if "$tmp/tools/checks/bootstrap_hx.sh" --install "$tmp/other" >/dev/null 2>&1; then
        echo "bootstrap_hx self-check failed: a mismatched install was accepted" >&2
        exit 1
    fi
    if ! cmp -s "$binary" "$tmp/.local/linux-x86_64/bin/hx"; then
        echo "bootstrap_hx self-check failed: a refused install overwrote the binary" >&2
        exit 1
    fi
    # W6-D3: only the exact token --repin may overwrite the pin; any other
    # third argument (e.g. --dry-run) must be refused before the sed.
    if "$tmp/tools/checks/bootstrap_hx.sh" --install "$tmp/other" --dry-run >/dev/null 2>&1; then
        echo "bootstrap_hx self-check failed: a non---repin third argument repinned" >&2
        exit 1
    fi
    if ! cmp -s "$manifest" "$tmp/tools/hx_release.txt"; then
        echo "bootstrap_hx self-check failed: a refused dry-run changed the pin" >&2
        exit 1
    fi
    # W6-R2-1(a): the third argument is validated before hashing, so even a
    # binary that already matches the pin is refused with a stray --dry-run.
    cp "$binary" "$tmp/matching"
    if "$tmp/tools/checks/bootstrap_hx.sh" --install "$tmp/matching" --dry-run >/dev/null 2>&1; then
        echo "bootstrap_hx self-check failed: a matching reinstall with --dry-run was accepted" >&2
        exit 1
    fi
    if ! cmp -s "$manifest" "$tmp/tools/hx_release.txt"; then
        echo "bootstrap_hx self-check failed: a matching --dry-run changed the pin" >&2
        exit 1
    fi
    # build() validates before touching the checkout, so a missing repo still
    # reports the argument error.
    if build_out="$("$tmp/tools/checks/bootstrap_hx.sh" --build "$tmp/missing-repo" --dry-run 2>&1)"; then
        echo "bootstrap_hx self-check failed: build accepted a third argument" >&2
        exit 1
    fi
    case "$build_out" in
        *"third argument must be --repin"*) ;;
        *)
            echo "bootstrap_hx self-check failed: build checked the repo before the argument: $build_out" >&2
            exit 1
            ;;
    esac
    echo "bootstrap_hx self-check ok: valid, tampered binary, wrong pin, a refused install that leaves the binary alone, a matching --dry-run install, and the build argument order behave" >&2
}

command="${1:---check}"
case "$command" in
    --check) check ;;
    --install) install "${2:?--install needs a binary path}" "${3:-}" ;;
    --build) build "${2:?--build needs a eureka checkout}" "${3:-}" ;;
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
