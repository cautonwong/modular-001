#!/usr/bin/env python3
"""Ratchet line ceilings for protocol and profile adapter sources.

Tracked `components/protocol/{dl698,dl645}/*.c` plus the hand-written
`components/profiles/stategrid_single/object/*.c` are counted; native C11
files under the nested `generated/` tree are excluded from the ceiling and
verified by the C schema/table unit tests.

The baseline records every tracked source and its logical line count
(`splitlines`, so a missing final newline is stable), one `protocol_total`
subtotal for the historical components/protocol scope, one `object_total` for
the profile object scope and one `total` over both. A file above its ceiling,
a subtotal or total above its ceiling, or a baseline entry whose file is gone
fails. A new file over 200 lines must be registered; a smaller new file is
tolerated, but its lines still count toward the ceilings.

--update lowers ceilings and drops vanished files. Adding a file or raising a
file, subtotal or total ceiling needs --allow-raise "<reason>"; otherwise
every rejected raise is listed, the baseline is not written, and the exit is
1. The reason lands in the baseline header comment.
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BASELINE = ROOT / "tools" / "protocol_size_baseline.txt"
OBJECT_SCOPE = "components/profiles/stategrid_single/object"
PATTERNS = ("components/protocol/dl698/*.c", "components/protocol/dl645/*.c",
            OBJECT_SCOPE + "/*.c")
NEW_FILE_SOFT = 200


def scan(root: Path) -> tuple[dict[str, int], list[str]]:
    output = subprocess.check_output(
        ["git", "-C", str(root), "ls-files", "-z", "--", *PATTERNS])
    files: dict[str, int] = {}
    skipped: list[str] = []
    for relative in sorted(name for name in output.decode().split("\0") if name):
        path = root / relative
        if not path.is_file():
            raise SystemExit(f"protocol size: tracked file is missing: {relative}")
        text = path.read_text(encoding="utf-8", errors="replace")
        if relative.startswith(OBJECT_SCOPE + "/generated/"):
            skipped.append(relative)
            continue
        files[relative] = len(text.splitlines())
    return files, skipped


def verify_generated(root: Path) -> list[str]:
    """Native C11 tables under generated/ are validated by C unit tests."""
    del root
    return []


def load(path: Path = BASELINE) -> tuple[dict[str, int], int | None, int | None,
                                         int | None, list[str]]:
    entries: dict[str, int] = {}
    total = None
    protocol_total = None
    object_total = None
    errors = []
    if not path.is_file():
        return entries, protocol_total, object_total, total, errors
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        fields = line.split()
        if len(fields) != 2:
            errors.append(f"{path}:{number}: expected `path lines` or "
                          "`total lines`")
            continue
        try:
            count = int(fields[1])
        except ValueError:
            errors.append(f"{path}:{number}: not a line count: {fields[1]}")
            continue
        if fields[0] == "total":
            total = count
        elif fields[0] == "protocol_total":
            protocol_total = count
        elif fields[0] == "object_total":
            object_total = count
        else:
            entries[fields[0]] = count
    return entries, protocol_total, object_total, total, errors


def subtotals(files: dict[str, int]) -> tuple[int, int]:
    protocol = sum(count for path, count in files.items()
                   if path.startswith("components/protocol/"))
    objects = sum(count for path, count in files.items()
                  if path.startswith(OBJECT_SCOPE + "/"))
    return protocol, objects


def render(files: dict[str, int], reason: str | None = None) -> str:
    protocol, objects = subtotals(files)
    lines = [
        "# <path> <lines>: per-file ceilings for components/protocol/{dl698,dl645}/*.c",
        f"# and the hand-written {OBJECT_SCOPE}/*.c; native C11 files under "
        f"{OBJECT_SCOPE}/generated/ are excluded and verified by C unit tests. "
        "`protocol_total` is the historical",
        "# components/protocol subtotal, `object_total` the profile object scope",
        "# and `total` the sum of both.",
        "# Refresh with tools/checks/check_protocol_size.py --update; ceilings",
        "# only go down.",
    ]
    if reason:
        lines.append(f"# --allow-raise: {reason}")
    lines.extend(f"{path} {count}" for path, count in sorted(files.items()))
    lines.append(f"protocol_total {protocol}")
    lines.append(f"object_total {objects}")
    lines.append(f"total {sum(files.values())}")
    return "\n".join(lines) + "\n"


def check(files: dict[str, int], baseline: dict[str, int],
          protocol_total: int | None, object_total: int | None,
          total: int | None) -> list[str]:
    errors = []
    for path, ceiling in sorted(baseline.items()):
        if path not in files:
            errors.append(f"{path}: baseline entry is stale (file is no longer "
                          "tracked); run --update")
        elif files[path] > ceiling:
            errors.append(f"{path}: {files[path]} lines, ceiling {ceiling}")
    for path, count in sorted(files.items()):
        if path not in baseline and count > NEW_FILE_SOFT:
            errors.append(f"{path}: new file has {count} lines (over "
                          f"{NEW_FILE_SOFT}); register it with --update "
                          "--allow-raise \"<reason>\"")
    protocol, objects = subtotals(files)
    actual = sum(files.values())
    for label, actual_value, ceiling in (
            ("protocol_total", protocol, protocol_total),
            ("object_total", objects, object_total),
            ("total", actual, total)):
        if ceiling is None:
            errors.append(f"baseline has no {label} line; run --update")
        elif actual_value > ceiling:
            errors.append(f"{label}: {actual_value} lines, ceiling {ceiling}")
    return errors


def update(files: dict[str, int], baseline: dict[str, int],
           protocol_total: int | None, object_total: int | None,
           total: int | None,
           reason: str | None) -> tuple[str | None, list[str]]:
    rejected = []
    for path, count in sorted(files.items()):
        if path not in baseline:
            rejected.append(f"{path}: new file ({count} lines)")
        elif count > baseline[path]:
            rejected.append(f"{path}: {baseline[path]} -> {count} lines")
    protocol, objects = subtotals(files)
    actual = sum(files.values())
    for label, actual_value, ceiling in (
            ("protocol_total", protocol, protocol_total),
            ("object_total", objects, object_total),
            ("total", actual, total)):
        if ceiling is not None and actual_value > ceiling:
            rejected.append(f"{label}: {ceiling} -> {actual_value} lines")
    if rejected and reason is None:
        return None, rejected
    return render(files, reason), []


def _git(root: Path, *args: str) -> None:
    subprocess.run(["git", "-C", str(root), *args], check=True,
                   stdout=subprocess.DEVNULL)


def self_check() -> bool:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        _git(root, "init", "-q")
        d698 = root / "components" / "protocol" / "dl698"
        d645 = root / "components" / "protocol" / "dl645"
        d698.mkdir(parents=True)
        d645.mkdir(parents=True)
        (d698 / "a.c").write_text("1\n2\n3\n4\n5\n", encoding="utf-8")
        (d698 / "b.c").write_text("6\n7\n8\n", encoding="utf-8")
        dobj = root / OBJECT_SCOPE
        dobj.mkdir(parents=True)
        (dobj / "o.c").write_text("a\nb\nc\nd\n", encoding="utf-8")
        gen = dobj / "generated"
        gen.mkdir()
        (gen / "g.c").write_text(
            "/* Native C11 generated fixture. */\n1\n2\n",
            encoding="utf-8")
        (dobj / "m.c").write_text(
            "/* Hand-written fixture. */\n1\n2\n",
            encoding="utf-8")
        _git(root, "add", "-A")
        files, skipped = scan(root)
        expected = {"components/protocol/dl698/a.c": 5,
                    "components/protocol/dl698/b.c": 3,
                    f"{OBJECT_SCOPE}/o.c": 4,
                    f"{OBJECT_SCOPE}/m.c": 3}
        if files != expected:
            print(f"protocol size self-check failed: scan found {files}")
            return False
        if skipped != [f"{OBJECT_SCOPE}/generated/g.c"]:
            print(f"protocol size self-check failed: generated files "
                  f"{skipped}")
            return False
        baseline = dict(expected)
        protocol_total, object_total = subtotals(files)
        total = sum(baseline.values())
        if check(files, baseline, protocol_total, object_total, total):
            print("protocol size self-check failed: clean tree rejected")
            return False
        with (d698 / "a.c").open("a", encoding="utf-8") as handle:
            handle.write("9\n10\n")
        raised, _ = scan(root)
        errors = check(raised, baseline, protocol_total, object_total, total)
        if not any("a.c" in error and "ceiling 5" in error for error in errors):
            print(f"protocol size self-check failed: ceiling raise accepted "
                  f"({errors})")
            return False
        if not any(error.startswith("protocol_total:") for error in errors):
            print(f"protocol size self-check failed: subtotal raise accepted "
                  f"({errors})")
            return False
        if not any(error.startswith("total:") for error in errors):
            print(f"protocol size self-check failed: total raise accepted "
                  f"({errors})")
            return False
        text, rejected = update(raised, baseline, protocol_total, object_total,
                                total, None)
        if text is not None or not rejected:
            print("protocol size self-check failed: silent raise not rejected")
            return False
        text, rejected = update(raised, baseline, protocol_total, object_total,
                                total, "self-check")
        if rejected or text is None or "--allow-raise: self-check" not in text:
            print("protocol size self-check failed: reasoned raise not written")
            return False
        if "object_total 7" not in text or "protocol_total 10" not in text:
            print("protocol size self-check failed: subtotal lines not written")
            return False
        _git(root, "rm", "-q", "-f", "components/protocol/dl698/b.c")
        stale, _ = scan(root)
        errors = check(stale, baseline, protocol_total, object_total, total)
        if not any("b.c" in error and "stale" in error for error in errors):
            print(f"protocol size self-check failed: stale entry accepted "
                  f"({errors})")
            return False
        (d645 / "c.c").write_text("x\n" * (NEW_FILE_SOFT + 1), encoding="utf-8")
        _git(root, "add", "-A")
        large, _ = scan(root)
        errors = check(large, baseline, protocol_total, object_total, total)
        if not any("c.c" in error and "new file" in error for error in errors):
            print(f"protocol size self-check failed: large new file accepted "
                  f"({errors})")
            return False
    print("protocol size self-check ok: ceilings, protocol/object subtotals, "
          "total, generated exclusion, new files, stale entries, refused and "
          "reasoned raises")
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

    files, skipped = scan(ROOT)
    baseline, protocol_total, object_total, total, errors = load()
    for error in errors:
        print(error, file=sys.stderr)
    if errors:
        return 1
    if skipped:
        errors = verify_generated(ROOT)
        for error in errors:
            print(f"error: {error}", file=sys.stderr)
        if errors:
            return 1
    if args.update:
        reason = args.allow_raise.strip() if args.allow_raise is not None else None
        if reason == "":
            print("--allow-raise needs a non-empty reason", file=sys.stderr)
            return 1
        text, rejected = update(files, baseline, protocol_total, object_total,
                                total, reason)
        if rejected:
            for item in rejected:
                print(f"refusing to raise the baseline: {item}", file=sys.stderr)
            print("baseline not written; rerun with --update --allow-raise "
                  "\"<reason>\"", file=sys.stderr)
            return 1
        BASELINE.write_text(text, encoding="utf-8")
        protocol, objects = subtotals(files)
        print(f"protocol size baseline updated: {sum(files.values())} lines "
              f"in {len(files)} files (protocol {protocol}, object {objects})")
        return 0

    errors = check(files, baseline, protocol_total, object_total, total)
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    protocol, objects = subtotals(files)
    print(f"protocol size ok ({sum(files.values())} lines, {len(files)} files, "
          f"protocol {protocol} / object {objects}, "
          f"total ceiling {total}, {len(skipped)} generated files excluded)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
