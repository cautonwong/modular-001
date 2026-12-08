#!/usr/bin/env python3
"""Fail when evidence inputs drift without a revision bump, or vice versa.

Each id in IDS names a revision constant and the tracked inputs that back it.
The record tools/evidence_revisions.txt stores `<id> <revision> <digest>` at
the last --write; the digest is SHA-256 over the sorted `path\\0blob` rows,
where each blob is the working-tree content hash from `git hash-object`.
Because the inputs are derived from git ls-files, the list cannot go stale.

Check rules:
  - inputs changed, revision unchanged -> "evidence stale", fail;
  - revision changed, inputs unchanged -> fail;
  - both changed -> pass; refresh the record with --write (a note is printed);
  - neither changed -> pass.
A zero-record file passes and says so, so the gate can land before the first
recording.

--write refuses a revision bump with unchanged inputs, and refuses changed
inputs at the same revision unless --reason "<why>" is given; the reason is
appended to that record line. Revisions live here, like ENGINE_REVISION: bump
one when its evidence is revised.
"""
from __future__ import annotations

import argparse
import hashlib
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RECORD = ROOT / "tools" / "evidence_revisions.txt"
DIGEST = re.compile(r"[0-9a-f]{64}")
IDS = {
    "adapters-rewrite": {
        "revision": 37,
        "patterns": ("components/protocol/dl698",
                     "components/protocol/dl645",
                     "targets/metering/stategrid_single/app/*_adapter.c",
                     "tests/unit/*adapter*"),
    },
    "acceptance-matrix": {
        "revision": 25,
        "patterns": ("docs/firmware-acceptance-matrix.md",
                     "tests/acceptance",
                     "targets/**/tests/**"),
    },
}


def tracked(root: Path, patterns: tuple[str, ...]) -> list[str]:
    output = subprocess.check_output(
        ["git", "-C", str(root), "ls-files", "-z", "--", *patterns])
    return sorted(name for name in output.decode().split("\0") if name)


def digest(root: Path, patterns: tuple[str, ...]) -> str:
    paths = tracked(root, patterns)
    blobs = {}
    existing = [path for path in paths if (root / path).is_file()]
    if existing:
        result = subprocess.run(
            ["git", "-C", str(root), "hash-object", "--stdin-paths"],
            input="\n".join(existing) + "\n", text=True, capture_output=True,
            check=True)
        blobs = dict(zip(existing, result.stdout.split()))
    payload = "\n".join(
        f"{path}\0{blobs.get(path, 'missing')}" for path in paths)
    return hashlib.sha256(payload.encode()).hexdigest()


def load(path: Path) -> tuple[dict[str, dict], list[str]]:
    records = {}
    errors = []
    if not path.is_file():
        return records, errors
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        fields = line.split(None, 3)
        if len(fields) < 3:
            errors.append(f"{path}:{number}: expected `id revision digest`")
            continue
        key, revision, blob = fields[0], fields[1], fields[2]
        if not revision.isdigit():
            errors.append(f"{path}:{number}: revision is not a number: {revision}")
            continue
        if not DIGEST.fullmatch(blob):
            errors.append(f"{path}:{number}: digest is not SHA-256: {blob}")
            continue
        if key in records:
            errors.append(f"{path}:{number}: duplicate id {key!r}")
            continue
        records[key] = {"revision": int(revision), "digest": blob,
                        "reason": fields[3] if len(fields) > 3 else "",
                        "line": number}
    return records, errors


def render(rows: list[tuple[str, int, str, str]]) -> str:
    lines = [
        "# <id> <revision> <digest> [same-revision reason]",
        "# Written by tools/checks/check_evidence_stale.py --write. A revision bump",
        "# with unchanged inputs is refused; wrong edits show up as evidence",
        "# stale. Revisions live in the checker's IDS table.",
    ]
    for key, revision, blob, reason in rows:
        line = f"{key} {revision} {blob}"
        if reason:
            line += f" {reason}"
        lines.append(line)
    return "\n".join(lines) + "\n"


def compare(root: Path, ids: dict, records: dict) -> tuple[list[str], list[str]]:
    errors = []
    notes = []
    for key, record in sorted(records.items()):
        if key not in ids:
            errors.append(f"{key}: unknown evidence id in the record")
    for key, spec in sorted(ids.items()):
        record = records.get(key)
        if record is None:
            notes.append(f"{key}: no record; run --write to start checking")
            continue
        live = digest(root, spec["patterns"])
        revision_changed = spec["revision"] != record["revision"]
        digest_changed = live != record["digest"]
        if digest_changed and not revision_changed:
            errors.append(
                f"evidence stale: {key} inputs changed but revision is still "
                f"{spec['revision']}; bump the revision in "
                "tools/checks/check_evidence_stale.py, then run --write")
        elif revision_changed and not digest_changed:
            errors.append(
                f"evidence stale: {key} revision changed {record['revision']} "
                f"-> {spec['revision']} but inputs are unchanged; revert the "
                "bump or change the evidence")
        elif revision_changed:
            notes.append(f"{key}: revision and inputs both changed; run "
                         "--write to refresh the record")
    return errors, notes


def refreshed(root: Path, ids: dict, records: dict,
              reason: str | None) -> tuple[str | None, list[str]]:
    rows = []
    refusals = []
    for key, spec in sorted(ids.items()):
        live = digest(root, spec["patterns"])
        record = records.get(key)
        line_reason = ""
        if record is not None:
            revision_changed = spec["revision"] != record["revision"]
            digest_changed = live != record["digest"]
            if revision_changed and not digest_changed:
                refusals.append(
                    f"{key}: revision changed {record['revision']} -> "
                    f"{spec['revision']} but inputs are unchanged")
                continue
            if not revision_changed and digest_changed:
                if not reason:
                    refusals.append(
                        f"{key}: inputs changed but revision is still "
                        f"{spec['revision']}; bump it first, or pass --reason "
                        "\"<why the bytes may stay the same>\"")
                    continue
                line_reason = reason
        rows.append((key, spec["revision"], live, line_reason))
    if refusals:
        return None, refusals
    return render(rows), []


def _git(root: Path, *args: str) -> None:
    subprocess.run(["git", "-C", str(root), *args], check=True,
                   stdout=subprocess.DEVNULL)


def self_check() -> bool:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        _git(root, "init", "-q")
        evidence = root / "evidence"
        evidence.mkdir()
        (evidence / "a.txt").write_text("one\n", encoding="utf-8")
        (evidence / "b.txt").write_text("two\n", encoding="utf-8")
        _git(root, "add", "-A")
        ids = {"demo": {"revision": 1, "patterns": ("evidence",)}}
        record = root / "tools" / "evidence_revisions.txt"
        record.parent.mkdir()
        text, refusals = refreshed(root, ids, {}, None)
        if refusals or text is None:
            print(f"evidence stale self-check failed: initial write refused "
                  f"{refusals}")
            return False
        record.write_text(text, encoding="utf-8")
        records, errors = load(record)
        if errors or compare(root, ids, records)[0]:
            print("evidence stale self-check failed: clean record rejected")
            return False
        (evidence / "a.txt").write_text("one\nchanged\n", encoding="utf-8")
        errors, _notes = compare(root, ids, records)
        if not any("evidence stale" in error and "demo" in error
                   for error in errors):
            print(f"evidence stale self-check failed: input change not "
                  f"reported ({errors})")
            return False
        both = {"demo": {"revision": 3, "patterns": ("evidence",)}}
        errors, notes = compare(root, both, records)
        if errors or not notes:
            print(f"evidence stale self-check failed: both changed not "
                  f"accepted ({errors})")
            return False
        text, refusals = refreshed(root, ids, records, None)
        if text is not None or not refusals:
            print("evidence stale self-check failed: same-revision write "
                  "without --reason not refused")
            return False
        text, refusals = refreshed(root, ids, records, "self-check")
        if refusals or text is None or "self-check" not in text.splitlines()[-1]:
            print("evidence stale self-check failed: reasoned write not "
                  "recorded")
            return False
        record.write_text(text, encoding="utf-8")
        records, errors = load(record)
        if errors:
            return False
        text, refusals = refreshed(root, both, records, None)
        if text is not None or not refusals:
            print("evidence stale self-check failed: revision bump with "
                  "unchanged inputs not refused")
            return False
    print("evidence stale self-check ok: input drift, revision bump, both "
          "changed, refused and reasoned writes")
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--reason", metavar="TEXT")
    parser.add_argument("--self-check", action="store_true")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    if args.reason is not None and not args.write:
        parser.error("--reason requires --write")
    if not self_check():
        return 1
    if args.self_check:
        return 0

    record = args.root / "tools" / "evidence_revisions.txt"
    records, errors = load(record)
    for error in errors:
        print(error, file=sys.stderr)
    if errors:
        return 1

    if args.write:
        reason = args.reason.strip() if args.reason is not None else None
        if reason == "":
            print("--reason needs a non-empty reason", file=sys.stderr)
            return 1
        text, refusals = refreshed(args.root, IDS, records, reason)
        if refusals:
            for refusal in refusals:
                print(f"refusing --write: {refusal}", file=sys.stderr)
            print("record not written", file=sys.stderr)
            return 1
        record.write_text(text, encoding="utf-8")
        print(f"evidence revisions recorded: {len(IDS)} ids")
        return 0

    errors, notes = compare(args.root, IDS, records)
    for note in notes:
        print(f"note: {note}")
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    if records:
        print(f"evidence revisions ok ({len(records)} ids)")
    else:
        print("evidence revisions: no records yet; run --write to record")
    return 0


if __name__ == "__main__":
    sys.exit(main())
