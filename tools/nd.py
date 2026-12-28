#!/usr/bin/env python3
"""Unified developer and AI-agent CLI for modular-001.

Subcommands:
  nd check --affected [--base REF] [--changed-files f1,f2]
           [--tier L0|L1|L2|L3] [--plan] [--json]
  nd release tag ...        (validate/create rel/<line>/<product>/vX.Y.Z tags)
  nd branch check [--max-age-days 3] [--strict] [--self-check]
"""
from __future__ import annotations

import argparse
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(TOOLS / "lib"))
import affected
import release_tag


def _cmd_check(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(prog="nd check")
    parser.add_argument("--affected", action="store_true",
                        help="select checks from the dependency graph")
    parser.add_argument("--base", help="git base ref for <base>...HEAD diff")
    parser.add_argument("--changed-files",
                        help="comma-separated deterministic changed-file input")
    parser.add_argument("--tier", choices=("L0", "L1", "L2", "L3"), default="L0")
    parser.add_argument("--plan", action="store_true",
                        help="print the execution plan without running it")
    parser.add_argument("--json", action="store_true",
                        help="machine-readable JSON (use with --plan)")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args(argv)
    root = args.root.resolve()
    changed = args.changed_files.split(",") if args.changed_files else None
    try:
        plan = affected.compute_plan(root, changed_files=changed, base=args.base)
    except affected.AffectedError as error:
        print(f"nd check: {error}", file=sys.stderr)
        return 2
    if args.plan:
        print(plan.to_json() if args.json else plan.to_text())
        return 0
    started = time.time()
    tier = args.tier
    if tier == "L3":
        result = affected.execute_tier(plan, root, "L3")
        print(f"[nd] L3 full matrix finished in {time.time() - started:.2f}s")
        return result
    result = affected.execute_tier(plan, root, tier)
    print(f"[nd] {tier} (mode={plan.mode}, targets={len(plan.affected_targets)}) "
          f"finished in {time.time() - started:.2f}s")
    return result


def _cmd_release(argv: list[str]) -> int:
    if not argv or argv[0] != "tag":
        print("nd release: expected 'tag' subcommand", file=sys.stderr)
        return 2
    return release_tag.main(argv[1:])


def _cmd_branch(argv: list[str]) -> int:
    if not argv or argv[0] != "check":
        print("nd branch: expected 'check' subcommand", file=sys.stderr)
        return 2
    parser = argparse.ArgumentParser(prog="nd branch check")
    parser.add_argument("--max-age-days", type=float, default=3.0)
    parser.add_argument("--strict", action="store_true",
                        help="return non-zero when the branch exceeds the limit")
    parser.add_argument("--base", help="base branch (default main or origin/main)")
    parser.add_argument("--self-check", action="store_true")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args(argv[1:])
    if args.self_check:
        failures = affected.branch_self_check()
        if failures:
            for failure in failures:
                print(f"branch self-check: {failure}", file=sys.stderr)
            return 1
        print("branch self-check ok (1-day branch passes, 5-day branch warns)")
        return 0
    root = args.root.resolve()
    try:
        info = affected.branch_age(root, base=args.base,
                                   max_age_days=args.max_age_days)
    except affected.AffectedError as error:
        print(f"nd branch check: {error}", file=sys.stderr)
        return 2
    print(f"[nd] branch age {info['age_days']} days "
          f"(limit {info['max_age_days']} days, base {info['base']})")
    if info["exceeded"]:
        print(f"WARNING: branch has been diverged for {info['age_days']} days "
              f"(> {info['max_age_days']} days); split or rebase/merge the change",
              file=sys.stderr)
        if args.strict:
            return 1
    return 0


def main(argv: list[str] | None = None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    if not argv or argv[0] in ("-h", "--help"):
        print(__doc__)
        return 0
    command, rest = argv[0], argv[1:]
    if command == "check":
        return _cmd_check(rest)
    if command == "release":
        return _cmd_release(rest)
    if command == "branch":
        return _cmd_branch(rest)
    print(f"nd: unknown command {command!r}", file=sys.stderr)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
