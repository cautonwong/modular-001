#!/usr/bin/env python3
"""Dependency-graph affected closure and CI tier planning.

Reads the existing unit descriptors (`modules/*/module.cmake`,
`targets/*/*/module.cmake`) and the product recipes
(`targets/*/*/product.toml`) rather than keeping a second dependency table.
"""
from __future__ import annotations

import json
import shlex
import subprocess
import sys
import time
from dataclasses import dataclass, field
from pathlib import Path
from typing import Iterable

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parent
if str(TOOLS) not in sys.path:
    sys.path.insert(0, str(TOOLS))
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))
import modules
import product_manifest

DOC_CHECKS = [
    "python3 tools/check_doc_evidence.py",
    "python3 tools/checks/check_ci_registry.py",
    "git diff --check",
]
STATIC_L0_CHECKS = [
    "python3 tools/check_doc_evidence.py",
    "python3 tools/checks/check_ci_registry.py",
    "python3 tools/checks/check_layers.py",
    "python3 tools/checks/check_units.py",
    "python3 tools/checks/check_modules.py",
    "python3 tools/checks/check_platform_boundary.py",
    "python3 tools/checks/check_drivers.py",
    "python3 tools/checks/check_safety_ai_boundary.py",
    "git diff --check",
]
FULL_MODE_PATHS = (
    "CMakeLists.txt",
    "tests/CMakeLists.txt",
    "tools/ci_matrix.py",
    "tools/product_manifest.py",
    "tools/nd.py",
    ".github/workflows/",
    "cmake/",
    "tools/lib/",
    "domains/common/",
    "components/core/",
)
FULL_MODE_EXACT = {"CMakeLists.txt", "tests/CMakeLists.txt", "tools/ci_matrix.py",
                   "tools/product_manifest.py", "tools/nd.py"}
FULL_MODE_PREFIXES = ("cmake/", "tools/lib/", "domains/common/",
                      "components/core/", ".github/workflows/")


class AffectedError(Exception):
    pass


@dataclass
class AffectedPlan:
    mode: str
    changed_files: list[str]
    full_reasons: list[str] = field(default_factory=list)
    affected_modules: list[str] = field(default_factory=list)
    affected_repo_modules: list[str] = field(default_factory=list)
    affected_targets: list[str] = field(default_factory=list)
    affected_unit_tests: list[str] = field(default_factory=list)
    l0_checks: list[str] = field(default_factory=list)
    l1_checks: list[str] = field(default_factory=list)
    l2_checks: list[str] = field(default_factory=list)
    l3_checks: list[str] = field(default_factory=list)
    base: str | None = None

    def to_dict(self) -> dict:
        return {
            "mode": self.mode,
            "base": self.base,
            "changed_files": self.changed_files,
            "full_reasons": self.full_reasons,
            "affected_modules": self.affected_modules,
            "affected_repo_modules": self.affected_repo_modules,
            "affected_targets": self.affected_targets,
            "affected_unit_tests": self.affected_unit_tests,
            "l0_checks": self.l0_checks,
            "l1_checks": self.l1_checks,
            "l2_checks": self.l2_checks,
            "l3_checks": self.l3_checks,
        }

    def to_json(self) -> str:
        return json.dumps(self.to_dict(), indent=2, sort_keys=True)

    def to_text(self) -> str:
        lines = [f"mode: {self.mode}"]
        if self.base:
            lines.append(f"base: {self.base}")
        if self.full_reasons:
            lines.append("full_reasons:")
            lines.extend(f"  - {reason}" for reason in self.full_reasons)
        lines.append("changed_files: " + (", ".join(self.changed_files) or "(none)"))
        lines.append("affected_modules: " + (", ".join(self.affected_modules) or "(none)"))
        lines.append("affected_targets: " + (", ".join(self.affected_targets) or "(none)"))
        lines.append("affected_unit_tests: " +
                     (", ".join(self.affected_unit_tests) or "(none)"))
        for tier in ("l0_checks", "l1_checks", "l2_checks", "l3_checks"):
            lines.append(f"{tier}:")
            for item in getattr(self, tier):
                lines.append(f"  - {item}")
        return "\n".join(lines)


def _git(root: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(["git", "-C", str(root), *args],
                          capture_output=True, text=True, check=False)


def _normalize(path: str) -> str:
    path = path.strip().replace("\\", "/")
    while path.startswith("./"):
        path = path[2:]
    return path.lstrip("/")


def collect_changed_files(root: Path, base: str | None = None,
                          changed_files: Iterable[str] | None = None) -> list[str]:
    root = Path(root).resolve()
    if changed_files is not None:
        items = changed_files
        if isinstance(items, str):
            items = items.split(",")
        return sorted({_normalize(item) for item in items if _normalize(item)})
    names: set[str] = set()

    def add(cmd: list[str], required: bool = False) -> None:
        result = _git(root, *cmd)
        if result.returncode != 0:
            if required:
                raise AffectedError(f"git {' '.join(cmd)} failed: {result.stderr.strip()}")
            return
        names.update(line.strip() for line in result.stdout.splitlines() if line.strip())

    if base:
        add(["diff", "--name-only", f"{base}...HEAD"], required=True)
    add(["diff", "--name-only", "HEAD"])
    add(["diff", "--cached", "--name-only"])
    add(["ls-files", "--others", "--exclude-standard"])
    return sorted(_normalize(name) for name in names if name.strip())


def is_doc_path(path: str) -> bool:
    return (path.endswith(".md") or path.startswith("docs/")
            or path == "GOVERNANCE.md" or path == ".github/CODEOWNERS")


def full_reason(path: str) -> str | None:
    if path in FULL_MODE_EXACT or path.endswith("/CMakeLists.txt"):
        return f"{path}: build/graph metadata"
    for prefix in FULL_MODE_PREFIXES:
        if path == prefix.rstrip("/") or path.startswith(prefix):
            return f"{path}: shared context or CI infrastructure"
    return None


def _load_product_records(root: Path) -> tuple[list[dict], dict[str, dict], list[str]]:
    units, errors = modules.load(root)
    index = {unit["name"]: unit for unit in units}
    if errors:
        raise AffectedError("module graph errors: " + "; ".join(errors))
    reverse: dict[str, set[str]] = {}
    for unit in units:
        for dep in unit.get("dependencies", []):
            reverse.setdefault(dep, set()).add(unit["name"])

    def closure(selected: list[str]) -> set[str]:
        seen: set[str] = set()
        stack = list(selected)
        while stack:
            name = stack.pop()
            if name in seen:
                continue
            seen.add(name)
            unit = index.get(name)
            if unit is None:
                continue
            stack.extend(unit.get("dependencies", []))
        return seen

    records = []
    for manifest in sorted(root.glob("targets/*/*/product.toml")):
        data = product_manifest.load_product(manifest)
        selection = data["selection"]
        selected = list(selection.get("order") or
                        [*selection.get("domains", []),
                         *selection.get("profiles", []),
                         *selection.get("components", [])])
        records.append({
            "id": f"{data['line']}/{data['target']}",
            "path": manifest,
            "soc": data["platform"]["soc"],
            "selected": selected,
            "closure": closure(selected),
        })
    return records, index, errors


def _owner_map(index: dict[str, dict]) -> list[tuple[str, str]]:
    owners: list[tuple[str, str]] = []
    for name, unit in index.items():
        for path in unit.get("paths", []):
            owners.append((_normalize(path).rstrip("/"), name))
    owners.sort(key=lambda item: len(item[0]), reverse=True)
    return owners


def _owner_of(path: str, owners: list[tuple[str, str]]) -> str | None:
    for root, name in owners:
        if path == root or path.startswith(root + "/"):
            return name
    return None


def _target_of_path(path: str) -> tuple[str, str] | None:
    parts = path.split("/")
    if len(parts) >= 4 and parts[0] == "targets":
        return f"{parts[1]}/{parts[2]}", f"targets/{parts[1]}/{parts[2]}/{parts[3]}"
    return None


def _test_name(path: str) -> str | None:
    parts = path.split("/")
    if len(parts) >= 2 and parts[0] == "tests" and parts[1] == "unit":
        stem = Path(path).stem
        if stem.startswith("test_"):
            return stem
    if (len(parts) >= 5 and parts[0] == "targets" and "tests" in parts
            and Path(path).stem.startswith("test_")):
        return Path(path).stem
    return None


def _build_checks(mode: str, doc_only: bool, affected_targets: list[str],
                  unit_test_regex: str | None) -> tuple[list[str], list[str], list[str], list[str]]:
    if doc_only:
        l0 = list(DOC_CHECKS)
        return l0, list(l0), list(l0), ["python3 tools/ci_matrix.py"]
    l0 = list(STATIC_L0_CHECKS)
    l1 = list(l0)
    if unit_test_regex:
        l1.append(f"ctest --test-dir build/ci-host -R {unit_test_regex} --output-on-failure")
    for target in affected_targets:
        l1.append(f"target build + ELF budget: {target}")
    l2 = list(l1) + ["tools/check_formal.sh",
                     "tools/checks/check_fuzz.sh --runs 10"]
    l3 = ["python3 tools/ci_matrix.py"]
    return l0, l1, l2, l3


def product_records(root: Path = product_manifest.ROOT) -> list[dict]:
    records, _, _ = _load_product_records(Path(root).resolve())
    return records


def compute_plan(root: Path = product_manifest.ROOT,
                 changed_files: Iterable[str] | None = None,
                 base: str | None = None) -> AffectedPlan:
    root = Path(root).resolve()
    changed = collect_changed_files(root, base=base, changed_files=changed_files)
    reasons = [reason for path in changed
               if (reason := full_reason(path)) is not None]
    if not changed or (not reasons and all(is_doc_path(path) for path in changed)):
        l0, l1, l2, l3 = _build_checks("affected", True, [], None)
        return AffectedPlan(
            mode="affected", changed_files=changed, full_reasons=[],
            affected_modules=[], affected_repo_modules=[], affected_targets=[],
            affected_unit_tests=[], l0_checks=l0, l1_checks=l1, l2_checks=l2,
            l3_checks=l3, base=base)

    records, index, _ = _load_product_records(root)
    all_targets = sorted(record["id"] for record in records)
    if reasons:
        l0, l1, l2, l3 = _build_checks("full", False, all_targets, "test_")
        return AffectedPlan(
            mode="full", changed_files=changed, full_reasons=sorted(reasons),
            affected_modules=sorted(index), affected_repo_modules=sorted(
                {unit.get("module") for unit in index.values() if unit.get("module")}),
            affected_targets=all_targets, affected_unit_tests=["test_"],
            l0_checks=l0, l1_checks=l1, l2_checks=l2, l3_checks=l3, base=base)

    owners = _owner_map(index)
    changed_units: set[str] = set()
    direct_targets: set[str] = set()
    soc_targets: set[str] = set()
    explicit_tests: set[str] = set()
    for path in changed:
        if is_doc_path(path):
            continue
        test_name = _test_name(path)
        if test_name:
            explicit_tests.add(test_name)
            continue
        target = _target_of_path(path)
        if target is not None:
            direct_targets.add(target[0])
            continue
        if path.startswith("infra/soc/"):
            matched = False
            for record in records:
                soc_prefix = f"infra/soc/{record['soc']}/"
                if path == soc_prefix.rstrip("/") or path.startswith(soc_prefix):
                    direct_targets.add(record["id"])
                    matched = True
            if not matched:
                parts = path.split("/")
                vendor = parts[2] if len(parts) > 3 else ""
                if vendor:
                    for record in records:
                        if record["soc"].startswith(vendor + "/"):
                            direct_targets.add(record["id"])
                            matched = True
            if not matched:
                reasons.append(f"{path}: unmapped infra/soc path")
            continue
        owner = _owner_of(path, owners)
        if owner is not None:
            changed_units.add(owner)
            continue
        # Fail closed: any non-document path not owned by a unit/target/soc
        # must conservatively escalate to full mode (never silently no-op).
        reasons.append(f"{path}: unmapped non-document change")

    if reasons:
        l0, l1, l2, l3 = _build_checks("full", False, all_targets, "test_")
        return AffectedPlan(
            mode="full", changed_files=changed, full_reasons=sorted(set(reasons)),
            affected_modules=sorted(index), affected_repo_modules=sorted(
                {unit.get("module") for unit in index.values() if unit.get("module")}),
            affected_targets=all_targets, affected_unit_tests=["test_"],
            l0_checks=l0, l1_checks=l1, l2_checks=l2, l3_checks=l3, base=base)

    reverse: dict[str, set[str]] = {}
    for name, unit in index.items():
        for dep in unit.get("dependencies", []):
            reverse.setdefault(dep, set()).add(name)
    affected_units = set(changed_units)
    stack = list(changed_units)
    while stack:
        name = stack.pop()
        for dependent in reverse.get(name, set()):
            if dependent not in affected_units:
                affected_units.add(dependent)
                stack.append(dependent)

    targets = set(direct_targets)
    for record in records:
        if record["closure"] & affected_units:
            targets.add(record["id"])
    targets &= set(all_targets)
    affected_repo = sorted({index[name].get("module") for name in affected_units
                            if index.get(name, {}).get("module")})
    unit_tests = ["test_"] if (affected_units or targets) else sorted(explicit_tests)
    l0, l1, l2, l3 = _build_checks(
        "affected", False, sorted(targets),
        unit_tests[0] if unit_tests == ["test_"] else ("|".join(unit_tests) or None))
    return AffectedPlan(
        mode="affected", changed_files=changed, full_reasons=[],
        affected_modules=sorted(affected_units),
        affected_repo_modules=affected_repo,
        affected_targets=sorted(targets),
        affected_unit_tests=unit_tests,
        l0_checks=l0, l1_checks=l1, l2_checks=l2, l3_checks=l3, base=base)



def with_only_target(plan: AffectedPlan, target: str) -> AffectedPlan:
    """Return a copy of the plan restricted to one target id."""
    unit_regex = plan.affected_unit_tests[0] if plan.affected_unit_tests else None
    l0, l1, l2, l3 = _build_checks("affected", False, [target], unit_regex)
    plan.mode = "affected"
    plan.affected_targets = [target]
    plan.l0_checks, plan.l1_checks, plan.l2_checks, plan.l3_checks = l0, l1, l2, l3
    return plan

def execute_commands(commands: Iterable[str], root: Path = product_manifest.ROOT) -> int:
    root = Path(root).resolve()
    for command in commands:
        print(f"[affected] $ {command}", flush=True)
        result = subprocess.run(shlex.split(command), cwd=root)
        if result.returncode != 0:
            return result.returncode
    return 0


def execute_tier(plan: AffectedPlan, root: Path, tier: str) -> int:
    if tier == "L0":
        return execute_commands(plan.l0_checks, root)
    if tier in ("L1", "L2"):
        status = execute_commands(plan.l0_checks, root)
        if status:
            return status
        build = Path(root) / "build" / "ci-host"
        regex = "|".join(plan.affected_unit_tests) if plan.affected_unit_tests else ""
        if regex and build.is_dir():
            result = subprocess.run(
                ["ctest", "--test-dir", str(build), "-R", regex,
                 "--output-on-failure"], cwd=root)
            if result.returncode != 0:
                return result.returncode
        elif regex:
            print("[affected] L1 host test build not present; skipping ctest "
                  f"-R {regex}", flush=True)
        for target in plan.affected_targets:
            print(f"[affected] L1 target build lane: {target} (use ci_matrix "
                  "when the cross toolchain is present)", flush=True)
        if tier == "L2":
            formal = Path(root) / "tools" / "check_formal.sh"
            if formal.is_file():
                result = subprocess.run([str(formal)], cwd=root)
                if result.returncode != 0:
                    return result.returncode
            smoke = Path(root) / "tools" / "checks" / "check_fuzz.sh"
            if smoke.is_file():
                result = subprocess.run(
                    [str(smoke), "--runs", "10"], cwd=root)
                if result.returncode != 0:
                    return result.returncode
        return 0
    if tier == "L3":
        result = subprocess.run(
            [sys.executable, str(Path(root) / "tools" / "ci_matrix.py"),
             "--root", str(root)], cwd=root)
        return result.returncode
    raise AffectedError(f"unknown tier: {tier}")


def _git_commit(repo: Path, message: str, date: str, files: dict[str, str]) -> str:
    for name, content in files.items():
        path = repo / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding="utf-8")
    result = subprocess.run(
        ["git", "-C", str(repo), "add", "-A"], capture_output=True, text=True)
    if result.returncode != 0:
        raise AffectedError(result.stderr)
    env = {
        **__import__("os").environ,
        "GIT_AUTHOR_DATE": date,
        "GIT_COMMITTER_DATE": date,
    }
    result = subprocess.run(
        ["git", "-C", str(repo), "commit", "-q", "-m", message],
        capture_output=True, text=True, env=env)
    if result.returncode != 0:
        raise AffectedError(result.stderr)
    return subprocess.run(
        ["git", "-C", str(repo), "rev-parse", "HEAD"],
        capture_output=True, text=True, check=True).stdout.strip()


def branch_age(root: Path, base: str | None = None, max_age_days: float = 3.0,
               now: float | None = None) -> dict:
    root = Path(root).resolve()
    if now is None:
        now = time.time()
    base_ref = base
    if base_ref is None:
        for candidate in ("main", "origin/main"):
            if _git(root, "rev-parse", "--verify", candidate).returncode == 0:
                base_ref = candidate
                break
    if base_ref is None:
        raise AffectedError("no main/origin/main base branch found")
    merge = _git(root, "merge-base", base_ref, "HEAD")
    if merge.returncode != 0:
        raise AffectedError(f"git merge-base {base_ref} HEAD failed")
    merge_sha = merge.stdout.strip()
    log = _git(root, "log", "--reverse", "--format=%ct", f"{merge_sha}..HEAD")
    if log.returncode != 0:
        raise AffectedError("git log failed")
    timestamps = [int(line.strip()) for line in log.stdout.splitlines() if line.strip()]
    if not timestamps:
        first_commit = merge_sha
        age_days = 0.0
    else:
        first_commit = _git(root, "log", "--reverse", "--format=%H",
                            f"{merge_sha}..HEAD").stdout.splitlines()[0].strip()
        age_days = max(0.0, (now - timestamps[0]) / 86400.0)
    return {
        "base": base_ref,
        "merge_base": merge_sha,
        "first_commit": first_commit,
        "age_days": round(age_days, 2),
        "max_age_days": max_age_days,
        "exceeded": age_days > max_age_days,
    }


def branch_self_check() -> list[str]:
    failures: list[str] = []
    import tempfile
    from datetime import datetime, timedelta, timezone

    def stamp(delta_days: float) -> str:
        moment = datetime(2026, 12, 28, 12, 0, 0, tzinfo=timezone.utc) - \
            timedelta(days=delta_days)
        return moment.strftime("%Y-%m-%dT%H:%M:%SZ")
    now = datetime(2026, 12, 28, 12, 0, 0, tzinfo=timezone.utc).timestamp()
    with tempfile.TemporaryDirectory(prefix="branch-age-") as tmp:
        repo = Path(tmp)
        subprocess.run(["git", "-C", str(repo), "init", "-q", "-b", "main"],
                       check=True)
        subprocess.run(["git", "-C", str(repo), "config", "user.email",
                        "selftest@example.invalid"], check=True)
        subprocess.run(["git", "-C", str(repo), "config", "user.name", "Selftest"],
                       check=True)
        _git_commit(repo, "base", stamp(10), {"README.md": "base\n"})
        subprocess.run(["git", "-C", str(repo), "checkout", "-q", "-b", "fresh"],
                       check=True)
        _git_commit(repo, "fresh", stamp(1), {"README.md": "fresh\n"})
        fresh = branch_age(repo, base="main", max_age_days=3, now=now)
        if fresh["exceeded"] or fresh["age_days"] > 3:
            failures.append(f"1-day branch should pass: {fresh}")
        subprocess.run(["git", "-C", str(repo), "checkout", "-q", "-b", "stale",
                        "main"], check=True)
        _git_commit(repo, "stale", stamp(5), {"README.md": "stale\n"})
        stale = branch_age(repo, base="main", max_age_days=3, now=now)
        if not stale["exceeded"] or stale["age_days"] <= 3:
            failures.append(f"5-day branch should warn: {stale}")
    return failures
