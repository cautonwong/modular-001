#!/usr/bin/env python3
"""Check that the verification guide lists every formal artifact and pins
the TLA constants and replay modules it states."""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DOC = ROOT / "docs" / "guides" / "verification.md"
ASSIGNMENT = re.compile(r"(?:^|\s)([A-Za-z_]\w*)\s*=\s*(\d+)\s*$")
LISTED = re.compile(
    r"`(formal/(?:tla/(?:replay/)?[^`]+\.tla|cbmc/[^`]+\.c))`")


def section(text: str, needle: str) -> str:
    lines = text.splitlines()
    try:
        start = next(i for i, line in enumerate(lines) if needle in line)
    except StopIteration:
        return ""
    found = [lines[start]]
    for line in lines[start + 1:]:
        if line.startswith("- ") or not line.strip():
            break
        found.append(line)
    return "\n".join(found)


def cfg_constants(path: Path) -> dict[str, int]:
    values: dict[str, int] = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        match = ASSIGNMENT.search(line)
        if match:
            values[match.group(1)] = int(match.group(2))
    return values


def negative_count(root: Path) -> int:
    path = root / "formal" / "cbmc" / "negative" / "cases.txt"
    return sum(1 for line in path.read_text(encoding="utf-8").splitlines()
               if line.strip() and not line.lstrip().startswith("#"))


def errors_for(text: str, root: Path) -> list[str]:
    errors: list[str] = []
    cases = negative_count(root)
    match = re.search(r"（(\d+) 条", text)
    if match is None:
        errors.append("the verification guide does not state the mutation "
                      "negative count")
    elif int(match.group(1)) != cases:
        errors.append(
            f"the verification guide states {match.group(1)} mutation "
            f"negatives, but cases.txt has {cases}")
    status_path = root / "status.json"
    if status_path.is_file():
        status = status_path.read_text(encoding="utf-8")
        if f"{cases}/{cases} mutation negatives" not in status:
            errors.append(
                "status.json does not record the mutation negative count "
                f"as {cases}/{cases}")

    for path in sorted((root / "formal" / "tla").glob("*.tla")):
        name = f"formal/tla/{path.name}"
        if name not in text:
            errors.append(f"{name} is missing from the verification guide")
    for path in sorted((root / "formal" / "tla" / "replay").glob("*.tla")):
        name = f"formal/tla/replay/{path.name}"
        if name not in text:
            errors.append(f"{name} is missing from the verification guide")
    for path in sorted((root / "formal" / "cbmc").glob("*.c")):
        name = f"formal/cbmc/{path.name}"
        if name not in text:
            errors.append(f"{name} is missing from the verification guide")
    for name in sorted(set(LISTED.findall(text))):
        if not (root / name).is_file():
            errors.append(
                f"{name} is listed in the verification guide but does not exist")
    energy_cfg = cfg_constants(root / "formal" / "tla" / "EnergyPulse.cfg")
    energy_section = section(text, "EnergyPulse.tla")
    for key in ("Capacity", "Markers", "Granularity", "MaxGen", "MaxPulses"):
        value = energy_cfg.get(key)
        if value is None:
            errors.append(f"EnergyPulse.cfg has no {key} constant")
        elif f"{key}={value}" not in energy_section:
            errors.append(
                f"EnergyPulse section does not state {key}={value} from EnergyPulse.cfg")
    snapshot_cfg = cfg_constants(root / "formal" / "tla" / "Snapshot.cfg")
    snapshot_section = section(text, "Snapshot.tla")
    value = snapshot_cfg.get("MaxGen")
    if value is None:
        errors.append("Snapshot.cfg has no MaxGen constant")
    elif f"MaxGen={value}" not in snapshot_section:
        errors.append(
            f"Snapshot section does not state MaxGen={value} from Snapshot.cfg")
    return errors


def self_check(root: Path) -> list[str]:
    text = (root / "docs" / "guides" / "verification.md").read_text(encoding="utf-8")
    errors: list[str] = []
    if errors_for(text, root):
        errors.append("self-check: clean guide was rejected")
    missing = text + "\n`formal/tla/Missing.tla`\n"
    if not any("Missing.tla" in error and "does not exist" in error
               for error in errors_for(missing, root)):
        errors.append(
            "self-check: a listed but deleted artifact was not caught")
    mutations = (
        ("tla inventory", text.replace("formal/tla/Snapshot.tla",
                                       "formal/tla/Removed.tla", 1),
         "formal/tla/Snapshot.tla"),
        ("energy constant", text.replace("Capacity=2", "Capacity=9", 1),
         "Capacity=2"),
        ("cbmc inventory",
         text.replace("formal/cbmc/spsc_ring.c",
                      "formal/cbmc/Removed.c", 1),
         "formal/cbmc/spsc_ring.c"),
        ("replay inventory",
         text.replace("formal/tla/replay/SnapshotTrace.tla",
                      "formal/tla/replay/RemovedTrace.tla", 1),
         "formal/tla/replay/SnapshotTrace.tla"),
    )
    with tempfile.TemporaryDirectory() as temporary:
        for name, variant, expected in mutations:
            if variant == text:
                errors.append(f"self-check: {name} mutation did not change the guide")
                continue
            copy = Path(temporary) / f"verification-{name.replace(' ', '-')}.md"
            copy.write_text(variant, encoding="utf-8")
            found = errors_for(copy.read_text(encoding="utf-8"), root)
            if not any(expected in message for message in found):
                errors.append(f"self-check: {name} mutation was not rejected")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--doc", type=Path, default=None)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    root = args.root.resolve()
    doc = args.doc or (root / "docs" / "guides" / "verification.md")
    errors = errors_for(doc.read_text(encoding="utf-8"), root)
    errors.extend(self_check(root))
    if errors:
        for error in errors:
            print(f"error: {error}", file=sys.stderr)
        print("formal docs: FAILED")
        return 1
    tla = len(list((root / "formal" / "tla").glob("*.tla")))
    replay = len(list((root / "formal" / "tla" / "replay").glob("*.tla")))
    cbmc = len(list((root / "formal" / "cbmc").glob("*.c")))
    print(f"formal docs ok ({tla} TLA files, {replay} replay traces, "
          f"{cbmc} CBMC harnesses)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
