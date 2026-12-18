#!/usr/bin/env python3
"""Build and verify every target discovered under targets/.

The root ci.sh is the only CI entry point. This module keeps the matrix
explicit while allowing new target directories to be added without editing
the shell script.
"""
from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager
import fcntl
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent / "checks"))
from check_idis_firmware import elf_sections, section_totals

ROOT = Path(__file__).resolve().parent.parent

# Linked images select their board transport at compile time. LTO may
# privatize or inline a surviving function, so match the base name with an
# optional LTO suffix. The IRQ lane must carry the UART IRQ transport and the
# POLL lane must stay free of it. SPI DMA is deferred with board_esam
# (check_board_esam_deferral), so it must stay out of both lanes for now.
IRQ_MODE_DEFINES = ("-DND_BOARD_UART_MODE=1", "-DND_BOARD_SPI_MODE=2",
                    "-DND_BOARD_IIC_MODE=0")
TRANSPORT_SYMBOLS = (
    ("uart_irq_init", re.compile(r"^nd_board_uart_irq_init(?:\.|$)"), True),
    ("uart_rx_isr", re.compile(r"^(?:nd_board_)?uart_rx_isr(?:\.|$)"), True),
    ("spi_dma", re.compile(r"^nd_board_spi_dma_"), False),
)
TRANSPORT_TARGETS = ("idis_single",)
# One target directory builds one ELF per runtime x transport combination.
IMAGE_VARIANTS = (
    ("baremetal", "poll", ()),
    ("baremetal", "irq", IRQ_MODE_DEFINES),
    ("freertos", "poll", ()),
    ("freertos", "irq", IRQ_MODE_DEFINES),
)
# Products with more than one core0 runtime build each runtime image in its
# own configured directory so LTO analysis files stay per-image.
RUNTIME_VARIANTS = {
    "bms_pcs_dualcore": (
        ("", "", ()),
        ("rtthread", "", ()),
    ),
}

# Second host build: warnings are errors and the sanitizers verify runtime
# bounds and undefined behavior. firmware_sim is excluded because it maps a
# custom section at a fixed address and builds vendor sources with -w.
STRICT_FLAGS = (
    "-Wall -Wextra -Werror -Wshadow -Wundef -Wstrict-prototypes "
    "-Wmissing-prototypes -Wvla -Wformat=2 -Wnull-dereference "
    "-Wduplicated-cond -Wlogical-op -Wjump-misses-init "
    "-fsanitize=address,undefined "
    "-fno-sanitize-recover=all -fno-omit-frame-pointer"
)

# Path-sensitive interprocedural analysis over the production libraries only;
# test fixtures are excluded because analyzer taint on fakes is noise.
ANALYZER_FLAGS = "-Wall -Wextra -Werror -fanalyzer"
ANALYZER_TARGETS = [
    "blade_domain", "blade_components", "blade_idis_skeleton", "blade_infra",
    "blade_target_stategrid", "blade_services", "blade_target_host",
    "blade_ai", "blade_npu", "blade_mod_abi", "blade_ed25519",
    "blade_modbus",
]

# Conversion warnings are a ratchet: the build does not fail on them, but the
# checker rejects a new file/flag group or a higher count than the baseline.
CONVERSION_FLAGS = ("-Wconversion -Wsign-conversion -Wcast-qual "
                    "-Wdouble-promotion -Wfloat-conversion -I.")

# The whole-firmware simulation and the IDIS host runner under ASan and UBSan.
# Alignment checks are off because host pointers are eight bytes while the
# legacy layout assumes four; those findings describe the simulator, not the
# target.
SIM_SANITIZER_FLAGS = ("-fsanitize=address,undefined -fno-sanitize=alignment "
                       "-fno-sanitize-recover=all -fno-omit-frame-pointer")


class Matrix:
    def __init__(self, root: Path) -> None:
        self.root = root
        self.failures: list[str] = []
        self._batch: list[tuple[str, list[str]]] | None = None

    def run(self, label: str, command: list[str], cwd: Path | None = None) -> bool:
        print(f"[{label}] {' '.join(command)}", flush=True)
        result = subprocess.run(command, cwd=cwd or self.root)
        if result.returncode != 0:
            self.failures.append(label)
            print(f"[{label}] FAILED ({result.returncode})", flush=True)
            return False
        print(f"[{label}] ok", flush=True)
        return True

    def check(self, label: str, command: list[str]) -> None:
        if self._batch is not None:
            self._batch.append((label, command))
            return
        self.run(label, command)

    @contextmanager
    def parallel(self, max_workers: int | None = None):
        self._batch = []
        try:
            yield
        finally:
            batch = self._batch
            self._batch = None
        if not batch:
            return
        workers = max_workers or min(4, os.cpu_count() or 1)
        def _exec(item: tuple[str, list[str]]) -> tuple[str, list[str], int, str]:
            label, command = item
            res = subprocess.run(
                command, cwd=self.root,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            return label, command, res.returncode, res.stdout
        with ThreadPoolExecutor(max_workers=workers) as pool:
            results = list(pool.map(_exec, batch))
        for label, command, rc, out in results:
            print(f"[{label}] {' '.join(command)}", flush=True)
            if out:
                print(out, end="" if out.endswith("\n") else "\n", flush=True)
            if rc != 0:
                self.failures.append(label)
                print(f"[{label}] FAILED ({rc})", flush=True)
            else:
                print(f"[{label}] ok", flush=True)


def cmake_dir(path: Path) -> Path | None:
    for name in ("app", "build"):
        if (path / name / "CMakeLists.txt").is_file():
            return path / name
    return None


def target_kind(path: Path) -> str:
    if path.name == "host":
        return "host"
    if cmake_dir(path) is not None:
        return "cmake"
    if list((path / "iar for arm").glob("*.ewp")):
        return "legacy"
    return "skip"


def parallel_jobs() -> str:
    return str(os.cpu_count() or 1)


def ccache_args() -> list[str]:
    """Use the compiler cache when the environment provides one."""
    return ["-DCMAKE_C_COMPILER_LAUNCHER=ccache"] if shutil.which("ccache") else []


def threadx_kernel_dir(root: Path) -> str:
    """Resolve the persistent ThreadX 6.4.3 checkout without manual setup.

    Order: THREADX_KERNEL_DIR, then `<main-worktree>/../threadx-6.4.3` beside
    the main worktree (worktrees share the same git common dir), then the
    scratch path the SoC branches used. When nothing resolves, the target
    CMake skips only the ThreadX image unless HFP_REQUIRE_THREADX=ON.
    """
    env = os.environ.get("THREADX_KERNEL_DIR", "")
    if env:
        return env
    candidates = []
    common = subprocess.run(
        ["git", "-C", str(root), "rev-parse", "--path-format=absolute",
         "--git-common-dir"],
        capture_output=True, text=True, check=False)
    if common.returncode == 0 and common.stdout.strip():
        main_worktree = Path(common.stdout.strip()).parent
        candidates.append(main_worktree.parent / "threadx-6.4.3")
    candidates.append(Path("/tmp/threadx-6.4.3-rn8xxx"))
    for candidate in candidates:
        if (candidate / "common/src/tx_initialize_kernel_enter.c").is_file():
            return str(candidate)
    return ""


def ucos3_kernel_dir(root: Path) -> str:
    """Resolve the external uC/OS-III 3.08.02 checkout without manual setup.

    Order: UCOS3_KERNEL_DIR, then uC-OS3-3.08.02 beside any registered git
    worktree (for example <worktrees>/uC-OS3-3.08.02).
    """
    env = os.environ.get("UCOS3_KERNEL_DIR", "")
    if env:
        return env
    listed = subprocess.run(
        ["git", "-C", str(root), "worktree", "list", "--porcelain"],
        capture_output=True, text=True, check=False)
    if listed.returncode == 0:
        for line in listed.stdout.splitlines():
            if not line.startswith("worktree "):
                continue
            parent = Path(line.split(" ", 1)[1]).parent
            for candidate in (parent / "uC-OS3-3.08.02",
                              parent / "worktrees/uC-OS3-3.08.02"):
                if (candidate / "Source/os_core.c").is_file():
                    return str(candidate)
    return ""


def zephyr_workspace_dir(root: Path) -> str:
    """Resolve the external Zephyr 4.3.0 workspace without manual setup.

    Order: ZEPHYR_KERNEL_DIR, then zephyr-ws or zephyr-ws-min beside any
    registered git worktree (for example <worktrees>/zephyr-ws).
    """
    env = os.environ.get("ZEPHYR_KERNEL_DIR", "")
    if env:
        return env
    listed = subprocess.run(
        ["git", "-C", str(root), "worktree", "list", "--porcelain"],
        capture_output=True, text=True, check=False)
    if listed.returncode == 0:
        for line in listed.stdout.splitlines():
            if not line.startswith("worktree "):
                continue
            parent = Path(line.split(" ", 1)[1]).parent
            for name in ("zephyr-ws", "zephyr-ws-min",
                         "worktrees/zephyr-ws", "worktrees/zephyr-ws-min"):
                candidate = parent / name
                if (candidate / ".west/config").is_file():
                    return str(candidate)
    return ""


def rtthread_kernel_dir(root: Path) -> str:
    """Resolve the external RT-Thread 5.1.0 checkout without manual setup.

    Order: RTTHREAD_KERNEL_DIR, then rt-thread-5.1.0 beside any registered
    git worktree (for example <worktrees>/rt-thread-5.1.0).
    """
    env = os.environ.get("RTTHREAD_KERNEL_DIR", "")
    if env:
        return env
    listed = subprocess.run(
        ["git", "-C", str(root), "worktree", "list", "--porcelain"],
        capture_output=True, text=True, check=False)
    if listed.returncode == 0:
        for line in listed.stdout.splitlines():
            if not line.startswith("worktree "):
                continue
            parent = Path(line.split(" ", 1)[1]).parent
            for candidate in (parent / "rt-thread-5.1.0",
                              parent / "worktrees/rt-thread-5.1.0"):
                if (candidate / "src/thread.c").is_file():
                    return str(candidate)
    return ""


def target_toolchain(target: Path, root: Path) -> Path:
    """A target may pin its own toolchain in build/toolchain; default ARM."""
    marker = target / "build" / "toolchain"
    name = "arm-none-eabi.cmake"
    if marker.is_file():
        name = marker.read_text(encoding="utf-8").strip()
    return root / "cmake/toolchains" / name


def configure_build(matrix: Matrix, target: Path, root: Path,
                    build_root: Path, suffix: str = "",
                    defines: tuple[str, ...] = ()) -> Path | None:
    build = build_root / f"ci-{target.name}{suffix}"
    # ccache 4.x drops the -fcallgraph-info=su .ci side-cars on a cache hit,
    # silently shrinking the firmware worst-case stack; host lanes only.
    configure = ["cmake", "-S", str(cmake_dir(target)), "-B", str(build),
                 "-G", "Ninja",
                 "-DCMAKE_TOOLCHAIN_FILE=" + str(target_toolchain(target, root)),
                 "-DFREERTOS_KERNEL_DIR=" + os.environ.get(
                     "FREERTOS_KERNEL_DIR",
                     str(root / "infra/third_party/freertos/FreeRTOS-KernelV11.3.3"))]
    for variable, value in (
            ("THREADX_KERNEL_DIR", threadx_kernel_dir(root)),
            ("UCOS3_KERNEL_DIR", ucos3_kernel_dir(root)),
            ("RTTHREAD_KERNEL_DIR", rtthread_kernel_dir(root))):
        if value:
            configure.append(f"-D{variable}={value}")
    configure += list(defines)
    if not matrix.run(f"{target.name}:configure{suffix}", configure):
        return None
    if not matrix.run(f"{target.name}:build{suffix}", ["cmake", "--build", str(build)]):
        return None
    return build


def firmware_elves(build: Path) -> list[Path]:
    """Every image a configured variant build produces.

    A single-core product yields one ELF. A dual-core AMP product directory
    yields one ELF per core, checked independently against its own budget.
    """
    elves = sorted(path for path in build.glob("*.elf")
                   if path.name != "board.elf")
    if not elves:
        raise SystemExit(f"{build}: expected at least one ELF, found none")
    return elves


def check_transport_symbols(matrix: Matrix, label: str, elf: Path,
                            irq: bool) -> None:
    nm = os.environ.get("NM", "arm-none-eabi-nm")
    output = subprocess.check_output([nm, "--defined-only", str(elf)], text=True)
    names = {line.split()[-1] for line in output.splitlines() if line.strip()}
    wrong = []
    for name, pattern, wanted in TRANSPORT_SYMBOLS:
        present = any(pattern.match(symbol) for symbol in names)
        if present != (wanted and irq):
            wrong.append(name)
    if wrong:
        print(f"[{label}] transport symbol mismatch: " + ", ".join(wrong),
              flush=True)
        matrix.failures.append(label)
        print(f"[{label}] FAILED", flush=True)
        return
    print(f"[{label}] ok "
          f"({'transport' if irq else 'poll'} symbols as expected)", flush=True)


def print_rom(label: str, elf: Path) -> None:
    vector, text, data, _bss, exidx = section_totals(elf_sections(str(elf)))
    print(f"[{label}] rom={vector + text + data + exidx} bytes", flush=True)


def acceptance_cases(target: Path) -> Path | None:
    acceptance = target / "tests/acceptance"
    if not acceptance.is_dir():
        return None
    cases = acceptance
    pointer = acceptance / "CASES"
    if pointer.is_file():
        cases = (acceptance / pointer.read_text(encoding="utf-8").strip()).resolve()
    return cases if cases.is_dir() else None


def run_target_acceptance(matrix: Matrix, target: Path, host_build: Path,
                          root: Path, build_root: Path, suffix: str = "",
                          runner: Path | None = None) -> None:
    acceptance = target / "tests/acceptance"
    if not acceptance.is_dir():
        return
    cases = acceptance_cases(target)
    if cases is None:
        print(f"[{target.name}:accept{suffix}] CASES points at a missing directory")
        matrix.failures.append(f"{target.name}:accept{suffix}")
        return
    workdir = build_root / "acceptance/work" / (target.name + suffix)
    evidence = build_root / "acceptance/evidence" / (target.name + suffix)
    runner_path = runner if runner is not None else host_build / "idis_host_runner"
    if any(cases.glob("test_*.py")):
        matrix.run(f"{target.name}:accept{suffix}",
                   [sys.executable, str(root / "tests/acceptance/run.py"),
                    "--runner", str(runner_path),
                    "--cases", str(cases),
                    "--workdir", str(workdir),
                    "--evidence-dir", str(evidence)])
    for script in sorted(acceptance.glob("*.sh")):
        matrix.run(f"{target.name}:accept{suffix}:{script.stem}",
                   ["bash", str(script), str(runner_path)])


def acquire_ci_lock(root: Path, quiet: bool = False):
    handle = open(root / ".ci.lock", "a+", encoding="utf-8")
    try:
        fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        handle.seek(0)
        pid = handle.read().strip()
        if not quiet:
            print(f"ci: another ci.sh is already running for {root} "
                  f"(pid {pid or 'unknown'}); wait for it or use another worktree",
                  file=sys.stderr)
        handle.close()
        return None
    handle.seek(0)
    handle.truncate()
    handle.write(f"{os.getpid()}\n")
    handle.flush()
    return handle


def discover_targets(root: Path) -> list[Path]:
    """Host plus every buildable target under targets/<line>/<product>/."""
    found = [root / "tests" / "host"]
    for line in sorted(path for path in (root / "targets").iterdir()
                       if path.is_dir()):
        if target_kind(line) != "skip":
            found.append(line)
            continue
        found.extend(sorted(path for path in line.iterdir()
                            if path.is_dir() and target_kind(path) != "skip"))
    return found


def lock_self_check() -> bool:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        first = acquire_ci_lock(root, quiet=True)
        if first is None:
            return False
        second = acquire_ci_lock(root, quiet=True)
        if second is not None:
            second.close()
            first.close()
            return False
        build = root / "build"
        build.mkdir()
        build.rmdir()
        after_wipe = acquire_ci_lock(root, quiet=True)
        if after_wipe is not None:
            after_wipe.close()
            first.close()
            return False
        first.close()
        third = acquire_ci_lock(root, quiet=True)
        if third is None:
            return False
        third.close()
    return True


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--self-check", action="store_true",
                        help="verify the CI lock exclusivity and exit")
    args = parser.parse_args()
    root = args.root.resolve()
    riscv = os.environ.get("RISCV_TOOLCHAIN_DIR")
    if riscv and os.path.isdir(os.path.join(riscv, "bin")):
        # check_elf_budgets selects the RISC-V objdump by name for the
        # RNC406 images; make the configured toolchain visible to it.
        os.environ["PATH"] = (os.path.join(riscv, "bin") + os.pathsep
                              + os.environ.get("PATH", ""))
    if not lock_self_check():
        print("ci: lock self-check failed", file=sys.stderr)
        return 1
    if args.self_check:
        print("ci lock self-check ok")
        return 0
    lock = acquire_ci_lock(root)
    if lock is None:
        return 1
    for variable, resolver in (
            ("RTTHREAD_KERNEL_DIR", rtthread_kernel_dir),
            ("UCOS3_KERNEL_DIR", ucos3_kernel_dir),
            ("ZEPHYR_KERNEL_DIR", zephyr_workspace_dir)):
        if not os.environ.get(variable):
            resolved = resolver(root)
            if resolved:
                os.environ[variable] = resolved
    matrix = Matrix(root)
    pin = subprocess.run(
        ["bash", str(root / "tools/checks/bootstrap_hx.sh"), "--check"],
        capture_output=True, text=True)
    print(f"[hx:pin] {pin.stdout.strip() or pin.stderr.strip()}")
    if pin.returncode != 0:
        print("ci: hx release pin failed", file=sys.stderr)
        return 1

    print("== host tests ==")
    build_root = root / "build"
    host_build = build_root / "ci-host"
    matrix.run("host:configure", ["cmake", "-S", str(root / "tests"),
                                 "-B", str(host_build), "-G", "Ninja",
                                 *ccache_args()])
    matrix.run("host:build", ["cmake", "--build", str(host_build)])
    matrix.run("host:test", ["ctest", "--test-dir", str(host_build),
                             "-j", parallel_jobs(),
                             "--output-on-failure"])

    strict_build = build_root / "ci-strict"
    matrix.run("host:strict-configure", ["cmake", "-S", str(root / "tests"),
                                         "-B", str(strict_build), "-G", "Ninja",
                                         "-DCMAKE_BUILD_TYPE=Debug",
                                         "-DBLADE_BUILD_SIM=OFF",
                                         *ccache_args(),
                                         f"-DCMAKE_C_FLAGS={STRICT_FLAGS}",
                                         "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined"])
    matrix.run("host:strict-build", ["cmake", "--build", str(strict_build)])
    matrix.run("host:strict-test", ["ctest", "--test-dir", str(strict_build),
                                    "-j", parallel_jobs(),
                                    "--output-on-failure"])

    analyzer_build = build_root / "ci-analyzer"
    matrix.run("host:analyzer-configure", ["cmake", "-S", str(root / "tests"),
                                           "-B", str(analyzer_build), "-G", "Ninja",
                                           "-DCMAKE_BUILD_TYPE=Debug",
                                           "-DBLADE_BUILD_SIM=OFF",
                                           f"-DCMAKE_C_FLAGS={ANALYZER_FLAGS}"])
    matrix.run("host:analyzer", ["cmake", "--build", str(analyzer_build),
                                 "--target", *ANALYZER_TARGETS])

    conversion_build = build_root / "ci-conversion"
    matrix.run("host:conversion-configure", ["cmake", "-S", str(root / "tests"),
                                             "-B", str(conversion_build), "-G", "Ninja",
                                             "-DCMAKE_BUILD_TYPE=Debug",
                                             "-DBLADE_BUILD_SIM=OFF",
                                             f"-DCMAKE_C_FLAGS={CONVERSION_FLAGS}"])
    conversion_log = build_root / "conversion.log"
    matrix.run("host:conversion-build", ["bash", "-c",
        "cmake --build " + shlex.quote(str(conversion_build))
        + " --clean-first --target " + " ".join(ANALYZER_TARGETS)
        + " > " + shlex.quote(str(conversion_log)) + " 2>&1"])
    matrix.run("check:conversion", [sys.executable,
                                    str(root / "tools/checks/check_conversion.py"),
                                    "--log", str(conversion_log)])

    sim_build = build_root / "ci-sim-san"
    matrix.run("host:sim-san-configure", ["cmake", "-S", str(root / "tests"),
                                          "-B", str(sim_build), "-G", "Ninja",
                                          "-DCMAKE_BUILD_TYPE=Debug",
                                          *ccache_args(),
                                          f"-DCMAKE_C_FLAGS={SIM_SANITIZER_FLAGS}",
                                          "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined"])
    matrix.run("host:sim-san-build", ["cmake", "--build", str(sim_build),
                                      "--target", "firmware_sim",
                                      "idis_host_runner"])
    matrix.run("host:sim-san-test", ["ctest", "--test-dir", str(sim_build),
                                     "-j", parallel_jobs(),
                                     "-R", "firmware_sim|firmware_acceptance",
                                     "--output-on-failure"])
    run_target_acceptance(matrix, root / "targets" / "metering" / "idis_single", sim_build,
                          root, build_root, suffix="-san",
                          runner=sim_build / "idis_host_runner")
    matrix.run("host:sim-san-fuzz", [sys.executable,
                                     str(root / "tools/generators/fuzz_idis_eeprom.py"),
                                     "--runner", str(sim_build / "idis_host_runner"),
                                     "--workdir", str(build_root / "acceptance/fuzz-idis"),
                                     "--stride", "512"])

    print("== shared checks ==")
    # Run stateful/multi-core checks serially; run the read-only static checks in parallel.
    for label, command in [
        ("check:board-modes", [str(root / "tools/checks/check-board-modes.sh")]),
        ("check:audit", [sys.executable, str(root / "tools/checks/check_idis_audit.py"),
                         str(host_build / "idis_host_runner")]),
        ("check:soc-matrix", [sys.executable, str(root / "tools/generators/build_soc_matrix.py"),
                              "--build-dir", str(build_root / "soc-matrix")]),
        ("check:budgets", [sys.executable, str(root / "tools/checks/check_budgets.py"),
                           "--sim", str(host_build / "firmware_sim")]),
        ("check:perf-baseline", [sys.executable,
                                 str(root / "tools/checks/check_perf_baseline.py"),
                                 "--sim", str(host_build / "firmware_sim")]),
    ]:
        matrix.check(label, command)
    with matrix.parallel():
      for label, command in [
        ("check:schema-self", [str(root / ".local/linux-x86_64/bin/hx"),
                               "schema", "self-check"]),
        ("check:schema", [str(root / ".local/linux-x86_64/bin/hx"),
                          "schema", "hfp-bundle", "verify",
                          "--module", "nd-core=" + str(root / "modules/nd-core/schemas"),
                          "--module", "nd-proto-dl698=" + str(root / "modules/nd-proto-dl698/schemas"),
                          "--module", "nd-profiles-stategrid=" + str(root / "modules/nd-profiles-stategrid/schemas"),
                          "--module", "nd-profiles-idis=" + str(root / "modules/nd-profiles-idis/schemas"),
                          "--root", str(root),
                          "--object-gen", "components/profiles/stategrid_single/object/generated",
                          "--idis-gen", "components/profiles/idis_pack3/mapper_idis/generated",
                          "--strict-stale"]),
        # The meter bundle cannot carry the dual-core IPC schema; verify its
        # generated header as a standalone hx artifact.
        ("check:ipc-schema", [str(root / ".local/linux-x86_64/bin/hx"),
                              "schema", "verify",
                              str(root / "modules/nd-core/schemas/ipc_amp.yaml"),
                              "-o", str(root / "components/ipc/amp/generated"),
                              "--strict-stale"]),
        # The versioned module ABI is a standalone hx artifact as well.
        ("check:mod-abi-schema", [str(root / ".local/linux-x86_64/bin/hx"),
                                  "schema", "verify",
                                  str(root / "modules/nd-core/schemas/mod_abi.yaml"),
                                  "-o", str(root / "components/mod_abi/generated"),
                                  "--strict-stale"]),
        # The Modbus register map is a standalone hx artifact.
        ("check:modbus-schema", [str(root / ".local/linux-x86_64/bin/hx"),
                                 "schema", "verify",
                                 "--module", "product-energy-bms-pcs=" + str(
                                     root / "targets/energy_control/bms_pcs_dualcore/schemas"),
                                 "-o", str(root / "components/protocol/modbus/generated"),
                                 "--strict-stale"]),
        ("check:module-contracts", [str(root / "tools/checks/check_module_contracts.sh")]),
        ("check:profile-s", [str(root / "tools/checks/check_profile_s.sh")]),
        ("check:idis-profile-tables", [sys.executable,
                                       str(root / "tools/checks/check_idis_profile_tables.py"),
                                       "--host-build", str(host_build)]),
        ("check:sg698-object-tables", [sys.executable,
                                       str(root / "tools/checks/check_sg698_object_tables.py")]),
        ("check:modules", [sys.executable, str(root / "tools/checks/check_modules.py")]),
        ("check:units", [sys.executable, str(root / "tools/checks/check_units.py")]),
        ("check:protocol-size", [sys.executable, str(root / "tools/checks/check_protocol_size.py")]),
        ("check:folder-shape", [sys.executable, str(root / "tools/checks/check_folder_shape.py")]),
        ("check:evidence-stale", [sys.executable, str(root / "tools/checks/check_evidence_stale.py")]),
        ("check:legacy-compat", [sys.executable, str(root / "tools/checks/check_legacy_compat.py")]),
        ("check:product-callers", [sys.executable, str(root / "tools/checks/check_product_callers.py")]),
        ("check:domain", [sys.executable, str(root / "tools/checks/check_domain_contracts.py")]),
        ("check:domain-definitions", [sys.executable, str(root / "tools/checks/check_domain_definitions.py")]),
        ("check:public-structs", [sys.executable, str(root / "tools/checks/check_public_structs.py")]),
        ("check:rtos", [sys.executable, str(root / "tools/checks/check_rtos_targets.py")]),
        ("check:rtos-model", [sys.executable, str(root / "tools/checks/check_rtos_model.py")]),
        ("check:ids", [sys.executable, str(root / "tools/checks/check_idis_ids.py")]),
        ("check:id-docs", [sys.executable, str(root / "tools/checks/check_idis_docs.py")]),
        ("check:rom-budget-docs", [sys.executable, str(root / "tools/checks/check_rom_budget_docs.py")]),
        ("check:doc-evidence", [sys.executable, str(root / "tools/check_doc_evidence.py")]),
        ("check:shell-pipes", [sys.executable, str(root / "tools/checks/check_shell_pipes.py")]),
        ("check:isr-para", [sys.executable, str(root / "tools/checks/check_isr_para.py")]),
        ("check:acceptance-matrix", [sys.executable, str(root / "tools/checks/check_acceptance_matrix.py")]),
        ("check:risk-register", [sys.executable, str(root / "tools/checks/check_risk_register.py")]),
        ("check:board-esam-deferral", [sys.executable, str(root / "tools/checks/check_board_esam_deferral.py")]),
        ("check:formal-docs", [sys.executable, str(root / "tools/checks/check_formal_docs.py")]),
        ("check:layers", [str(root / "tools/checks/check-layers.sh")]),
        ("check:build-visibility", [sys.executable,
                                    str(root / "tools/checks/check_build_visibility.py")]),
        ("check:ci-registry", [sys.executable, str(root / "tools/checks/check_ci_registry.py")]),
        ("check:status-report", [sys.executable, str(root / "tools/generate_status_report.py"),
                                 "--verify"]),
        ("check:target-kernel", [sys.executable, str(root / "tools/checks/check_target_kernel.py")]),
        ("check:platform", [sys.executable, str(root / "tools/checks/check_platform_boundary.py")]),
        ("check:multi-soc", [sys.executable, str(root / "tools/checks/check_multi_soc_matrix.py")]),
        ("check:drivers", [sys.executable, str(root / "tools/checks/check_drivers.py")]),
        ("check:meter-record", [sys.executable, str(root / "tools/generators/gen_meter_record.py"), "--check"]),
        ("check:sg645-record",
         [sys.executable,
          str(root / "tools/generators/gen_sg645_record_table.py"),
          "--check"]),
        ("check:tariff-limits", [sys.executable, str(root / "tools/checks/check_tariff_limits.py")]),
        ("check:param-tables", [sys.executable, str(root / "tools/checks/check_param_tables.py"),
                                "--source", str(root / "targets/metering/stategrid_single/protocol698/nd698_core.c"),
                                "--elf", str(host_build / "firmware_sim")]),
        # The compact parameter schema is the switch candidate for W6-06. It is
        # not compiled into the firmware yet, so this gate keeps the committed
        # YAML equal to the hand-written C table instead of letting it drift.
        ("check:param-table-extract", [sys.executable,
                                       str(root / "tools/generators/parameter_table.py"),
                                       "--check"]),
        # The two compact headers are hx output: byte-for-byte verification of
        # the checked-in files against the committed parameter-table schemas.
        # One directory per table keeps each folder a single-file shape.
        ("check:param-headers", [str(root / ".local/linux-x86_64/bin/hx"),
                                 "schema", "verify",
                                 str(root / "tools/generators/parameter_tables/stategrid_parameter_item.yaml"),
                                 "-o", str(root / "components/profiles/stategrid_single/object/param_generated/item")]),
        ("check:param-headers-1", [str(root / ".local/linux-x86_64/bin/hx"),
                                   "schema", "verify",
                                   str(root / "tools/generators/parameter_tables/stategrid_parameter_item_1.yaml"),
                                   "-o", str(root / "components/profiles/stategrid_single/object/param_generated/item_1")]),
        ("check:ram-budget-counts", [sys.executable, str(root / "tools/checks/check_ram_budget_counts.py")]),
        ("check:dead-code", [sys.executable, str(root / "tools/checks/check_dead_code.py")]),
        ("check:legacy-symbols", [sys.executable, str(root / "tools/check_legacy_symbols.py")]),
        ("check:unused-result", [sys.executable, str(root / "tools/checks/check_unused_result.py")]),
        ("check:mutable-globals", [sys.executable, str(root / "tools/checks/check_mutable_globals.py")]),
        ("check:domain-target-drift", [sys.executable, str(root / "tools/checks/check_domain_target_drift.py")]),
        ("check:board-contract-drift", [sys.executable, str(root / "tools/checks/check_board_contract_drift.py")]),
        ("check:products", [sys.executable, str(root / "tools/product_manifest.py"), "--check-all"]),
        ("check:port-bindings-sim", [sys.executable, str(root / "tools/checks/check_port_bindings.py"),
                                     "--product", "meter_electricity_single_phase_cn",
                                     "--elf", str(host_build / "firmware_sim")]),
      ]:
          matrix.check(label, command)

    # A fast libFuzzer smoke keeps tests/fuzz/build.sh link regressions visible
    # in the default CI; the full 10k-run sweep stays in the GitHub workflow.
    if shutil.which("clang"):
        matrix.check("check:fuzz-smoke",
                     [str(root / "tools/checks/check_fuzz.sh"), "--runs", "10"])

    targets = discover_targets(root)
    for target in targets:
        if target_kind(target) in ("skip", "host"):
            continue
        acceptance = target / "tests/acceptance"
        cases = acceptance_cases(target)
        if cases is None:
            print(f"[{target.name}:acceptance-entry] missing tests/acceptance")
            matrix.failures.append(f"{target.name}:acceptance-entry")
        elif not any(cases.glob("test_*.py")) and not any(acceptance.glob("*.sh")):
            print(f"[{target.name}:acceptance-entry] no test cases")
            matrix.failures.append(f"{target.name}:acceptance-entry")
    print("== target matrix ==")
    for target in targets:
        kind = target_kind(target)
        if kind == "host":
            print(f"TARGET {target.name}: unit=shared build=host acceptance=shared")
            continue
        if kind == "skip":
            print(f"TARGET {target.name}: skipped (no build descriptor)")
            continue
        if kind == "legacy":
            matrix.check(f"{target.name}:legacy", [str(root / "tools/checks/check-legacy.sh")])
            matrix.check(f"{target.name}:arm", [str(root / "tools/checks/check-arm.sh")])
            matrix.check(f"{target.name}:persistence", [str(root / "tools/checks/check-persistence.sh")])
            matrix.check(f"{target.name}:instance", [sys.executable, str(root / "tools/checks/check_instance_boundary.py")])
            matrix.check(f"{target.name}:mbase", [sys.executable, str(root / "tools/checks/check_mbase_access.py")])
            bindings_elf = build_root / f"{target.name}-port-bindings.elf"
            objects_map = build_root / f"{target.name}-objects.tsv"
            link_map = build_root / f"{target.name}-link.map"
            analysis_dir = build_root / f"{target.name}-analysis"
            matrix.check(f"{target.name}:link", [sys.executable, str(root / "tools/checks/check-firmware-link.py"),
                                                "--product", "meter_electricity_single_phase_cn",
                                                "--elf", str(bindings_elf),
                                                "--symbols", str(objects_map),
                                                "--map", str(link_map),
                                                "--analysis", str(analysis_dir)])
            matrix.check(f"{target.name}:user-alloc", [
                sys.executable, str(root / "tools/checks/check_user_alloc.py"),
                "--elf", str(bindings_elf),
                "--map", str(link_map),
                "--manifest", str(objects_map)])
            matrix.check(f"{target.name}:port-bindings", [
                sys.executable, str(root / "tools/checks/check_port_bindings.py"),
                "--product", "meter_electricity_single_phase_cn",
                "--elf", str(bindings_elf),
                "--objdump", os.environ.get("OBJDUMP", "arm-none-eabi-objdump")])
            matrix.check(f"{target.name}:board-esam-deferral", [
                sys.executable, str(root / "tools/checks/check_board_esam_deferral.py"),
                "--elf", f"{target.name}={bindings_elf}"])
            print(f"TARGET {target.name}: build=gnu unit=shared acceptance=firmware_sim+firmware_acceptance")
            continue
        if (kind == "cmake"
                and (target / "board/board_transport.h").is_file()
                and target.name not in TRANSPORT_TARGETS):
            print(f"[{target.name}:transport-lane] add the target to TRANSPORT_TARGETS")
            matrix.failures.append(f"{target.name}:transport-lane")
        runtime_defines = ()
        if target.name in TRANSPORT_TARGETS:
            runtime_defines = IMAGE_VARIANTS
        elif target.name in RUNTIME_VARIANTS:
            runtime_defines = RUNTIME_VARIANTS[target.name]
        else:
            runtime_defines = (("", "", ()),)
        built_any = False
        for runtime, transport, defines in runtime_defines:
            suffix = ""
            if runtime:
                suffix = (f"-{runtime}-{transport}" if transport
                          else f"-{runtime}")
            variant_defines = list(defines)
            if runtime:
                variant_defines.append(f"-DAPP_RUNTIME={runtime}")
                if transport:
                    variant_defines.append(f"-DND_BOARD_TRANSPORT={transport}")
            label = f"{target.name}:{suffix or 'default'}"
            build = configure_build(matrix, target, root, build_root,
                                    suffix=suffix,
                                    defines=tuple(variant_defines))
            if build is None:
                continue
            built_any = True
            for elf in firmware_elves(build):
                if target.name == "idis_single":
                    matrix.check(f"{label}:firmware", [
                        sys.executable, str(root / "tools/checks/check_idis_firmware.py"),
                        str(elf)])
                if (target / "board/board_transport.h").is_file():
                    matrix.check(f"{label}:board-esam-deferral", [
                        sys.executable, str(root / "tools/checks/check_board_esam_deferral.py"),
                        "--elf", f"{target.name}={elf}"])
                if target.name in TRANSPORT_TARGETS:
                    check_transport_symbols(matrix, f"{label}:symbols", elf,
                                            irq=transport == "irq")
                print_rom(f"{label}:{elf.stem}:rom", elf)
        if not built_any:
            continue
        run_target_acceptance(matrix, target, host_build, root, build_root)
        print(f"TARGET {target.name}: build=cmake unit=shared acceptance=target")

    # Every firmware image and its .su/.ci analysis now exist: the unified
    # ROM / static RAM / call-graph stack gate runs once over all of them.
    budgets_json = build_root / "elf-budgets.json"
    matrix.check("check:elf-budgets", [
        sys.executable, str(root / "tools/check_elf_budgets.py"),
        "--build-root", str(build_root), "--json", str(budgets_json)])

    # status.json must name exactly the numbers measured in this run, so the
    # checked-in G3 evidence cannot drift from the ELF matrix.
    matrix.check("check:status-report-budgets", [
        sys.executable, str(root / "tools/generate_status_report.py"),
        "--verify", "--elf-budgets-json", str(budgets_json)])

    # The link evidence is the build tree, so this runs after the target matrix.
    matrix.check("check:product-link",
                 [sys.executable,
                  str(root / "tools/checks/check_product_component_usage.py")])

    # The Renode profiles are checked against the ELF artifacts built above,
    # so this also runs after the target matrix. The checker proves its own
    # negative fixtures on every invocation; a missing artifact fails.
    matrix.check("check:renode-parity",
                 [sys.executable,
                  str(root / "tools/checks/check_renode_parity.py"),
                  "--root", str(root)])

    if matrix.failures:
        print("== FAILED ==")
        for failure in matrix.failures:
            print(f"FAIL {failure}")
        return 1
    print("== all targets ok ==")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
