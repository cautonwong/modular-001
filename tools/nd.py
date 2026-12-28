#!/usr/bin/env python3
"""Unified developer and AI-agent CLI for modular-001.

Subcommands:
  nd check --affected [--base REF] [--changed-files f1,f2]
           [--tier L0|L1|L2|L3] [--plan] [--json]
  nd new {target,domain,board,driver,protocol} ... [--root DIR] [--json]
  nd flash <line>/<product> [--elf PATH] [--tool auto|probe-rs|openocd|esptool|uf2]
           [--dry-run] [--json]
  nd rtt <line>/<product> [--dry-run] [--json]
  nd config explain <line>/<product> [--elf-budgets-json PATH] [--json]
  nd release tag ...        (validate/create rel/<line>/<product>/vX.Y.Z tags)
  nd branch check [--max-age-days 3] [--strict] [--self-check]
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(TOOLS / "lib"))
import affected
import config_solver
import flasher
import release_tag
import scaffold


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


def _cmd_new(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(prog="nd new")
    sub = parser.add_subparsers(dest="kind", required=True)

    def add_common(command: argparse.ArgumentParser) -> None:
        command.add_argument("--root", type=Path, default=ROOT)
        command.add_argument("--json", action="store_true")

    target = sub.add_parser("target")
    target.add_argument("spec")
    target.add_argument("--soc", required=True)
    target.add_argument("--rtos", default="baremetal")
    target.add_argument("--domain")
    add_common(target)

    domain = sub.add_parser("domain")
    domain.add_argument("name")
    add_common(domain)

    driver = sub.add_parser("driver")
    driver.add_argument("spec")
    add_common(driver)

    board = sub.add_parser("board")
    board.add_argument("spec")
    add_common(board)

    protocol = sub.add_parser("protocol")
    protocol.add_argument("name")
    add_common(protocol)

    args = parser.parse_args(argv)
    root = args.root.resolve()
    try:
        if args.kind == "target":
            files = scaffold.new_target(root, args.spec, args.soc,
                                        args.rtos, args.domain)
        elif args.kind == "domain":
            files = scaffold.new_domain(root, args.name)
        elif args.kind == "driver":
            files = scaffold.new_driver(root, args.spec)
        elif args.kind == "board":
            files = scaffold.new_board(root, args.spec)
        else:
            files = scaffold.new_protocol(root, args.name)
    except scaffold.ScaffoldError as error:
        if args.json:
            print(json.dumps({"ok": False, "kind": args.kind,
                              "error": str(error)}, indent=2))
        else:
            print(f"nd new {args.kind}: {error}", file=sys.stderr)
        return 1
    if args.json:
        print(json.dumps({"ok": True, "kind": args.kind,
                          "root": str(root), "files": files}, indent=2))
    else:
        print(f"created {len(files)} file(s) for {args.kind}:")
        for relative in files:
            print(f"  {relative}")
    return 0


def _run_flasher(argv: list[str], rtt: bool) -> int:
    name = "rtt" if rtt else "flash"
    parser = argparse.ArgumentParser(prog=f"nd {name}")
    parser.add_argument("spec")
    if not rtt:
        parser.add_argument("--elf")
        parser.add_argument("--tool",
                            choices=("auto", "probe-rs", "openocd", "esptool", "uf2"),
                            default="auto")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args(argv)
    root = args.root.resolve()
    try:
        plan = flasher.plan(root, args.spec,
                            elf=getattr(args, "elf", None),
                            tool=getattr(args, "tool", "auto"), rtt=rtt)
    except flasher.FlasherError as error:
        if args.json:
            print(json.dumps({"ok": False, "error": str(error)}, indent=2))
        else:
            print(f"nd {name}: {error}", file=sys.stderr)
        return 2
    plan["dry_run"] = bool(args.dry_run)
    if args.json:
        print(json.dumps(plan, indent=2))
    else:
        print(f"target: {plan['target']} soc={plan['soc']} tool={plan['tool']}")
        print("command: " + " ".join(plan["command"]))
        if plan["install_hint"]:
            print(f"install: {plan['install_hint']}")
    if args.dry_run:
        return 0
    if not plan["available"]:
        print(f"nd {name}: {plan['install_hint']}", file=sys.stderr)
        return 1
    if not rtt and not plan["elf_exists"]:
        print(f"nd {name}: ELF not found: {plan['elf']}", file=sys.stderr)
        return 1
    result = subprocess.run(plan["command"], cwd=root)
    return result.returncode


def _cmd_config(argv: list[str]) -> int:
    if not argv or argv[0] != "explain":
        print("nd config: expected 'explain' subcommand", file=sys.stderr)
        return 2
    parser = argparse.ArgumentParser(prog="nd config explain")
    parser.add_argument("spec")
    parser.add_argument("--elf-budgets-json")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args(argv[1:])
    try:
        report = config_solver.explain(args.root.resolve(), args.spec,
                                       args.elf_budgets_json)
    except Exception as error:  # noqa: BLE001 - product/solver diagnostics
        if args.json:
            print(json.dumps({"ok": False, "error": str(error)}, indent=2))
        else:
            print(f"nd config explain: {error}", file=sys.stderr)
        return 1
    if args.json:
        print(config_solver.json.dumps(report, indent=2, sort_keys=True))
    else:
        print(config_solver.explain_text(report))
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
    if command == "new":
        return _cmd_new(rest)
    if command == "flash":
        return _run_flasher(rest, rtt=False)
    if command == "rtt":
        return _run_flasher(rest, rtt=True)
    if command == "config":
        return _cmd_config(rest)
    print(f"nd: unknown command {command!r}", file=sys.stderr)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
