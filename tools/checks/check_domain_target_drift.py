#!/usr/bin/env python3
"""Ratchet the D1 domain/target boundary and stategrid frozen legacy scope.

The baseline comes from docs/design/domain-target-boundary.md (D1) and is
stored in domain_target_drift_baseline.txt: every frozen stategrid legacy
target-owned file plus its logical line count and SHA-256, and the baseline
profile file list. A frozen file may not be added, removed, grown in logical
lines, or changed without an allowlist entry (path<TAB>reason<TAB>YYYY-MM-DD).
Allowlisted edits still cannot change the file set or grow logical lines.

The profile components must stay under components/profiles/{stategrid_single,
idis_pack3} with no domains copy, alias, symlink, or include redirect.
Variable-global counts for the two metering targets and both profiles must not
exceed the D1 ledger limits (stategrid 11/4, idis 9/2, profiles 0/0 and 0/0), and
tools/mutable_globals_exceptions.txt must stay free of metering-tree entries.

A self-check fixture runs on every invocation and proves the clean case passes
while frozen file addition, logical-line growth, unregistered frozen edits,
profile migration/aliasing, mutable-global growth and a metering exception all
fail.
"""
from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import re
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_mutable_globals as mutable_check

STG_TARGET = "targets/metering/stategrid_single"
IDIS_TARGET = "targets/metering/idis_single"
PROFILES = (
    "components/profiles/stategrid_single",
    "components/profiles/idis_pack3",
)
FROZEN_DIRS = (
    "protocol645",
    "protocol698",
    "app/apps",
    "app/events",
    "app/freeze",
    "app/metering",
    "app/protocol",
    "app/tariff",
    "app/adapters",
    "security",
    "tools",
)
FROZEN_PREFIXES = tuple(f"{STG_TARGET}/{name}/" for name in FROZEN_DIRS)
MUTABLE_LIMITS = {
    STG_TARGET: (11, 4),
    IDIS_TARGET: (9, 2),
    PROFILES[0]: (0, 0),
    PROFILES[1]: (0, 0),
}
METERING_TREES = (STG_TARGET, IDIS_TARGET, PROFILES[0], PROFILES[1])
BASELINE_REL = "tools/checks/domain_target_drift_baseline.txt"
ALLOWLIST_REL = "tools/checks/domain_target_drift_allowlist.txt"
EXCEPTIONS_REL = "tools/mutable_globals_exceptions.txt"
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
HEX64 = re.compile(r"^[0-9a-f]{64}$")
DATE_RE = re.compile(r"^\d{4}-\d{2}-\d{2}$")
PROFILE_ALIAS_PARTS = {
    "profiles",
    "stategrid_single",
    "idis_pack3",
    "nd-profiles-stategrid",
    "nd-profiles-idis",
}
PROFILE_INCLUDE = re.compile(
    r'#\s*include\s*"components/profiles/(?:stategrid_single|idis_pack3)/')


def logical_lines(text: str) -> int:
    """Non-empty lines after stripping C comments and joining continuations."""
    cleaned = COMMENTS.sub("", text)
    cleaned = cleaned.replace("\\\r\n", " ").replace("\\\n", " ")
    return sum(1 for line in cleaned.splitlines() if line.strip())


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def load_baseline(root: Path) -> tuple[dict[str, tuple[int, str]], set[str], list[str]]:
    path = root / BASELINE_REL
    frozen: dict[str, tuple[int, str]] = {}
    profiles: set[str] = set()
    errors: list[str] = []
    if not path.is_file():
        return frozen, profiles, [f"missing baseline file: {BASELINE_REL}"]
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        fields = line.split()
        where = f"{BASELINE_REL}:{number}"
        if fields[0] == "profile":
            if len(fields) != 2 or not any(
                    fields[1].startswith(profile + "/") for profile in PROFILES):
                errors.append(f"{where}: expected `profile <profile-path>`")
                continue
            profiles.add(fields[1])
            continue
        if len(fields) != 4 or fields[0] != "frozen":
            errors.append(f"{where}: expected `frozen <path> <logical_lines> <sha256>` or `profile <path>`")
            continue
        rel = fields[1]
        if not any(rel.startswith(prefix) for prefix in FROZEN_PREFIXES):
            errors.append(f"{where}: path is outside the frozen directories: {rel}")
            continue
        try:
            count = int(fields[2])
        except ValueError:
            errors.append(f"{where}: not a logical line count: {fields[2]}")
            continue
        if count < 0 or not HEX64.fullmatch(fields[3]):
            errors.append(f"{where}: invalid baseline line")
            continue
        if rel in frozen:
            errors.append(f"{where}: duplicate frozen baseline: {rel}")
            continue
        frozen[rel] = (count, fields[3])
    return frozen, profiles, errors


def load_allowlist(root: Path) -> tuple[dict[str, tuple[str, str]], list[str]]:
    path = root / ALLOWLIST_REL
    entries: dict[str, tuple[str, str]] = {}
    errors: list[str] = []
    if not path.is_file():
        return entries, errors
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.rstrip("\n")
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        where = f"{ALLOWLIST_REL}:{number}"
        fields = line.split("\t")
        if len(fields) != 3:
            errors.append(f"{where}: expected `path<TAB>reason<TAB>YYYY-MM-DD`")
            continue
        rel, reason, date = (field.strip() for field in fields)
        if not any(rel.startswith(prefix) for prefix in FROZEN_PREFIXES):
            errors.append(f"{where}: allowlist path is outside frozen directories: {rel}")
        if not reason:
            errors.append(f"{where}: allowlist reason is empty")
        if not DATE_RE.fullmatch(date):
            errors.append(f"{where}: allowlist date is not YYYY-MM-DD: {date}")
        else:
            try:
                dt.date.fromisoformat(date)
            except ValueError:
                errors.append(f"{where}: invalid allowlist date: {date}")
        if rel in entries:
            errors.append(f"{where}: duplicate allowlist path: {rel}")
        entries[rel] = (reason, date)
    return entries, errors


def check_frozen(root: Path) -> tuple[list[str], dict[str, int]]:
    errors: list[str] = []
    baseline, _, baseline_errors = load_baseline(root)
    errors.extend(baseline_errors)
    allowlist, allow_errors = load_allowlist(root)
    errors.extend(allow_errors)
    for rel in sorted(allowlist):
        if rel not in baseline:
            errors.append(f"allowlist entry is not a frozen baseline file: {rel}")

    current: dict[str, tuple[int, str]] = {}
    for directory_name in FROZEN_DIRS:
        directory = root / STG_TARGET / directory_name
        if directory.is_symlink() or not directory.is_dir():
            errors.append(f"frozen directory missing or not a directory: {directory.relative_to(root)}")
            continue
        for path in sorted(directory.rglob("*")):
            if path.is_symlink():
                errors.append(f"symlink in frozen directory: {path.relative_to(root)}")
                continue
            if not path.is_file():
                continue
            rel = path.relative_to(root).as_posix()
            current[rel] = (
                logical_lines(path.read_text(encoding="utf-8", errors="replace")),
                digest(path),
            )

    for rel in sorted(set(current) - set(baseline)):
        errors.append(f"new file in frozen directory: {rel}")
    for rel in sorted(set(baseline) - set(current)):
        errors.append(f"frozen baseline file missing: {rel}")
    for rel, (base_lines, base_digest) in sorted(baseline.items()):
        if rel not in current:
            continue
        lines, current_digest = current[rel]
        if lines > base_lines:
            errors.append(f"{rel}: logical lines {lines} exceed baseline {base_lines}")
        if current_digest != base_digest and rel not in allowlist:
            errors.append(f"{rel}: frozen file changed without allowlist entry")
    info = {
        "frozen_files": len(baseline),
        "frozen_logical_lines": sum(lines for lines, _ in baseline.values()),
    }
    return errors, info


def check_profiles(root: Path) -> list[str]:
    errors: list[str] = []
    _, profile_baseline, baseline_errors = load_baseline(root)
    errors.extend(baseline_errors)
    for profile in PROFILES:
        path = root / profile
        if path.is_symlink():
            errors.append(f"profile directory is a symlink: {profile}")
            continue
        if not path.is_dir():
            errors.append(f"missing profile directory under components: {profile}")
            continue
        for child in path.rglob("*"):
            if child.is_symlink():
                errors.append(f"symlink in profile directory: {child.relative_to(root)}")
        files = [p for p in path.rglob("*") if p.is_file() and p.suffix in (".c", ".h")]
        if not files:
            errors.append(f"profile directory has no C/H files: {profile}")
    for rel in sorted(profile_baseline):
        path = root / rel
        if not path.is_file() or path.is_symlink():
            errors.append(f"baseline profile file missing or relocated: {rel}")

    domains = root / "domains"
    if domains.is_dir():
        for path in domains.rglob("*"):
            rel = path.relative_to(domains).as_posix()
            parts = set(path.relative_to(domains).parts)
            if parts & PROFILE_ALIAS_PARTS or rel in PROFILE_ALIAS_PARTS:
                errors.append(f"domains contains profile migration/alias path: domains/{rel}")
            if path.is_symlink():
                target = str(path.resolve())
                if any(profile in target for profile in PROFILES):
                    errors.append(f"domains symlink aliases a profile component: domains/{rel}")
            if path.is_file() and path.suffix in (".c", ".h"):
                text = path.read_text(encoding="utf-8", errors="replace")
                if PROFILE_INCLUDE.search(text):
                    errors.append(f"domains includes a profile component: domains/{rel}")
    return errors


def check_mutable(root: Path) -> tuple[list[str], dict[str, tuple[int, int]]]:
    errors: list[str] = []
    found = mutable_check.names(root)
    counts: dict[str, tuple[int, int]] = {}
    for tree, (max_entries, max_files) in MUTABLE_LIMITS.items():
        entries = sum(len(value) for key, value in found.items()
                      if key.startswith(tree + "/"))
        files = sum(1 for key in found if key.startswith(tree + "/"))
        counts[tree] = (entries, files)
        if entries > max_entries:
            errors.append(
                f"{tree}: mutable globals {entries} exceed baseline {max_entries}")
        if files > max_files:
            errors.append(
                f"{tree}: mutable-global files {files} exceed baseline {max_files}")
    exceptions = root / EXCEPTIONS_REL
    if exceptions.is_file():
        for number, raw in enumerate(exceptions.read_text(encoding="utf-8").splitlines(), 1):
            line = raw.strip()
            if not line or line.startswith("#"):
                continue
            path = line.split()[0]
            if any(path.startswith(tree + "/") for tree in METERING_TREES):
                errors.append(
                    f"{EXCEPTIONS_REL}:{number}: metering tree entry is not allowed: {path}")
    return errors, counts


def check_repository(root: Path) -> tuple[list[str], str]:
    frozen_errors, frozen_info = check_frozen(root)
    profile_errors = check_profiles(root)
    mutable_errors, mutable_counts = check_mutable(root)
    errors = frozen_errors + profile_errors + mutable_errors
    summary = (
        f"frozen {frozen_info['frozen_files']} files / "
        f"{frozen_info['frozen_logical_lines']} logical lines; "
        f"stategrid {mutable_counts[STG_TARGET][0]}/{mutable_counts[STG_TARGET][1]}, "
        f"idis {mutable_counts[IDIS_TARGET][0]}/{mutable_counts[IDIS_TARGET][1]}, "
        f"profiles {mutable_counts[PROFILES[0]][0]}/{mutable_counts[PROFILES[0]][1]} "
        f"and {mutable_counts[PROFILES[1]][0]}/{mutable_counts[PROFILES[1]][1]}"
    )
    return errors, summary


def make_fixture(root: Path) -> dict[str, str]:
    for frozen in FROZEN_DIRS:
        (root / STG_TARGET / frozen).mkdir(parents=True, exist_ok=True)
    (root / "domains").mkdir(parents=True, exist_ok=True)
    (root / "components/profiles/stategrid_single").mkdir(parents=True, exist_ok=True)
    (root / "components/profiles/idis_pack3").mkdir(parents=True, exist_ok=True)
    (root / "tools/checks").mkdir(parents=True, exist_ok=True)
    (root / "tools/module_test_owners.txt").write_text("", encoding="utf-8")
    (root / "components/profiles/stategrid_single/keep.h").write_text(
        "int sg_profile(void);\n", encoding="utf-8")
    (root / "components/profiles/idis_pack3/keep.h").write_text(
        "int idis_profile(void);\n", encoding="utf-8")
    frozen_rel = f"{STG_TARGET}/protocol645/keep.c"
    frozen_text = "int keep(void)\n{\n    return 1;\n}\n"
    (root / frozen_rel).write_text(frozen_text, encoding="utf-8")
    auxiliary_rel = f"{STG_TARGET}/protocol645/generated/keep.inc"
    (root / auxiliary_rel).parent.mkdir(parents=True, exist_ok=True)
    (root / auxiliary_rel).write_text("enum { KEEP = 1 };\n", encoding="utf-8")

    stg_files = [
        ("a.c", 8), ("b.c", 1), ("c.c", 1), ("d.c", 1),
    ]
    for name, count in stg_files:
        path = root / STG_TARGET / "app" / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("\n".join(f"int stg_{name[0]}_{i};" for i in range(count)) + "\n",
                        encoding="utf-8")
    idis_files = [f"f{index}.c" for index in range(2)]
    for index, name in enumerate(idis_files):
        count = 5 if index == 0 else 4
        path = root / IDIS_TARGET / "app" / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("\n".join(f"int idis_{index}_{i};" for i in range(count)) + "\n",
                        encoding="utf-8")

    profile_lines = []
    for profile in PROFILES:
        for path in sorted((root / profile).rglob("*")):
            if path.is_file() and path.suffix in (".c", ".h"):
                profile_lines.append(
                    "profile " + path.relative_to(root).as_posix())
    frozen_lines = []
    for directory_name in FROZEN_DIRS:
        directory = root / STG_TARGET / directory_name
        for path in sorted(directory.rglob("*")):
            if path.is_file():
                rel = path.relative_to(root).as_posix()
                lines = logical_lines(path.read_text(encoding="utf-8", errors="replace"))
                frozen_lines.append(f"frozen {rel} {lines} {digest(path)}")
    baseline = (
        "# fixture baseline for check_domain_target_drift self-check\n"
        + "\n".join(frozen_lines + profile_lines) + "\n"
    )
    (root / BASELINE_REL).write_text(baseline, encoding="utf-8")
    (root / ALLOWLIST_REL).write_text(
        "# fixture allowlist: path<TAB>reason<TAB>YYYY-MM-DD\n", encoding="utf-8")
    (root / EXCEPTIONS_REL).write_text(
        "# Mutable-global growth exceptions.\n", encoding="utf-8")
    return {"frozen": frozen_rel, "aux": auxiliary_rel,
            "stg": f"{STG_TARGET}/app/a.c", "profile": f"{PROFILES[0]}/keep.h"}


def self_check() -> list[str]:
    failures: list[str] = []
    with tempfile.TemporaryDirectory(prefix="domain-target-drift-") as temporary:
        base = Path(temporary)
        root = base / "clean"
        root.mkdir()
        paths = make_fixture(root)
        errors, _ = check_repository(root)
        if errors:
            failures.append("clean fixture rejected: " + "; ".join(errors))

        def fresh(name: str) -> tuple[Path, dict[str, str]]:
            case = base / name
            case.mkdir()
            return case, make_fixture(case)

        case, _ = fresh("new-frozen")
        (case / STG_TARGET / "protocol645/new.c").write_text(
            "int new_file;\n", encoding="utf-8")
        if not any("new file in frozen directory" in e
                   for e in check_repository(case)[0]):
            failures.append("new frozen file was not rejected")

        case, _ = fresh("grown-lines")
        rel = paths["frozen"]
        path = case / rel
        path.write_text(path.read_text(encoding="utf-8") + "int grown;\n",
                        encoding="utf-8")
        if not any("exceed baseline" in e for e in check_repository(case)[0]):
            failures.append("frozen logical-line growth was not rejected")

        case, _ = fresh("unlisted-change")
        path = case / rel
        path.write_text(path.read_text(encoding="utf-8").replace("return 1", "return 2"),
                        encoding="utf-8")
        if not any("without allowlist entry" in e
                   for e in check_repository(case)[0]):
            failures.append("unregistered frozen edit was not rejected")

        case, _ = fresh("allowlisted-change")
        path = case / rel
        path.write_text(path.read_text(encoding="utf-8").replace("return 1", "return 2"),
                        encoding="utf-8")
        with (case / ALLOWLIST_REL).open("a", encoding="utf-8") as handle:
            handle.write(f"{rel}\tbugfix reviewed\t2026-12-17\n")
        if check_repository(case)[0]:
            failures.append("valid allowlist entry was rejected")

        case, _ = fresh("profile-moved")
        shutil.rmtree(case / PROFILES[0])
        if not any("missing profile directory" in e
                   for e in check_repository(case)[0]):
            failures.append("profile migration was not rejected")

        case, _ = fresh("profile-alias")
        (case / "domains/profiles/stategrid_single").mkdir(parents=True)
        (case / "domains/profiles/stategrid_single/alias.h").write_text(
            "int alias;\n", encoding="utf-8")
        if not any("profile migration/alias" in e
                   for e in check_repository(case)[0]):
            failures.append("domains profile alias was not rejected")

        case, _ = fresh("mutable-growth")
        path = case / paths["stg"]
        path.write_text(path.read_text(encoding="utf-8") + "int stg_extra;\n",
                        encoding="utf-8")
        if not any("mutable globals" in e and "exceed baseline" in e
                   for e in check_repository(case)[0]):
            failures.append("mutable-global growth was not rejected")

        case, _ = fresh("mutable-file-growth")
        path = case / paths["stg"]
        lines = path.read_text(encoding="utf-8").splitlines()
        path.write_text("\n".join(lines[:-1]) + "\n", encoding="utf-8")
        (case / STG_TARGET / "app" / "extra.c").write_text(
            "int stg_extra_file;\n", encoding="utf-8")
        if not any("mutable-global files" in e and "exceed baseline" in e
                   for e in check_repository(case)[0]):
            failures.append("mutable-global file growth was not rejected")

        case, _ = fresh("profile-global")
        path = case / "components/profiles/stategrid_single/extra.c"
        path.write_text("int profile_global;\n", encoding="utf-8")
        if not any(f"{PROFILES[0]}: mutable globals" in e
                   for e in check_repository(case)[0]):
            failures.append("profile mutable-global growth was not rejected")

        case, _ = fresh("metering-exception")
        with (case / EXCEPTIONS_REL).open("a", encoding="utf-8") as handle:
            handle.write(
                f"{IDIS_TARGET}/app/a.c\textra\tallow\t2027-01-31\tverifier\n")
        if not any("metering tree entry is not allowed" in e
                   for e in check_repository(case)[0]):
            failures.append("metering exception entry was not rejected")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"domain-target drift self-check: {failure}", file=sys.stderr)
        return 1
    if args.self_check:
        print("domain-target drift self-check ok")
        return 0
    root = args.root.resolve()
    errors, summary = check_repository(root)
    for error in errors:
        print(f"error: {error}")
    if errors:
        print("domain-target drift: FAILED")
        return 1
    print(f"domain-target drift ok ({summary})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
