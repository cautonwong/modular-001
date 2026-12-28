#!/usr/bin/env python3
"""End-to-end scaffold KPI gate: five nd new kinds, static gates, real cc run.

Every invocation first runs an embedded self-check, then mirrors the current
repository into a temporary directory, generates domain/driver/protocol/target/
board with `nd new`, runs the discovered module/unit/driver/duplicate/affected
gates, compiles and runs the generated target smoke test with `cc -std=c11
-Wall -Wextra -Werror`, and asserts the wall clock stays under 60 seconds.
"""
from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOLS = Path(__file__).resolve().parent.parent
CHECKS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(TOOLS / "lib"))
sys.path.insert(0, str(CHECKS))
import affected
import check_units
import modules
import scaffold

KPI_LIMIT_SECONDS = 60.0
MIRROR_DIRS = ("components", "domains", "infra", "targets", "tests",
               "formal", "tools", "modules")


def _nd(root: Path, *args: str) -> dict:
    result = subprocess.run(
        [sys.executable, str(TOOLS / "nd.py"), *args,
         "--root", str(root), "--json"],
        cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"nd {' '.join(args)} failed: {result.stdout}{result.stderr}")
    try:
        data = json.loads(result.stdout)
    except json.JSONDecodeError as error:
        raise RuntimeError(f"nd {' '.join(args)} returned invalid JSON: {error}") from error
    if not data.get("ok"):
        raise RuntimeError(f"nd {' '.join(args)} rejected: {data}")
    return data


def self_check() -> list[str]:
    failures: list[str] = []

    def expect_error(name: str, call) -> None:
        try:
            call()
        except scaffold.ScaffoldError:
            return
        failures.append(f"self-check: {name} was accepted")

    with tempfile.TemporaryDirectory(prefix="scaffold-kpi-self-") as tmp:
        root = Path(tmp)
        expect_error("invalid domain name", lambda: scaffold.new_domain(root, "Bad!"))
        expect_error("invalid target spec", lambda: scaffold.new_target(
            root, "single", "v/s"))
        scaffold.new_domain(root, "self")
        expect_error("duplicate domain", lambda: scaffold.new_domain(root, "self"))
        files = scaffold.new_target(root, "line/prod", "v/s", "baremetal",
                                    "domain.self")
        if not any("app/app_core.c" in item for item in files):
            failures.append("self-check: target missing app_core.c")
        board_files = scaffold.new_board(root, "line/prod")
        if not any("board_pins.h" in item for item in board_files):
            failures.append("self-check: board scaffold missing board_pins.h")
        module_cmake = (root / "targets/line/prod/module.cmake").read_text(
            encoding="utf-8")
        if "board_pins.h" not in module_cmake or "board_resources.h" not in module_cmake:
            failures.append("self-check: board scaffold did not register sources")
    return failures


def _symlink_children(source: Path, destination: Path,
                      skip: set[str] | None = None) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    skip = skip or set()
    for child in sorted(source.iterdir()):
        if child.name in skip or child.name == "__pycache__":
            continue
        os.symlink(child, destination / child.name,
                   target_is_directory=child.is_dir())


def _mirror(destination: Path) -> None:
    """Lightweight overlay mirror: read-only trees are symlinked, only the
    directories scaffold writes into are real writable directories."""
    # modules: symlink existing module dirs; new modules land in real dirs.
    _symlink_children(ROOT / "modules", destination / "modules")
    # domains: symlink existing domains; new domain kpi is a real dir.
    _symlink_children(ROOT / "domains", destination / "domains")
    # components: protocol must allow a new protocol directory; others are links.
    _symlink_children(ROOT / "components", destination / "components",
                      skip={"protocol"})
    _symlink_children(ROOT / "components" / "protocol",
                      destination / "components" / "protocol")
    # infra: drivers must allow a new driver class directory; others are links.
    _symlink_children(ROOT / "infra", destination / "infra",
                      skip={"drivers"})
    _symlink_children(ROOT / "infra" / "drivers",
                      destination / "infra" / "drivers")
    # targets: new target line kpi is real; existing lines are links.
    _symlink_children(ROOT / "targets", destination / "targets")
    # tests: unit is real (scaffold writes there); other trees are links.
    _symlink_children(ROOT / "tests", destination / "tests", skip={"unit"})
    (destination / "tests" / "unit").mkdir(parents=True, exist_ok=True)
    # tools: only the duplicate-board baseline is read by the mirrored gate.
    baseline = ROOT / "tools" / "checks" / "board_duplicate_sources_baseline.json"
    target_baseline = destination / "tools" / "checks" / baseline.name
    target_baseline.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(baseline, target_baseline)
    owners = ROOT / "tools" / "module_test_owners.txt"
    target_owners = destination / "tools" / "module_test_owners.txt"
    target_owners.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(owners, target_owners)


def run_kpi() -> int:
    started = time.time()
    with tempfile.TemporaryDirectory(prefix="scaffold-kpi-") as tmp:
        root = Path(tmp) / "repo"
        root.mkdir()
        _mirror(root)

        _nd(root, "new", "domain", "kpi")
        _nd(root, "new", "driver", "kpi/adc")
        _nd(root, "new", "protocol", "kpi_proto")
        _nd(root, "new", "target", "kpi/demo_kpi", "--soc", "v85xxp/v8500",
            "--rtos", "baremetal", "--domain", "domain.kpi")
        _nd(root, "new", "board", "kpi/demo_kpi")

        module_errors = modules.module_errors(root)
        if module_errors:
            print(f"scaffold-kpi: module_errors failed: {module_errors}",
                  file=sys.stderr)
            return 1
        unit_errors = check_units.check(root)
        if unit_errors:
            print(f"scaffold-kpi: check_units failed: {unit_errors}",
                  file=sys.stderr)
            return 1
        drivers = subprocess.run(
            [sys.executable, str(CHECKS / "check_drivers.py"),
             "--root", str(root)], capture_output=True, text=True)
        if drivers.returncode != 0:
            print(f"scaffold-kpi: check_drivers failed: {drivers.stdout}{drivers.stderr}",
                  file=sys.stderr)
            return 1
        duplicates = subprocess.run(
            [sys.executable, str(CHECKS / "check_board_duplicate_sources.py"),
             "--root", str(root)], capture_output=True, text=True)
        if duplicates.returncode != 0:
            print(f"scaffold-kpi: check_board_duplicate_sources failed: "
                  f"{duplicates.stdout}{duplicates.stderr}", file=sys.stderr)
            return 1
        layers = subprocess.run(
            [sys.executable, str(CHECKS / "check_layers.py"),
             "--root", str(root)], capture_output=True, text=True)
        if layers.returncode != 0:
            print(f"scaffold-kpi: check_layers failed: {layers.stdout}{layers.stderr}",
                  file=sys.stderr)
            return 1
        plan = affected.compute_plan(
            root, changed_files=["domains/kpi/kpi.c"]).to_dict()
        if (plan["mode"] != "affected"
                or plan["affected_targets"] != ["kpi/demo_kpi"]):
            print(f"scaffold-kpi: affected closure wrong: {plan['affected_targets']} "
                  f"mode={plan['mode']}", file=sys.stderr)
            return 1

        cc = shutil.which("cc") or shutil.which("gcc")
        if cc is None:
            print("scaffold-kpi: no host cc/gcc available", file=sys.stderr)
            return 1
        def compile_run(label: str, sources: list[Path],
                        include_dirs: list[Path]) -> None:
            binary = root / f"kpi_{label}"
            command = [cc, "-std=c11", "-Wall", "-Wextra", "-Werror"]
            for include in include_dirs:
                command.extend(["-I", str(include)])
            command.extend(str(source) for source in sources)
            command.extend(["-o", str(binary)])
            build = subprocess.run(command, capture_output=True, text=True)
            if build.returncode != 0:
                raise RuntimeError(f"{label} cc failed: {build.stderr}")
            run = subprocess.run([str(binary)], capture_output=True, text=True)
            if run.returncode != 0:
                raise RuntimeError(f"{label} test binary failed rc={run.returncode}")

        target = root / "targets" / "kpi" / "demo_kpi"
        board_check = root / "kpi_board_headers_check.c"
        board_check.write_text(
            '#include "targets/kpi/demo_kpi/board/board_pins.h"\n'
            '#include "targets/kpi/demo_kpi/board/board_resources.h"\n'
            "int main(void)\n{\n"
            "    return (int)nd_board_demo_kpi_pins.uart_tx\n"
            "        + (int)nd_board_demo_kpi_resources[0].bus_id;\n}\n",
            encoding="utf-8")
        try:
            compile_run("demo_kpi_smoke", [
                target / "tests/unit/test_demo_kpi_smoke.c",
                target / "app/app_core.c",
                root / "domains/kpi/kpi.c",
            ], [target, root])
            compile_run("board_headers", [board_check], [root])
            compile_run("domain_kpi", [
                root / "tests/unit/test_kpi.c",
                root / "domains/kpi/kpi.c",
            ], [root])
            compile_run("protocol_kpi", [
                root / "tests/unit/test_kpi_proto.c",
                root / "components/protocol/kpi_proto/nd_kpi_proto.c",
            ], [root])
            compile_run("driver_adc", [
                root / "tests/unit/test_adc.c",
                root / "infra/drivers/kpi/adc/adc.c",
            ], [root])
        except RuntimeError as error:
            print(f"scaffold-kpi: {error}", file=sys.stderr)
            return 1

        flash = subprocess.run(
            [sys.executable, str(TOOLS / "nd.py"), "flash",
             "metering/idis_single", "--dry-run", "--json"],
            cwd=ROOT, capture_output=True, text=True)
        if flash.returncode != 0:
            print(f"scaffold-kpi: nd flash --dry-run failed: {flash.stderr}",
                  file=sys.stderr)
            return 1
        try:
            flash_plan = json.loads(flash.stdout)
        except json.JSONDecodeError as error:
            print(f"scaffold-kpi: nd flash --dry-run JSON invalid: {error}",
                  file=sys.stderr)
            return 1
        if not flash_plan.get("command") or not flash_plan.get("soc"):
            print("scaffold-kpi: nd flash plan missing command/soc", file=sys.stderr)
            return 1

    elapsed = time.time() - started
    if elapsed >= KPI_LIMIT_SECONDS:
        print(f"scaffold-kpi: wall {elapsed:.2f}s exceeds KPI "
              f"{KPI_LIMIT_SECONDS:.0f}s", file=sys.stderr)
        return 1
    print(f"[scaffold-kpi] five scaffolds ok: domain/driver/protocol/target/board; "
          f"gates=module+unit+layer+driver+duplicate+affected; "
          f"cc-run=target+domain+protocol+driver+board; "
          f"flash-dry-run=json; wall_seconds={elapsed:.2f}; "
          f"limit_seconds={KPI_LIMIT_SECONDS:.0f}")
    return 0


def main() -> int:
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"scaffold-kpi self-check: {failure}", file=sys.stderr)
        return 1
    print("scaffold-kpi self-check ok: invalid names, duplicate and board "
          "registration negatives behave")
    return run_kpi()


if __name__ == "__main__":
    raise SystemExit(main())
