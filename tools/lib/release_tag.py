#!/usr/bin/env python3
"""Validate or create single-trunk release tags.

Tag format:  rel/<line>/<product>/v<major>.<minor>.<patch>
Checks:
  * tag name matches the strict release pattern (no leading-zero versions);
  * targets/<line>/<product>/product.toml exists in the repository;
  * the target commit resolves to a commit object;
  * the working tree is clean ( --allow-dirty is reserved for self-test ).

`--dry-run` validates and prints the planned tag without creating it.
`--self-check` runs an embedded positive + negative fixture matrix in a
temporary git repository.  Every invocation runs the self-check first so the
CI entry can never silently turn into a scan-only run.
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LINE = re.compile(r"^[a-z0-9_]+$")
PRODUCT = re.compile(r"^[a-z0-9_]+$")
VERSION = re.compile(r"^v(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$")


def git(root: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        ["git", "-C", str(root), *args],
        capture_output=True, text=True, check=False)


def make_tag(line: str, product: str, version: str) -> str:
    normalized = version if version.startswith("v") else f"v{version}"
    return f"rel/{line}/{product}/{normalized}"


def validate_tag(tag: str, root: Path = ROOT, commit: str = "HEAD",
                 allow_dirty: bool = False) -> tuple[list[str], dict[str, str] | None]:
    errors: list[str] = []
    info: dict[str, str] = {"tag": tag, "commit_input": commit}
    if not tag.startswith("rel/"):
        errors.append(f"non-rel/ prefix rejected: {tag!r} must start with 'rel/'")
        return errors, None
    parts = tag.split("/")
    if len(parts) != 4:
        errors.append(
            f"invalid tag format: {tag!r} must be rel/<line>/<product>/v<major>.<minor>.<patch>")
        return errors, None
    _, line, product, version = parts
    if not LINE.match(line) or not PRODUCT.match(product):
        errors.append(f"invalid tag format: {tag!r} has an invalid line or product segment")
    if not VERSION.match(version):
        errors.append(
            f"invalid version: {version!r} must be v<major>.<minor>.<patch> without leading zeros")
    if errors:
        return errors, None

    manifest = root / "targets" / line / product / "product.toml"
    if not manifest.is_file():
        errors.append(
            f"target manifest not found: targets/{line}/{product}/product.toml")
        return errors, None
    info["manifest"] = f"targets/{line}/{product}/product.toml"

    resolved = git(root, "rev-parse", "--verify", f"{commit}^{{commit}}")
    if resolved.returncode != 0:
        errors.append(f"commit cannot be resolved: {commit!r}")
        return errors, None
    info["commit"] = resolved.stdout.strip()

    if not allow_dirty:
        status = git(root, "status", "--porcelain", "--untracked-files=all")
        if status.returncode != 0:
            errors.append("git status failed")
        elif status.stdout.strip():
            dirty = ", ".join(line.split()[-1] for line in status.stdout.splitlines()[:5])
            errors.append(f"working tree is dirty: {dirty}")
    return errors, info if not errors else None


def _init_fixture(root: Path) -> None:
    git(root, "init", "-q")
    git(root, "config", "user.email", "selftest@example.invalid")
    git(root, "config", "user.name", "Release Tag Self Test")
    manifest = root / "targets" / "metering" / "demo" / "product.toml"
    manifest.parent.mkdir(parents=True)
    manifest.write_text('name = "demo"\n', encoding="utf-8")
    git(root, "add", "-A")
    git(root, "commit", "-q", "-m", "fixture")


def _expect(name: str, errors: list[str], needle: str | None,
            failures: list[str]) -> None:
    if needle is None:
        if errors:
            failures.append(f"{name}: expected pass, got {errors}")
        return
    if not any(needle in error for error in errors):
        failures.append(f"{name}: expected error containing {needle!r}, got {errors}")


def self_check() -> list[str]:
    failures: list[str] = []
    with tempfile.TemporaryDirectory(prefix="release-tag-") as temporary:
        root = Path(temporary)
        _init_fixture(root)

        good = "rel/metering/demo/v1.2.3"
        errors, info = validate_tag(good, root, "HEAD", allow_dirty=False)
        _expect("positive valid tag", errors, None, failures)
        if info and info.get("manifest") != "targets/metering/demo/product.toml":
            failures.append(f"positive manifest mismatch: {info}")
        if make_tag("metering", "demo", "1.2.3") != good:
            failures.append("make_tag did not produce the canonical rel/ tag")

        cases = [
            ("invalid tag format", "rel/metering/demo/v1.2.3/extra", "HEAD", "invalid tag format"),
            ("missing product path", "rel/metering/missing/v1.2.3", "HEAD",
             "target manifest not found"),
            ("invalid version", "rel/metering/demo/v01.2.3", "HEAD", "invalid version"),
            ("missing v prefix", "rel/metering/demo/1.2.3", "HEAD", "invalid version"),
            ("non-rel prefix", "release/metering/demo/v1.2.3", "HEAD", "non-rel/ prefix"),
            ("unresolvable commit", good, "deadbeefdeadbeef", "commit cannot be resolved"),
        ]
        for name, tag, commit, needle in cases:
            errors, _ = validate_tag(tag, root, commit, allow_dirty=False)
            _expect(name, errors, needle, failures)

        # Dirty worktree must be rejected, and --allow-dirty must only lift that check.
        (root / "dirty.txt").write_text("dirty\n", encoding="utf-8")
        errors, _ = validate_tag(good, root, "HEAD", allow_dirty=False)
        _expect("dirty worktree", errors, "working tree is dirty", failures)
        errors, _ = validate_tag(good, root, "HEAD", allow_dirty=True)
        _expect("allow-dirty override", errors, None, failures)

        # Historical rel/* tags validate with allow_dirty=True (untracked files
        # in the evaluation workspace must not fail --ci); invalid tags still fail.
        tagged = git(root, "tag", good, "HEAD")
        if tagged.returncode != 0:
            failures.append(f"repo_check positive fixture tag failed: {tagged.stderr.strip()}")
        (root / "untracked-extra.md").write_text("scratch\n", encoding="utf-8")
        errors = repo_check(root, quiet=True)
        _expect("repo_check valid tag with untracked file", errors, None, failures)
        bad_tag = "rel/metering/missing/v9.9.9"
        git(root, "tag", bad_tag, "HEAD")
        errors = repo_check(root, quiet=True)
        _expect("repo_check invalid historical tag", errors, "target manifest not found",
                failures)
    print("release_tag self-check did: 2 positive cases + 7 negative cases ("
          "format, missing product, invalid version, missing-v version, non-rel prefix, "
          "unresolvable commit, dirty worktree) + allow-dirty override + repo_check "
          "positive/negative")
    return failures


def repo_check(root: Path, quiet: bool = False) -> list[str]:
    errors: list[str] = []
    tags = git(root, "tag", "--list", "rel/*")
    if tags.returncode != 0:
        return ["git tag --list failed"]
    names = [line.strip() for line in tags.stdout.splitlines() if line.strip()]
    for name in names:
        tag_errors, _ = validate_tag(name, root, commit=name, allow_dirty=True)
        errors.extend(tag_errors)
    if not quiet:
        print(f"release_tag repo check ok ({len(names)} rel/* tags)")
    return errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag", nargs="?", help="rel/<line>/<product>/v<major>.<minor>.<patch>")
    parser.add_argument("--tag", dest="tag_option",
                        help="same as positional tag; matches GOVERNANCE.md examples")
    parser.add_argument("--line")
    parser.add_argument("--product")
    parser.add_argument("--version")
    parser.add_argument("--commit", default="HEAD")
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--allow-dirty", action="store_true",
                        help="self-test only; rejected outside --self-check")
    parser.add_argument("--self-check", action="store_true")
    parser.add_argument("--ci", action="store_true",
                        help="run the embedded self-check and validate existing rel/* tags")
    args = parser.parse_args(argv)
    root = args.root.resolve()

    failures = self_check()
    if failures:
        for failure in failures:
            print(f"release_tag self-check: {failure}", file=sys.stderr)
        return 1
    if args.allow_dirty and not args.self_check:
        print("release_tag: --allow-dirty is reserved for --self-check fixtures",
              file=sys.stderr)
        return 2
    if args.self_check:
        print("release_tag self-check ok")
        return 0
    if args.ci:
        errors = repo_check(root)
        for error in errors:
            print(f"error: {error}", file=sys.stderr)
        return 1 if errors else 0

    if args.tag_option and args.tag and args.tag_option != args.tag:
        parser.error("positional tag and --tag disagree")
    chosen_tag = args.tag_option or args.tag
    if chosen_tag:
        tag = chosen_tag
    else:
        if not (args.line and args.product and args.version):
            parser.error("provide a tag (positional or --tag) or --line/--product/--version")
        tag = make_tag(args.line, args.product, args.version)
    errors, info = validate_tag(tag, root, args.commit,
                                allow_dirty=args.allow_dirty)
    if errors:
        for error in errors:
            print(f"error: {error}", file=sys.stderr)
        return 1
    assert info is not None
    if args.dry_run:
        print(f"dry-run ok: tag={info['tag']} commit={info['commit']} "
              f"manifest={info['manifest']}")
        return 0
    existing = git(root, "rev-parse", "--verify", "--quiet", f"refs/tags/{tag}")
    if existing.returncode == 0:
        print(f"error: tag already exists: {tag}", file=sys.stderr)
        return 1
    created = git(root, "tag", tag, info["commit"])
    if created.returncode != 0:
        print(f"error: git tag failed: {created.stderr.strip()}", file=sys.stderr)
        return 1
    print(f"created local tag {tag} on {info['commit']} (not pushed)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
