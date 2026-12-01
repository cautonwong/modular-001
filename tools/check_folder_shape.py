#!/usr/bin/env python3
"""Ratchet two folder-shape smells in tracked C sources.

Scope: application/adapters/, components/, domain/, infra/, and
targets/*/app/. vendor trees (third_party, infra/boot) and build directories
are skipped.

A prefix family is two or more files in one folder whose stem starts with the
same `x_` token while no `x/` child folder exists; the fix is to move them
into `x/`. A folder holding more than 50 source files warns: the largest
current folder has 57, so 50 flags only the widest ones.

The baseline lists each family as `<folder>/<prefix>_* <count>`. A family
above its ceiling or a family not in the baseline fails; a baseline key with
no family behind it is stale and fails. --update lowers and cleans; new keys
or higher counts need --allow-raise "<reason>", which lands in the header.
Folder-width warnings are not ratcheted.
"""
from __future__ import annotations

import argparse
import os
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASELINE = ROOT / "tools" / "folder_shape_baseline.txt"
WIDTH_WARN = 50
SCOPE = ("application/adapters/", "components/", "domain/", "infra/")
SKIP_PARTS = {"third_party", "build"}


def in_scope(path: str) -> bool:
    parts = path.split("/")
    if any(part in SKIP_PARTS for part in parts):
        return False
    if path.startswith("infra/boot/"):
        return False
    if path.startswith(SCOPE):
        return True
    return len(parts) > 3 and parts[0] == "targets" and parts[2] == "app"


def tracked(root: Path) -> list[str]:
    output = subprocess.check_output(["git", "-C", str(root), "ls-files", "-z"])
    return sorted(name for name in output.decode().split("\0")
                  if name and name.endswith((".c", ".h")) and in_scope(name))


def analyse(files: list[str]) -> tuple[dict[str, int], dict[str, int]]:
    by_folder = defaultdict(list)
    for path in files:
        by_folder[os.path.dirname(path)].append(path)
    folders = set()
    for folder in by_folder:
        parts = folder.split("/")
        for index in range(1, len(parts) + 1):
            folders.add("/".join(parts[:index]))
    families = {}
    for folder, paths in by_folder.items():
        children = {path.rsplit("/", 1)[1] for path in folders
                    if os.path.dirname(path) == folder}
        groups = defaultdict(int)
        for path in paths:
            stem = os.path.basename(path).rsplit(".", 1)[0]
            if "_" in stem:
                prefix = stem.split("_", 1)[0]
                if prefix:
                    groups[prefix] += 1
        for prefix, count in groups.items():
            if count >= 2 and prefix not in children:
                families[f"{folder}/{prefix}_*"] = count
    widths = {folder: len(paths) for folder, paths in by_folder.items()
              if len(paths) > WIDTH_WARN}
    return families, widths


def load(path: Path = BASELINE) -> tuple[dict[str, int], list[str]]:
    entries: dict[str, int] = {}
    errors = []
    if not path.is_file():
        return entries, errors
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        fields = line.split()
        if len(fields) != 2:
            errors.append(f"{path}:{number}: expected `key count`")
            continue
        try:
            entries[fields[0]] = int(fields[1])
        except ValueError:
            errors.append(f"{path}:{number}: not a count: {fields[1]}")
    return entries, errors


def render(families: dict[str, int], reason: str | None = None) -> str:
    lines = [
        "# <folder>/<prefix>_* <count>: prefix families with no <prefix>/.",
        "# Refresh with tools/check_folder_shape.py --update. Ceilings only",
        "# go down; a vanished key is stale and must be removed.",
    ]
    if reason:
        lines.append(f"# --allow-raise: {reason}")
    lines.extend(f"{key} {count}" for key, count in sorted(families.items()))
    return "\n".join(lines) + "\n"


def check(families: dict[str, int], widths: dict[str, int],
          baseline: dict[str, int]) -> tuple[list[str], list[str]]:
    errors = []
    warnings = [f"{folder}/: {count} source files; group into subfolders"
                for folder, count in sorted(widths.items())]
    for key, ceiling in sorted(baseline.items()):
        if key not in families:
            errors.append(f"{key}: baseline entry is stale (no such prefix "
                          "family); run --update")
        elif families[key] > ceiling:
            errors.append(f"{key}: {families[key]} files, ceiling {ceiling}")
    for key, count in sorted(families.items()):
        if key not in baseline:
            errors.append(f"{key}: new prefix family ({count} files); use "
                          "--update --allow-raise \"<reason>\"")
    return errors, warnings


def update(families: dict[str, int], baseline: dict[str, int],
           reason: str | None) -> tuple[str | None, list[str]]:
    rejected = []
    for key, count in sorted(families.items()):
        if key not in baseline:
            rejected.append(f"{key}: new prefix family ({count} files)")
        elif count > baseline[key]:
            rejected.append(f"{key}: {baseline[key]} -> {count} files")
    if rejected and reason is None:
        return None, rejected
    return render(families, reason), []


def _git(root: Path, *args: str) -> None:
    subprocess.run(["git", "-C", str(root), *args], check=True,
                   stdout=subprocess.DEVNULL)


def self_check() -> bool:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        _git(root, "init", "-q")

        def write(relative: str, text: str = "int x;\n") -> None:
            path = root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")

        write("components/demo/foo_a.c")
        write("components/demo/foo_b.h")
        write("components/anchored/foo_a.c")
        write("components/anchored/foo_b.c")
        write("components/anchored/foo/x.c")
        for number in range(WIDTH_WARN + 1):
            write(f"components/wide/w{number:03d}.c")
        _git(root, "add", "-A")
        files = tracked(root)
        families, widths = analyse(files)
        if families != {"components/demo/foo_*": 2}:
            print(f"folder shape self-check failed: families {families}")
            return False
        if "components/wide" not in widths:
            print(f"folder shape self-check failed: width not counted "
                  f"({widths})")
            return False
        errors, warnings = check(families, widths, dict(families))
        if errors or not any("components/wide" in warning
                             for warning in warnings):
            print(f"folder shape self-check failed: clean tree rejected "
                  f"({errors}, {warnings})")
            return False
        write("components/demo/foo_c.c")
        _git(root, "add", "-A")
        raised, widths = analyse(tracked(root))
        errors, _warnings = check(raised, widths, {"components/demo/foo_*": 2})
        if not any("ceiling 2" in error for error in errors):
            print(f"folder shape self-check failed: family raise accepted "
                  f"({errors})")
            return False
        stale_errors, _warnings = check(
            raised, widths, {"components/stale/zz_*": 2})
        if not any("stale" in error for error in stale_errors):
            print(f"folder shape self-check failed: stale key accepted "
                  f"({stale_errors})")
            return False
        text, rejected = update(raised, {"components/demo/foo_*": 2}, None)
        if text is not None or not rejected:
            print("folder shape self-check failed: silent raise not rejected")
            return False
        text, rejected = update(raised, {"components/demo/foo_*": 2},
                                "self-check")
        if rejected or text is None or "--allow-raise: self-check" not in text:
            print("folder shape self-check failed: reasoned raise not written")
            return False
        new_errors, _warnings = check(raised, widths, {})
        if not any("new prefix family" in error for error in new_errors):
            print(f"folder shape self-check failed: new family accepted "
                  f"({new_errors})")
            return False
    print("folder shape self-check ok: prefix families, anchored folders, "
          "width warnings, stale keys, refused and reasoned raises")
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update", action="store_true")
    parser.add_argument("--allow-raise", metavar="REASON")
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.allow_raise is not None and not args.update:
        parser.error("--allow-raise requires --update")
    if not self_check():
        return 1
    if args.self_check:
        return 0

    families, widths = analyse(tracked(ROOT))
    baseline, errors = load()
    for error in errors:
        print(error, file=sys.stderr)
    if errors:
        return 1
    if args.update:
        reason = args.allow_raise.strip() if args.allow_raise is not None else None
        if reason == "":
            print("--allow-raise needs a non-empty reason", file=sys.stderr)
            return 1
        text, rejected = update(families, baseline, reason)
        if rejected:
            for item in rejected:
                print(f"refusing to raise the baseline: {item}", file=sys.stderr)
            print("baseline not written; rerun with --update --allow-raise "
                  "\"<reason>\"", file=sys.stderr)
            return 1
        BASELINE.write_text(text, encoding="utf-8")
        print(f"folder shape baseline updated: {len(families)} families")
        return 0

    errors, warnings = check(families, widths, baseline)
    for warning in warnings:
        print(f"warning: {warning}")
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"folder shape ok ({len(families)} prefix families, "
          f"{len(widths)} wide folders)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
