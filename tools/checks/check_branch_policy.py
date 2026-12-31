#!/usr/bin/env python3
"""Single-trunk branch naming policy and RC branch age gate."""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FORBIDDEN_PREFIXES = ("product/", "customer/", "client/", "line/",
                      "metering/", "energy_control/", "edge_ai/")
ALLOWED_PREFIXES = ("feat/", "fix/", "refactor/", "docs/", "chore/", "rc/")
NAME = re.compile(r"^[A-Za-z0-9._/-]+$")
RC_MAX_AGE_DAYS = 14.0


def validate_branches(branches: list[dict]) -> list[str]:
    errors: list[str] = []
    for branch in branches:
        name = branch["name"]
        if name == "main":
            continue
        if any(name.startswith(prefix) for prefix in FORBIDDEN_PREFIXES):
            errors.append(f"{name}: forbidden long-lived product/customer branch")
            continue
        if not any(name.startswith(prefix) and len(name) > len(prefix)
                   for prefix in ALLOWED_PREFIXES) or not NAME.match(name):
            errors.append(f"{name}: branch name outside allowed prefixes "
                          "main/feat/fix/refactor/docs/chore/rc")
            continue
        if name.startswith("rc/"):
            age = branch.get("rc_age_days")
            if age is not None and age > RC_MAX_AGE_DAYS:
                errors.append(
                    f"{name}: rc branch diverged {age:.1f} days "
                    f"(> {RC_MAX_AGE_DAYS:.0f} days)")
    return errors


def _git(root: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(["git", "-C", str(root), *args],
                          capture_output=True, text=True)


def _rc_age_days(root: Path, branch: str, now: float) -> float | None:
    base = _git(root, "rev-parse", "--verify", "main")
    if base.returncode != 0:
        return None
    merge = _git(root, "merge-base", "main", branch)
    if merge.returncode != 0:
        return None
    log = _git(root, "log", "--reverse", "--format=%ct",
               f"{merge.stdout.strip()}..{branch}")
    if log.returncode != 0:
        return None
    timestamps = [int(line.strip()) for line in log.stdout.splitlines()
                  if line.strip()]
    if not timestamps:
        return 0.0
    return max(0.0, (now - timestamps[0]) / 86400.0)


def collect_branches(root: Path) -> list[dict]:
    result = _git(root, "branch", "--format=%(refname:short)")
    if result.returncode != 0:
        raise RuntimeError(result.stderr.strip() or "git branch failed")
    names = [line.strip() for line in result.stdout.splitlines() if line.strip()]
    now = time.time()
    branches = []
    for name in names:
        if name.startswith("(") and "HEAD detached" in name:
            continue
        entry = {"name": name}
        if name.startswith("rc/"):
            entry["rc_age_days"] = _rc_age_days(root, name, now)
        branches.append(entry)
    return branches


def self_check() -> list[str]:
    failures = []
    good = [
        {"name": "main"},
        {"name": "feat/foo"},
        {"name": "rc/v1.0", "rc_age_days": 3.0},
    ]
    errors = validate_branches(good)
    if errors:
        failures.append(f"valid branches rejected: {errors}")
    for name in ("product/idis", "customer/acme", "line/metering",
                 "metering/smoke"):
        errors = validate_branches([{"name": name}])
        if not errors:
            failures.append(f"forbidden branch {name} accepted")
    errors = validate_branches([{"name": "rc/v1.0", "rc_age_days": 20.0}])
    if not any("rc branch" in error for error in errors):
        failures.append(f"expired rc branch accepted: {errors}")
    errors = validate_branches([{"name": "release/1.0"}])
    if not errors:
        failures.append("unknown branch prefix accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"branch-policy self-check: {failure}", file=sys.stderr)
        return 1
    print("branch-policy self-check ok: main/feat/rc<=14d pass; product/"
          "customer/client/line prefixes and stale rc reject")
    try:
        branches = collect_branches(args.root.resolve())
    except RuntimeError as error:
        print(f"branch-policy: {error}", file=sys.stderr)
        return 1
    errors = validate_branches(branches)
    for error in errors:
        print(f"branch-policy: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"branch policy ok ({len(branches)} local branches conform; "
          "no long-lived product/customer branches)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
