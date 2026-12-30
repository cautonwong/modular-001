#!/usr/bin/env python3
"""Let the stategrid frozen legacy scope shrink monotonically.

The baseline comes from docs/design/domain-target-boundary.md (D1) and is
stored in domain_target_drift_baseline.txt: the legacy stategrid file paths,
the baseline file count and the baseline logical-line total. The current file
set must be a subset of the baseline paths, and total files/logical lines must
not exceed the recorded counts. Whole-file deletion and rewrite slimming are
allowed; no new legacy file is allowed. After a slimming wave,
--ratchet-down tightens the baseline to the current totals and never raises it.

The profile components must stay under components/profiles/{stategrid_single,
idis_pack3} with no domains copy, alias, symlink, or include redirect.
Variable-global counts for the two metering targets and both profiles must not
exceed the D1 ledger limits (stategrid 2/1, idis 9/2, profiles 0/0 and 0/0), and
tools/mutable_globals_exceptions.txt must stay free of metering-tree entries.

A self-check fixture runs on every invocation and proves the clean case passes
while new legacy files, logical-line growth, legal deletion, whole-file rewrite,
ratchet-down refusal of growth, profile migration/aliasing, mutable-global
growth and a metering exception all behave.
"""
from __future__ import annotations

import argparse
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
    STG_TARGET: (2, 1),
    IDIS_TARGET: (9, 2),
    PROFILES[0]: (0, 0),
    PROFILES[1]: (0, 0),
}
METERING_TREES = (STG_TARGET, IDIS_TARGET, PROFILES[0], PROFILES[1])
BASELINE_REL = "tools/checks/domain_target_drift_baseline.txt"
EXCEPTIONS_REL = "tools/mutable_globals_exceptions.txt"
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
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


def render_baseline(current: dict[str, int],
                    profiles: set[str] | None = None) -> str:
    lines = [
        "# D2 monotonic legacy slimming baseline for "
        "tools/checks/check_domain_target_drift.py",
        "# Format: `legacy_files <count>`, `legacy_lines <logical_lines>`, "
        "one `legacy <path>` entry and one `profile <path>` entry.",
        "# The current legacy set must be a subset of `legacy` and totals must",
        "# not exceed the recorded counts; deletion and rewrite slimming pass.",
        "# Tighten with tools/checks/check_domain_target_drift.py "
        "--ratchet-down; it never raises.",
        f"legacy_files {len(current)}",
        f"legacy_lines {sum(current.values())}",
    ]
    lines.extend(f"legacy {path}" for path in sorted(current))
    lines.extend(f"profile {path}" for path in sorted(profiles or ()))
    return "\n".join(lines) + "\n"


def load_baseline(root: Path) -> tuple[set[str], set[str], int | None,
                                       int | None, list[str]]:
    path = root / BASELINE_REL
    paths: set[str] = set()
    profiles: set[str] = set()
    files = None
    lines = None
    errors: list[str] = []
    if not path.is_file():
        return paths, profiles, files, lines, [
            f"missing baseline file: {BASELINE_REL}"]
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        fields = line.split()
        where = f"{BASELINE_REL}:{number}"
        if fields[0] == "legacy_files":
            if len(fields) != 2 or not fields[1].isdigit():
                errors.append(f"{where}: expected `legacy_files <count>`")
                continue
            if files is not None:
                errors.append(f"{where}: duplicate legacy_files header")
                continue
            files = int(fields[1])
            continue
        if fields[0] == "legacy_lines":
            if len(fields) != 2 or not fields[1].isdigit():
                errors.append(f"{where}: expected `legacy_lines <count>`")
                continue
            if lines is not None:
                errors.append(f"{where}: duplicate legacy_lines header")
                continue
            lines = int(fields[1])
            continue
        if fields[0] == "legacy":
            if len(fields) != 2:
                errors.append(f"{where}: expected `legacy <path>`")
                continue
            rel = fields[1]
            if not any(rel.startswith(prefix) for prefix in FROZEN_PREFIXES):
                errors.append(
                    f"{where}: path is outside the legacy directories: {rel}")
                continue
            if rel in paths:
                errors.append(f"{where}: duplicate legacy baseline: {rel}")
                continue
            paths.add(rel)
            continue
        if fields[0] == "profile":
            if len(fields) != 2 or not any(
                    fields[1].startswith(profile + "/") for profile in PROFILES):
                errors.append(f"{where}: expected `profile <profile-path>`")
                continue
            if fields[1] in profiles:
                errors.append(f"{where}: duplicate profile baseline: {fields[1]}")
                continue
            profiles.add(fields[1])
            continue
        errors.append(f"{where}: unknown baseline row: {line}")
    if files is None:
        errors.append(f"{BASELINE_REL}: missing `legacy_files <count>` header")
    if lines is None:
        errors.append(f"{BASELINE_REL}: missing `legacy_lines <count>` header")
    if files is not None and files != len(paths):
        errors.append(
            f"{BASELINE_REL}: legacy_files {files} != {len(paths)} legacy paths")
    return paths, profiles, files, lines, errors


def scan_legacy(root: Path) -> tuple[dict[str, int], list[str]]:
    current: dict[str, int] = {}
    errors: list[str] = []
    for directory_name in FROZEN_DIRS:
        directory = root / STG_TARGET / directory_name
        if directory.is_symlink():
            errors.append(
                "legacy directory is a symlink: "
                f"{directory.relative_to(root)}")
            continue
        if not directory.exists():
            # Git drops empty directories once all legacy files inside are deleted.
            continue
        if not directory.is_dir():
            errors.append(
                "legacy directory is not a directory: "
                f"{directory.relative_to(root)}")
            continue
        for path in sorted(directory.rglob("*")):
            if path.is_symlink():
                errors.append(f"symlink in legacy directory: {path.relative_to(root)}")
                continue
            if not path.is_file():
                continue
            rel = path.relative_to(root).as_posix()
            current[rel] = logical_lines(
                path.read_text(encoding="utf-8", errors="replace"))
    return current, errors


def check_frozen(root: Path) -> tuple[list[str], dict[str, int]]:
    baseline_paths, _, base_files, base_lines, errors = load_baseline(root)
    current, scan_errors = scan_legacy(root)
    errors.extend(scan_errors)
    for rel in sorted(set(current) - baseline_paths):
        errors.append(f"new legacy file not in baseline: {rel}")
    total_files = len(current)
    total_lines = sum(current.values())
    if base_files is not None and total_files > base_files:
        errors.append(
            f"legacy file count {total_files} exceeds baseline {base_files}")
    if base_lines is not None and total_lines > base_lines:
        errors.append(
            f"legacy logical lines {total_lines} exceed baseline {base_lines}")
    info = {
        "legacy_files": total_files,
        "legacy_lines": total_lines,
        "baseline_files": base_files,
        "baseline_lines": base_lines,
    }
    return errors, info


def check_profiles(root: Path) -> list[str]:
    errors: list[str] = []
    _, profile_baseline, _, _, baseline_errors = load_baseline(root)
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
        f"legacy {frozen_info['legacy_files']} files / "
        f"{frozen_info['legacy_lines']} logical lines "
        f"(baseline {frozen_info['baseline_files']} / "
        f"{frozen_info['baseline_lines']}); "
        f"stategrid {mutable_counts[STG_TARGET][0]}/{mutable_counts[STG_TARGET][1]}, "
        f"idis {mutable_counts[IDIS_TARGET][0]}/{mutable_counts[IDIS_TARGET][1]}, "
        f"profiles {mutable_counts[PROFILES[0]][0]}/{mutable_counts[PROFILES[0]][1]} "
        f"and {mutable_counts[PROFILES[1]][0]}/{mutable_counts[PROFILES[1]][1]}"
    )
    return errors, summary


def ratchet_down(root: Path) -> tuple[list[str], str | None]:
    baseline_paths, profile_baseline, base_files, base_lines, errors = \
        load_baseline(root)
    current, scan_errors = scan_legacy(root)
    errors.extend(scan_errors)
    if errors:
        return errors, None
    new_files = sorted(set(current) - baseline_paths)
    if new_files:
        errors.append(
            "cannot ratchet down: new legacy file(s) not in baseline: "
            + ", ".join(new_files))
    total_files = len(current)
    total_lines = sum(current.values())
    if base_files is not None and total_files > base_files:
        errors.append(
            f"cannot ratchet down: legacy file count {total_files} exceeds "
            f"baseline {base_files}")
    if base_lines is not None and total_lines > base_lines:
        errors.append(
            f"cannot ratchet down: legacy logical lines {total_lines} "
            f"exceed baseline {base_lines}")
    if errors:
        return errors, None
    text = render_baseline(current, profile_baseline)
    path = root / BASELINE_REL
    unchanged = (
        path.is_file()
        and path.read_text(encoding="utf-8") == text
        and base_files == total_files
        and base_lines == total_lines
        and baseline_paths == set(current)
    )
    if not unchanged:
        path.write_text(text, encoding="utf-8")
    summary = (
        f"{total_files} files / {total_lines} logical lines "
        f"(was {base_files} / {base_lines})"
    )
    return [], summary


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
        ("a.c", 2),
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
    legacy: dict[str, int] = {}
    for directory_name in FROZEN_DIRS:
        directory = root / STG_TARGET / directory_name
        for path in sorted(directory.rglob("*")):
            if path.is_file():
                rel = path.relative_to(root).as_posix()
                legacy[rel] = logical_lines(
                    path.read_text(encoding="utf-8", errors="replace"))
    profile_paths = {line.split(" ", 1)[1] for line in profile_lines}
    baseline = render_baseline(legacy, profile_paths)
    (root / BASELINE_REL).write_text(baseline, encoding="utf-8")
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

        case, _ = fresh("new-legacy")
        (case / STG_TARGET / "protocol645/new.c").write_text(
            "int new_file;\n", encoding="utf-8")
        if not any("new legacy file" in e
                   for e in check_repository(case)[0]):
            failures.append("new legacy file was not rejected")

        case, _ = fresh("grown-lines")
        rel = paths["frozen"]
        path = case / rel
        path.write_text(path.read_text(encoding="utf-8") + "int grown;\n",
                        encoding="utf-8")
        if not any("logical lines" in e and "exceed baseline" in e
                   for e in check_repository(case)[0]):
            failures.append("legacy logical-line growth was not rejected")

        case, _ = fresh("rewrite-slimmer")
        path = case / rel
        path.write_text("int keep(void)\n{\n    return 2;\n}\n", encoding="utf-8")
        if check_repository(case)[0]:
            failures.append("same-size whole-file rewrite was rejected")

        case, _ = fresh("delete-file")
        (case / paths["aux"]).unlink()
        if check_repository(case)[0]:
            failures.append("legal legacy file deletion was rejected")
        errors, summary = ratchet_down(case)
        baseline = (case / BASELINE_REL).read_text(encoding="utf-8")
        if errors or summary is None:
            failures.append("ratchet-down after deletion was refused: "
                            + "; ".join(errors))
        elif ("legacy_files 1" not in baseline
              or "legacy_lines 4" not in baseline
              or paths["aux"] in baseline
              or check_repository(case)[0]):
            failures.append("ratchet-down did not lower the baseline")

        case, _ = fresh("ratchet-refuses-growth")
        path = case / rel
        path.write_text(path.read_text(encoding="utf-8") + "int grown;\n",
                        encoding="utf-8")
        before = (case / BASELINE_REL).read_text(encoding="utf-8")
        errors, summary = ratchet_down(case)
        after = (case / BASELINE_REL).read_text(encoding="utf-8")
        if not errors or summary is not None or before != after:
            failures.append("ratchet-down did not refuse growth")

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
    parser.add_argument("--ratchet-down", action="store_true")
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
    if args.ratchet_down:
        errors, summary = ratchet_down(root)
        for error in errors:
            print(f"error: {error}", file=sys.stderr)
        if errors:
            print("domain-target drift ratchet: FAILED", file=sys.stderr)
            return 1
        print(f"domain-target drift baseline ratcheted down ({summary})")
        return 0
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
