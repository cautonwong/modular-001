#!/usr/bin/env python3
"""Charter, design, plan, guide and target-README records must cite repo
paths or gates, not ephemeral or out-of-repo evidence.

A /tmp path is gone after a reboot or a cleanup, and a /home, /root,
/var/tmp, /mnt, home-relative, parent-relative or Windows path exists only on
one machine, so a reader cannot reproduce the claim. Untracked design and plan
records are scanned too. Command examples that need a scratch directory belong
in the guides, not in a design or plan record.
"""
from __future__ import annotations

import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
# Root charter docs, every docs/ markdown record (design, plans, ADR, guides)
# and each target README. AGENTS.md keeps its operational worktree note; the
# checker only rejects personal home, temporary and Windows paths.
SCAN_ROOTS = ("README.md", "AGENTS.md", "ENDSTATE.md", "ARCHITECTURE.md",
              "docs", "targets")


def tracked_markdown(root: Path) -> list[Path]:
    result = subprocess.run(
        ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard",
         "--", *SCAN_ROOTS],
        cwd=root, check=True, capture_output=True, text=True,
    )
    names = []
    for name in result.stdout.split("\0"):
        if not name.endswith(".md"):
            continue
        parts = name.split("/")
        if parts[0] == "targets" and parts[-1] != "README.md":
            continue
        names.append(name)
    return [root / name for name in names]


EPHEMERAL = re.compile(
    r"(?:(?<![\w.-])/(?:tmp|home|root|var/tmp|mnt|dev/shm|Users)(?:/|\b)"
    r"|(?<![\w.-])~/"
    r"|\$(?:HOME|\{HOME\})/"
    r"|(?<![\w.])\.\./(?!\.)"
    r"|[A-Za-z]:\\)")


LINK_TARGET = re.compile(r"\]\(([^)]+)\)")


def strip_internal_links(line: str, path: Path, root: Path,
                         root_resolved: Path | None = None) -> str:
    """Markdown links that resolve inside the repo are not out-of-repo paths."""
    if "](" not in line:
        return line
    if root_resolved is None:
        root_resolved = root.resolve()
    root_str = str(root_resolved)

    def keep_internal(match: re.Match[str]) -> str:
        target = match.group(1)
        if target.startswith(("http://", "https://", "#", "mailto:")):
            return match.group(0)
        resolved = os.path.normpath(
            os.path.join(str(path.parent), target.split("#", 1)[0]))
        if resolved == root_str or resolved.startswith(root_str + os.sep):
            return "](repo-link)"
        return match.group(0)

    return LINK_TARGET.sub(keep_internal, line)


def ephemeral_reference(line: str) -> bool:
    return EPHEMERAL.search(line) is not None


RETIRED_INSTRUCTIONS = ("application/", "product.yaml", "check_components",
                        "91-case", "212 B slack", "CMake GLOB")
INSTRUCTION_FILES = ("AGENTS.md", "CLAUDE.md")
RULE_FILE = Path(".opencodereview/rule.json")


def instruction_failures(root: Path) -> list[str]:
    """Root instructions must not drift back to retired repo facts."""
    errors: list[str] = []
    for name in INSTRUCTION_FILES:
        path = root / name
        if not path.exists():
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        for needle in RETIRED_INSTRUCTIONS:
            if needle in text:
                errors.append(f"{name}: retired instruction reference {needle!r}")
        for target in LINK_TARGET.findall(text):
            if target.startswith(("http://", "https://", "#", "mailto:")):
                continue
            resolved = (path.parent / target.split("#", 1)[0]).resolve()
            if not resolved.exists():
                errors.append(f"{name}: broken internal link {target!r}")
    rules_path = root / RULE_FILE
    if rules_path.exists():
        try:
            data = json.loads(rules_path.read_text(encoding="utf-8"))
        except (OSError, ValueError) as error:
            errors.append(f"{RULE_FILE}: invalid JSON: {error}")
            return errors
        rules = data.get("rules", []) if isinstance(data, dict) else []
        if not isinstance(rules, list):
            errors.append(f"{RULE_FILE}: rules must be a list")
            rules = []
        for index, rule in enumerate(rules):
            if not isinstance(rule, dict):
                errors.append(f"{RULE_FILE}: rule #{index} must be an object")
                continue
            pattern = rule.get("path")
            if not isinstance(pattern, str) or not pattern:
                errors.append(f"{RULE_FILE}: rule #{index} missing path")
                continue
            if not list(root.glob(pattern)):
                errors.append(f"{RULE_FILE}: rule path {pattern!r} matches nothing")
            prose = str(rule.get("rule", ""))
            for needle in RETIRED_INSTRUCTIONS:
                if needle in prose:
                    errors.append(
                        f"{RULE_FILE}: retired instruction reference {needle!r}")
    return errors


DOC_REF = re.compile(r"(?<![\w./-])(docs/[A-Za-z0-9_./-]+\.md)")


def link_failures(root: Path) -> list[str]:
    """Tracked markdown links and docs/ references must resolve in the repo."""
    result = subprocess.run(
        ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
        cwd=root, check=True, capture_output=True, text=True)
    known = {name for name in result.stdout.split("\0") if name}
    errors: list[str] = []
    root_str = str(root.resolve())
    for path in tracked_markdown(root):
        relative = path.relative_to(root).as_posix()
        text = path.read_text(encoding="utf-8", errors="replace")
        for number, line in enumerate(text.splitlines(), start=1):
            for match in LINK_TARGET.finditer(line):
                target = match.group(1).strip()
                if target.startswith(("http://", "https://", "#", "mailto:")):
                    continue
                target = target.split("#", 1)[0]
                if not target:
                    continue
                resolved = os.path.normpath(
                    os.path.join(str(path.parent), target))
                if resolved != root_str and not resolved.startswith(root_str + os.sep):
                    errors.append(
                        f"{relative}:{number}: broken internal link {match.group(1)!r}")
                    continue
                ref = os.path.relpath(resolved, root_str).replace(os.sep, "/")
                if ref not in known:
                    errors.append(
                        f"{relative}:{number}: broken internal link {match.group(1)!r}")
            for match in DOC_REF.finditer(line):
                ref = match.group(1)
                if ref not in known:
                    errors.append(
                        f"{relative}:{number}: broken doc reference {ref!r}")
    return errors


def failures(root: Path) -> list[str]:
    errors: list[str] = []
    root_resolved = root.resolve()
    for path in tracked_markdown(root):
        for number, line in enumerate(
                path.read_text(encoding="utf-8", errors="replace").splitlines(),
                start=1):
            if ephemeral_reference(strip_internal_links(line, path, root,
                                                        root_resolved)):
                errors.append(
                    f"{path.relative_to(root)}:{number}: design and plan "
                    "records must cite a repo path or a gate, not temporary "
                    "or out-of-repo evidence")
    return errors


def self_check() -> list[str]:
    errors: list[str] = []
    for text, expected in (("see /tmp/arena/design.md", True),
                           ("see /home/edge/evidence/design.md", True),
                           ("see /root/evidence/design.md", True),
                           ("see /var/tmp/evidence/design.md", True),
                           ("see /mnt/c/Users/edge/run.log", True),
                           ("see /Users/alice/work/log.txt", True),
                           ("see /dev/shm/run.log", True),
                           ("see ~/run.log", True),
                           ("see $HOME/run.log", True),
                           ("see ${HOME}/run.log", True),
                           ("see ../../outside/run.log", True),
                           ("see C:\\Users\\edge\\run.log", True),
                           ("see /homepage/design.md", False),
                           ("see /tmpfoo", False),
                           ("see docs/design/record-retrieval.md", False)):
        if ephemeral_reference(text) != expected:
            errors.append(f"self-check failed for {text!r}")
    with tempfile.TemporaryDirectory(prefix="doc-evidence-") as tmp:
        root = Path(tmp)
        (root / "docs/design").mkdir(parents=True)
        (root / "docs/plans").mkdir(parents=True)
        (root / "targets/board").mkdir(parents=True)
        (root / "docs/design/record-retrieval.md").write_text(
            "clean\n", encoding="utf-8")
        (root / "targets/board/README.md").write_text(
            "see docs/design/record-retrieval.md\n", encoding="utf-8")
        (root / "README.md").write_text("see AGENTS.md\n", encoding="utf-8")
        (root / "docs/adr").mkdir()
        (root / "docs/adr/0001.md").write_text("adr\n", encoding="utf-8")
        (root / "docs/design/clean.md").write_text(
            "see docs/design/record-retrieval.md\n", encoding="utf-8")
        (root / "docs/plans/clean.md").write_text(
            "see tools/ci_matrix.py\n", encoding="utf-8")
        subprocess.run(["git", "init", "-q"], cwd=root, check=True)
        subprocess.run(["git", "add", "-A"], cwd=root, check=True)
        (root / "docs/design/link.md").write_text(
            "see [ADR](../adr/0001.md)\n", encoding="utf-8")
        subprocess.run(["git", "add", "-A"], cwd=root, check=True)
        if failures(root):
            errors.append("self-check: an in-repo parent link was rejected")
        (root / "docs/design/dirty.md").write_text(
            "see /tmp/design-log\n", encoding="utf-8")
        subprocess.run(["git", "add", "-A"], cwd=root, check=True)
        reported = failures(root)
        if len(reported) != 1 or "docs/design/dirty.md" not in reported[0]:
            errors.append("self-check: the docs/design negative was not caught")
        (root / "docs/plans/dirty.md").write_text(
            "see /tmp/plan-log\n", encoding="utf-8")
        subprocess.run(["git", "add", "-A"], cwd=root, check=True)
        reported = failures(root)
        if len(reported) != 2 or not any(
                "docs/plans/dirty.md" in error for error in reported):
            errors.append("self-check: the docs/plans negative was not caught")
        (root / "docs/design/untracked.md").write_text(
            "see /tmp/untracked-log\n", encoding="utf-8")
        reported = failures(root)
        if len(reported) != 3 or not any(
                "docs/design/untracked.md" in error for error in reported):
            errors.append("self-check: the untracked record was not caught")
        (root / "AGENTS.md").write_text(
            "see docs/design/record-retrieval.md\n", encoding="utf-8")
        if instruction_failures(root):
            errors.append("self-check: clean root instructions were rejected")
        (root / "AGENTS.md").write_text(
            "see application/ports and [missing](docs/missing.md)\n",
            encoding="utf-8")
        reported = instruction_failures(root)
        if len(reported) != 2:
            errors.append("self-check: stale instruction text was not caught")
        (root / "AGENTS.md").write_text("see docs/design/record-retrieval.md\n",
                                        encoding="utf-8")
        (root / RULE_FILE).parent.mkdir(parents=True)
        (root / RULE_FILE).write_text(
            '{"rules": [{"path": "docs/**", "rule": "ok"}]}\n', encoding="utf-8")
        if instruction_failures(root):
            errors.append("self-check: a valid rule path was rejected")
        (root / RULE_FILE).write_text(
            '{"rules": [{"path": "application/**", "rule": "product.yaml"}]}\n',
            encoding="utf-8")
        reported = instruction_failures(root)
        if len(reported) != 2:
            errors.append("self-check: stale rule path was not caught")
        if link_failures(root):
            errors.append("self-check: valid document links were rejected")
        (root / "docs/design/broken-link.md").write_text(
            "see [gone](missing.md) and docs/design/missing.md\n",
            encoding="utf-8")
        subprocess.run(["git", "add", "-A"], cwd=root, check=True)
        reported = link_failures(root)
        if len(reported) != 2:
            errors.append(
                f"self-check: broken document links were not caught: {reported!r}")
    return errors


def main() -> int:
    errors = self_check()
    if errors:
        print("\n".join(errors))
        return 1
    if "--self-check" in sys.argv:
        print("design evidence self-check ok")
        return 0
    errors = failures(ROOT) + instruction_failures(ROOT) + link_failures(ROOT)
    if errors:
        print("\n".join(errors))
        print("design evidence: FAILED")
        return 1
    print("design evidence ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
