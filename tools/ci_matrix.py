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
import glob
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent / "lib"))
sys.path.insert(0, str(Path(__file__).resolve().parent / "checks"))
from check_idis_firmware import elf_sections, section_totals
import affected

ROOT = Path(__file__).resolve().parent.parent

# Linked images select their board transport at compile time. LTO may
# privatize or inline a surviving function, so match the base name with an
# optional LTO suffix. The IRQ lane must carry the UART IRQ transport and the
# POLL lane must stay free of it. SPI DMA uses the ESAM driver path only on
# the IRQ lane; the POLL lane stays free of the DMA symbol.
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

CACHE_SKIP_DIRS = {"__pycache__", ".git", ".mypy_cache", ".pytest_cache"}
CACHE_ENV_KEYS = (
    "FREERTOS_KERNEL_DIR", "THREADX_KERNEL_DIR", "UCOS3_KERNEL_DIR",
    "RTTHREAD_KERNEL_DIR", "ZEPHYR_KERNEL_DIR", "ZEPHYR_BASE",
    "ZEPHYR_TOOLCHAIN_VARIANT", "CROSS_COMPILE", "RISCV_TOOLCHAIN_DIR",
    "HFP_REQUIRE_THREADX", "HFP_REQUIRE_ALL_RTOS", "CC", "PROFILE_S_CC",
    "PROFILE_S_BUILD_DIR", "CLANG", "CLANG_RESOURCE_DIR", "FUZZ_BUILD_DIR",
)
CACHE_RULES = {
    "check:board-modes": (
        "domains", "components", "infra",
        "targets/metering/stategrid_single/board",
        "targets/metering/stategrid_single/app",
        "targets/metering/idis_single/board",
        "targets/metering/idis_single/app",
        "tools/checks/check-board-modes.sh",
    ),
    "check:soc-matrix": (
        "tests/platform", "domains/common", "components/core/fifo",
        "infra/soc", "cmake/toolchains",
        "tools/generators/build_soc_matrix.py",
        "tools/checks/check_soc_elf.py",
    ),
    "check:perf-baseline": (
        "tools/checks/check_perf_baseline.py", "tools/perf_baseline.toml",
        "build/ci-host/firmware_sim",
    ),
    "check:fuzz-smoke": (
        "tests/fuzz", "components", "domains", "infra",
        "tools/checks/check_fuzz.sh",
    ),
    "host:sim-san-fuzz": (
        "tests/fuzz", "components", "domains", "infra",
        "tools/checks/check_fuzz.sh",
    ),
    "host:test": (
        "tests", "build/ci-host/test_*", "build/ci-host/firmware_sim",
        "build/ci-host/idis_host_runner",
        "targets/metering/stategrid_single/tests/acceptance",
    ),
    "host:strict-test": (
        "tests", "build/ci-strict/test_*", "build/ci-strict/firmware_sim",
        "build/ci-strict/idis_host_runner",
    ),
    "host:sim-san-test": (
        "tests", "tests/acceptance",
        "targets/metering/stategrid_single/tests/acceptance",
        "build/ci-sim-san/firmware_sim",
        "build/ci-sim-san/idis_host_runner",
    ),
    "stategrid_single:arm": (
        "domains", "components", "tools/checks/check-arm.sh",
    ),
    "stategrid_single:legacy": (
        "domains", "components", "infra", "targets",
        "tools/checks/check-legacy.sh", "tools/checks/check_units.py",
        "tools/checks/check_platform_boundary.py",
        "tools/checks/check_externs.py", "tools/extern_baseline.txt",
    ),
    "check:elf-budgets": (
        "build/*.elf", "build/*.map",
        "build/ci-*/*.elf", "build/ci-*/*.map",
        "build/ci-*/*.bin",
        "build/ci-*/*.su", "build/ci-*/*.ci",
        "build/stategrid_single-*", "build/stategrid_single-analysis/*",
        "tools/check_elf_budgets.py", "tools/elf_budgets.toml",
        "tools/user_alloc_baseline.txt",
        "tools/lib/dwarf_sources.py",
        "tools/checks/check_idis_firmware.py",
    ),
}
CACHE_OUTPUTS = {
    "check:soc-matrix": ("build/soc-matrix/matrix.json",),
    "check:elf-budgets": ("build/elf-budgets.json",),
}


def _cache_bytes(value: str) -> bytes:
    return value.encode("utf-8", "surrogateescape")


def _hash_file(hasher, root: Path, path: Path) -> None:
    rel = path.relative_to(root).as_posix() if path.is_relative_to(root) else str(path)
    hasher.update(b"F\0" + _cache_bytes(rel) + b"\0")
    stat = path.stat()
    hasher.update(f"{stat.st_size}\0".encode())
    with path.open("rb") as handle:
        while True:
            chunk = handle.read(1 << 20)
            if not chunk:
                break
            hasher.update(chunk)
    hasher.update(b"\0")


def _hash_path(hasher, root: Path, path: Path) -> None:
    path = Path(path)
    rel = path.relative_to(root).as_posix() if path.is_relative_to(root) else str(path)
    if path.is_symlink():
        hasher.update(b"L\0" + _cache_bytes(rel) + b"\0")
        hasher.update(_cache_bytes(os.readlink(path)) + b"\0")
        return
    if path.is_dir():
        hasher.update(b"D\0" + _cache_bytes(rel) + b"\0")
        for dirpath, dirnames, filenames in os.walk(path):
            dirnames[:] = sorted(
                name for name in dirnames if name not in CACHE_SKIP_DIRS)
            base = Path(dirpath)
            for name in dirnames:
                child = base / name
                child_rel = (child.relative_to(root).as_posix()
                             if child.is_relative_to(root) else str(child))
                hasher.update(b"D\0" + _cache_bytes(child_rel) + b"\0")
            for name in sorted(filenames):
                if name.endswith(".pyc"):
                    continue
                _hash_file(hasher, root, base / name)
        return
    if path.is_file():
        _hash_file(hasher, root, path)
        return
    hasher.update(b"M\0" + _cache_bytes(rel) + b"\0")


def _hash_spec(hasher, root: Path, spec: str) -> None:
    spec = str(spec)
    hasher.update(b"S\0" + _cache_bytes(spec) + b"\0")
    if glob.has_magic(spec):
        pattern = spec if os.path.isabs(spec) else str(root / spec)
        matches = sorted(Path(item) for item in glob.glob(pattern))
        hasher.update(f"{len(matches)}\0".encode())
        for match in matches:
            _hash_path(hasher, root, match)
    else:
        path = Path(spec)
        if not path.is_absolute():
            path = root / path
        _hash_path(hasher, root, path)


def workspace_digest(root: Path) -> str:
    hasher = hashlib.sha256()
    for dirpath, dirnames, filenames in os.walk(root):
        base = Path(dirpath)
        rel_dir = base.relative_to(root)
        names = []
        for name in sorted(dirnames):
            if name in CACHE_SKIP_DIRS:
                continue
            if rel_dir == Path(".") and name == "build":
                continue
            names.append(name)
            child_rel = (base / name).relative_to(root).as_posix()
            hasher.update(b"D\0" + _cache_bytes(child_rel) + b"\0")
        dirnames[:] = names
        for name in sorted(filenames):
            if name == ".ci.lock" or name.endswith((".pyc", ".bundle")):
                continue
            _hash_file(hasher, root, base / name)
    return hasher.hexdigest()


def _git_head(path: Path) -> str:
    try:
        result = subprocess.run(
            ["git", "-C", str(path), "rev-parse", "HEAD"],
            capture_output=True, text=True, timeout=5, check=False)
    except (OSError, subprocess.SubprocessError):
        return ""
    return result.stdout.strip() if result.returncode == 0 else ""


def environment_signature(root: Path) -> str:
    parts = []
    for key in CACHE_ENV_KEYS:
        parts.append(f"{key}={os.environ.get(key, '')}")
    for key in ("FREERTOS_KERNEL_DIR", "THREADX_KERNEL_DIR",
                "UCOS3_KERNEL_DIR", "RTTHREAD_KERNEL_DIR"):
        value = os.environ.get(key, "")
        if value:
            path = Path(value).resolve()
            parts.append(f"{key}.real={path}")
            parts.append(f"{key}.head={_git_head(path)}")
    workspace_value = os.environ.get("ZEPHYR_KERNEL_DIR", "")
    if workspace_value:
        workspace = Path(workspace_value).resolve()
        parts.append(f"ZEPHYR_KERNEL_DIR.real={workspace}")
        manifest = ""
        config = workspace / ".west/config"
        if config.is_file():
            match = re.search(
                r"^\s*path\s*=\s*(\S+)\s*$",
                config.read_text(encoding="utf-8", errors="replace"), re.M)
            if match:
                manifest = match.group(1)
        zephyr_base = (workspace / manifest).resolve() if manifest else workspace
        parts.append(f"ZEPHYR_BASE.real={zephyr_base}")
        parts.append(f"ZEPHYR_BASE.head={_git_head(zephyr_base)}")
    tools = [("arm-none-eabi-gcc", "arm-none-eabi-gcc"),
             ("gcc", "gcc"),
             ("cmake", "cmake"),
             ("ninja", "ninja"),
             ("python3", sys.executable)]
    clang = os.environ.get("CLANG") or shutil.which("clang")
    if not clang and Path("/opt/clang-14/usr/bin/clang-14").is_file():
        clang = "/opt/clang-14/usr/bin/clang-14"
    if clang:
        tools.append(("clang", clang))
    for name, executable in tools:
        found = shutil.which(executable) or executable
        try:
            path = Path(found).resolve()
            stat = path.stat()
            parts.append(f"{name}={path}:{stat.st_size}:{stat.st_mtime_ns}")
        except OSError:
            parts.append(f"{name}=missing:{found}")
    return hashlib.sha256("\n".join(parts).encode("utf-8")).hexdigest()


def _step_cache_key(root: Path, env_sig: str, label: str,
                    command: list[str], inputs) -> str:
    hasher = hashlib.sha256()
    hasher.update(_cache_bytes(env_sig) + b"\0")
    hasher.update(_cache_bytes(label) + b"\0")
    hasher.update(_cache_bytes(json.dumps(command, separators=(",", ":"))) + b"\0")
    for spec in inputs:
        _hash_spec(hasher, root, str(spec))
    return hasher.hexdigest()


def _stat_record(root: Path, path: Path) -> list[object]:
    rel = path.relative_to(root).as_posix() if path.is_relative_to(root) else str(path)
    stat = path.stat()
    return [rel, stat.st_size, stat.st_mtime_ns]


def _output_records(root: Path, paths) -> list[list[object]]:
    records = []
    for item in paths:
        path = Path(item)
        if path.is_dir():
            for child in sorted(path.rglob("*")):
                if child.is_file():
                    records.append(_stat_record(root, child))
        elif path.is_file():
            records.append(_stat_record(root, path))
    return records


def _outputs_intact(root: Path, records) -> bool:
    for rel, size, mtime in records:
        path = Path(rel) if os.path.isabs(str(rel)) else root / str(rel)
        if not path.is_file():
            return False
        stat = path.stat()
        if stat.st_size != size or stat.st_mtime_ns != mtime:
            return False
    return True


def _run_cache_paths(root: Path) -> tuple[Path, Path]:
    cache = root / "build" / "ci-cache"
    return cache, cache / "last-success.json"


def _verified_run_artifacts(root: Path) -> list[Path]:
    build = root / "build"
    paths = [build / "elf-budgets.json"]
    for name in ("ci-host", "ci-strict", "ci-sim-san"):
        directory = build / name
        if directory.is_dir():
            for entry in sorted(directory.iterdir()):
                if entry.is_file() and (
                        entry.name.startswith("test_")
                        or entry.name in ("firmware_sim", "idis_host_runner")):
                    paths.append(entry)
    for pattern in ("*.elf", "ci-*/*.elf", "ci-*/*/*.elf", "ci-*/*/*/*.elf",
                    "soc-matrix/*.elf", "stategrid_single-*",
                    "stategrid_single-analysis/*"):
        paths.extend(sorted(path for path in glob.glob(str(build / pattern))
                            if Path(path).is_file()))
    return paths


def try_cached_run(root: Path, fingerprint: str) -> bool:
    _, marker = _run_cache_paths(root)
    if not marker.is_file():
        return False
    try:
        record = json.loads(marker.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return False
    if record.get("fingerprint") != fingerprint:
        return False
    if not _outputs_intact(root, record.get("artifacts", [])):
        return False
    saved = record.get("saved_at", "previous run")
    print(f"[cache] inputs unchanged since {saved}; reusing verified CI result",
          flush=True)
    return True


def save_cached_run(root: Path, fingerprint: str) -> None:
    cache, marker = _run_cache_paths(root)
    cache.mkdir(parents=True, exist_ok=True)
    record = {
        "fingerprint": fingerprint,
        "saved_at": time.strftime("%Y-%m-%d %H:%M:%S"),
        "artifacts": _output_records(root, _verified_run_artifacts(root)),
    }
    temporary = marker.with_suffix(".tmp")
    temporary.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    os.replace(temporary, marker)


class Matrix:
    def __init__(self, root: Path, use_cache: bool = True,
                 env_sig: str = "") -> None:
        self.root = root
        self.env_sig = env_sig
        self.use_cache = use_cache and os.environ.get("CI_NO_CACHE", "") not in (
            "1", "true", "TRUE", "ON", "on")
        self.cache_root = root / "build" / "ci-cache"
        self.step_cache = self.cache_root / "steps"
        self.failures: list[str] = []
        self._batch: list[tuple[str, list[str], str | None, tuple]] | None = None

    def _cache_inputs(self, cache_inputs, label: str):
        if cache_inputs is None:
            return CACHE_RULES.get(label)
        return cache_inputs

    def _cache_outputs(self, cache_outputs, label: str):
        if not cache_outputs:
            return tuple(self.root / item for item in CACHE_OUTPUTS.get(label, ()))
        return cache_outputs

    def _cache_hit(self, label: str, key: str, outputs) -> bool:
        marker = self.step_cache / f"{re.sub(r'[^A-Za-z0-9_.-]+', '_', label)}-{key}.json"
        if not marker.is_file():
            return False
        try:
            record = json.loads(marker.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            return False
        if not _outputs_intact(self.root, record.get("outputs", [])):
            return False
        print(f"[{label}] ok (cached)", flush=True)
        return True

    def _cache_store(self, label: str, key: str, outputs) -> None:
        self.step_cache.mkdir(parents=True, exist_ok=True)
        marker = self.step_cache / f"{re.sub(r'[^A-Za-z0-9_.-]+', '_', label)}-{key}.json"
        marker.write_text(json.dumps({
            "label": label,
            "outputs": _output_records(self.root, outputs),
        }, indent=2) + "\n", encoding="utf-8")

    def _execute(self, label: str, command: list[str], cwd: Path | None,
                 key: str | None, outputs) -> bool:
        print(f"[{label}] {' '.join(command)}", flush=True)
        result = subprocess.run(command, cwd=cwd or self.root, env=_child_env())
        if result.returncode != 0:
            self.failures.append(label)
            print(f"[{label}] FAILED ({result.returncode})", flush=True)
            return False
        if key is not None:
            self._cache_store(label, key, outputs)
        print(f"[{label}] ok", flush=True)
        return True

    def run(self, label: str, command: list[str], cwd: Path | None = None,
            *, cache_inputs=None, cache_outputs=()) -> bool:
        inputs = self._cache_inputs(cache_inputs, label)
        outputs = self._cache_outputs(cache_outputs, label)
        key = None
        if self.use_cache and inputs is not None:
            key = _step_cache_key(self.root, self.env_sig, label, command, inputs)
            if self._cache_hit(label, key, outputs):
                return True
        return self._execute(label, command, cwd, key, outputs)

    def check(self, label: str, command: list[str],
              *, cache_inputs=None, cache_outputs=()) -> None:
        inputs = self._cache_inputs(cache_inputs, label)
        outputs = self._cache_outputs(cache_outputs, label)
        key = None
        if self.use_cache and inputs is not None:
            key = _step_cache_key(self.root, self.env_sig, label, command, inputs)
            if self._cache_hit(label, key, outputs):
                return
        if self._batch is not None:
            self._batch.append((label, command, key, tuple(outputs)))
            return
        self._execute(label, command, None, key, outputs)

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
        cap = compute_batch_workers()
        workers = cap if max_workers is None else min(max_workers, cap)
        def _exec(item: tuple[str, list[str], str | None, tuple]):
            label, command, key, outputs = item
            res = subprocess.run(
                command, cwd=self.root, env=_child_env(),
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            return label, command, res.returncode, res.stdout, key, outputs
        with ThreadPoolExecutor(max_workers=workers) as pool:
            results = list(pool.map(_exec, batch))
        for label, command, rc, out, key, outputs in results:
            print(f"[{label}] {' '.join(command)}", flush=True)
            if out:
                print(out, end="" if out.endswith("\n") else "\n", flush=True)
            if rc != 0:
                self.failures.append(label)
                print(f"[{label}] FAILED ({rc})", flush=True)
            else:
                if key is not None:
                    self._cache_store(label, key, outputs)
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


def _positive_int_env(env: dict, key: str) -> int | None:
    raw = (env.get(key) or "").strip()
    if not raw:
        return None
    try:
        value = int(raw)
    except ValueError:
        return None
    return value if value > 0 else None


def effective_memory_gib() -> float:
    """Effective RAM in GiB: min(host MemTotal, cgroup v2/v1 memory limit)."""
    limits: list[float] = []
    try:
        for line in Path("/proc/meminfo").read_text(
                encoding="utf-8", errors="replace").splitlines():
            if line.startswith("MemTotal:"):
                kib = int(line.split()[1])
                limits.append(kib * 1024 / (1024 ** 3))
                break
    except (OSError, ValueError, IndexError):
        pass
    for candidate in (Path("/sys/fs/cgroup/memory.max"),
                      Path("/sys/fs/cgroup/memory/memory.limit_in_bytes")):
        try:
            text = candidate.read_text(encoding="utf-8").strip()
        except OSError:
            continue
        if not text or text == "max":
            continue
        try:
            value = int(text)
        except ValueError:
            continue
        # cgroup v1 uses a huge sentinel (PAGE_COUNTER_MAX) when unlimited.
        if value <= 0 or value >= (1 << 60):
            continue
        limits.append(value / (1024 ** 3))
    if not limits:
        return 16.0
    return min(limits)


def _memory_worker_cap(mem_gib: float) -> int:
    if mem_gib <= 6.5:
        return 1
    if mem_gib <= 10.0:
        return 2
    return min(4, os.cpu_count() or 1)


def compute_parallel_jobs(mem_gib: float | None = None,
                          env: dict | None = None) -> int:
    environment = os.environ if env is None else env
    for key in ("CI_JOBS", "CMAKE_BUILD_PARALLEL_LEVEL"):
        override = _positive_int_env(environment, key)
        if override is not None:
            return override
    memory = effective_memory_gib() if mem_gib is None else mem_gib
    return _memory_worker_cap(memory)


def compute_batch_workers(mem_gib: float | None = None,
                          env: dict | None = None) -> int:
    environment = os.environ if env is None else env
    for key in ("CI_JOBS", "CMAKE_BUILD_PARALLEL_LEVEL"):
        override = _positive_int_env(environment, key)
        if override is not None:
            return override
    memory = effective_memory_gib() if mem_gib is None else mem_gib
    return _memory_worker_cap(memory)


def parallel_jobs() -> str:
    return str(compute_parallel_jobs())


def _child_env() -> dict:
    env = os.environ.copy()
    jobs = compute_parallel_jobs()
    env["CMAKE_BUILD_PARALLEL_LEVEL"] = str(jobs)
    if not env.get("FORMAL_JOBS"):
        env["FORMAL_JOBS"] = str(jobs)
    return env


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
    configure_label = f"{target.name}:configure{suffix}"
    signature = hashlib.sha256(
        (matrix.env_sig + "\0" + "\0".join(configure)).encode("utf-8")
    ).hexdigest()
    marker = build / ".ci-configure-signature"
    if ((build / "build.ninja").is_file()
            and (build / "CMakeCache.txt").is_file()
            and marker.is_file()
            and marker.read_text(encoding="utf-8").strip() == signature):
        print(f"[{configure_label}] ok (cached)", flush=True)
    else:
        if not matrix.run(configure_label, configure):
            return None
        marker.write_text(signature + "\n", encoding="utf-8")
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

    def _rel(path: Path) -> str:
        try:
            return path.resolve().relative_to(root.resolve()).as_posix()
        except ValueError:
            return str(path)

    if any(cases.glob("test_*.py")):
        acceptance_inputs = (
            _rel(runner_path), _rel(cases), "tests/acceptance")
        matrix.run(f"{target.name}:accept{suffix}",
                   [sys.executable, str(root / "tests/acceptance/run.py"),
                    "--runner", str(runner_path),
                    "--cases", str(cases),
                    "--workdir", str(workdir),
                    "--evidence-dir", str(evidence)],
                   cache_inputs=acceptance_inputs)
    for script in sorted(acceptance.glob("*.sh")):
        matrix.run(f"{target.name}:accept{suffix}:{script.stem}",
                   ["bash", str(script), str(runner_path)],
                   cache_inputs=(_rel(runner_path), _rel(script),
                                 _rel(cases), "tests/acceptance"))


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
    parser.add_argument("--no-cache", action="store_true",
                        help="ignore cached verification results")
    parser.add_argument("--affected", action="store_true",
                        help="select checks from the dependency graph")
    parser.add_argument("--tier", choices=("L0", "L1", "L2", "L3"))
    parser.add_argument("--only-target",
                        help="restrict the plan/execution to one target")
    parser.add_argument("--base", help="git base ref for <base>...HEAD diff")
    parser.add_argument("--changed-files",
                        help="comma-separated deterministic changed-file input")
    parser.add_argument("--plan", action="store_true",
                        help="print the affected plan without executing")
    parser.add_argument("--json", action="store_true",
                        help="machine-readable plan JSON (use with --plan)")
    args = parser.parse_args()
    root = args.root.resolve()
    affected_requested = (args.affected or args.plan or args.tier is not None
                          or args.only_target is not None
                          or args.base is not None
                          or args.changed_files is not None)
    if affected_requested:
        changed = args.changed_files.split(",") if args.changed_files else None
        try:
            plan = affected.compute_plan(root, changed_files=changed,
                                         base=args.base)
            if args.only_target:
                valid = {record["id"] for record in affected.product_records(root)}
                name = args.only_target
                if name not in valid:
                    matches = [item for item in valid
                               if item.split("/")[-1] == name]
                    if len(matches) == 1:
                        name = matches[0]
                if name not in valid:
                    print(f"ci: unknown target {args.only_target!r}; "
                          f"valid: {sorted(valid)}", file=sys.stderr)
                    return 2
                plan = affected.with_only_target(plan, name)
        except affected.AffectedError as error:
            print(f"ci: affected plan failed: {error}", file=sys.stderr)
            return 2
        if (args.plan
                or (args.only_target and args.tier is None
                    and not args.affected and args.base is None
                    and args.changed_files is None)):
            print(plan.to_json() if args.json else plan.to_text())
            return 0
        tier = args.tier or "L0"
        if tier in ("L0", "L1", "L2"):
            return affected.execute_tier(plan, root, tier)
        # L3 intentionally falls through to the existing full matrix below.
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
    env_sig = environment_signature(root)
    cache_env_off = os.environ.get("CI_NO_CACHE", "") in (
        "1", "true", "TRUE", "ON", "on")
    use_cache = not args.no_cache and not cache_env_off
    run_fingerprint = None
    if use_cache:
        run_fingerprint = hashlib.sha256(
            (workspace_digest(root) + "\0" + env_sig).encode("utf-8")
        ).hexdigest()
        if try_cached_run(root, run_fingerprint):
            print("== all targets ok ==", flush=True)
            return 0
        _, run_marker = _run_cache_paths(root)
        run_marker.unlink(missing_ok=True)
    matrix = Matrix(root, use_cache=use_cache, env_sig=env_sig)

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
        ("check:qemu-smoke", [str(root / "tools/checks/check_qemu_smoke.sh")]),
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
        ("check:module-contracts", [str(root / "tools/checks/check_module_contracts.sh")]),
        ("check:profile-s", [str(root / "tools/checks/check_profile_s.sh")]),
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
        ("check:safety-ai-boundary", [sys.executable, str(root / "tools/checks/check_safety_ai_boundary.py")]),
        ("check:default-password", [sys.executable, str(root / "tools/checks/check_default_password.py")]),
        ("check:constant-time-compare", [sys.executable, str(root / "tools/checks/check_constant_time_compare.py")]),
        ("check:brownout-budget", [sys.executable, str(root / "tools/checks/check_brownout_budget.py")]),
        ("check:store-queue", [sys.executable, str(root / "tools/checks/check_store_queue.py")]),
        ("check:drivers", [sys.executable, str(root / "tools/checks/check_drivers.py")]),
        ("check:soc-bounded-waits", [sys.executable, str(root / "tools/checks/check_soc_bounded_waits.py")]),
        ("check:meter-record", [sys.executable, str(root / "tools/generators/gen_meter_record.py"), "--check"]),
        ("check:tariff-limits", [sys.executable, str(root / "tools/checks/check_tariff_limits.py")]),
        ("check:param-tables", [sys.executable, str(root / "tools/checks/check_param_tables.py"),
                                "--source", str(root / "targets/metering/stategrid_single/protocol698/nd698_core.c"),
                                "--elf", str(host_build / "firmware_sim")]),
        ("check:ram-budget-counts", [sys.executable, str(root / "tools/checks/check_ram_budget_counts.py")]),
        ("check:dead-code", [sys.executable, str(root / "tools/checks/check_dead_code.py")]),
        ("check:legacy-symbols", [sys.executable, str(root / "tools/checks/check_legacy_symbols.py")]),
        ("check:release-tag-tool", [sys.executable, str(root / "tools/nd.py"), "release", "tag", "--ci"]),
        ("check:affected-ci", [sys.executable, str(root / "tools/checks/check_affected_ci.py")]),
        ("check:delivery-kpi", [sys.executable, str(root / "tools/checks/check_delivery_kpi.py")]),
        ("check:driver-contracts", [sys.executable, str(root / "tools/checks/check_driver_contracts.py")]),
        ("check:scaffold-kpi", [sys.executable, str(root / "tools/checks/check_scaffold_kpi.py")]),
        ("check:unused-result", [sys.executable, str(root / "tools/checks/check_unused_result.py")]),
        ("check:mutable-globals", [sys.executable, str(root / "tools/checks/check_mutable_globals.py")]),
        ("check:domain-target-drift", [sys.executable, str(root / "tools/checks/check_domain_target_drift.py")]),
        ("check:board-contract-drift", [sys.executable, str(root / "tools/checks/check_board_contract_drift.py")]),
        ("check:board-duplicate-sources", [sys.executable, str(root / "tools/checks/check_board_duplicate_sources.py")]),
        ("check:products", [sys.executable, str(root / "tools/product_manifest.py"), "--check-all"]),
        ("check:product-toml-schema", [sys.executable, str(root / "tools/checks/check_product_toml_schema.py")]),
        ("check:catalog", [sys.executable, str(root / "tools/generators/gen_catalog.py"), "--check"]),
        ("check:minimal-example", [sys.executable, str(root / "tools/checks/check_minimal_example.py")]),
        ("check:call-depth", [sys.executable, str(root / "tools/checks/check_call_depth.py")]),
        ("check:safety-tier", [sys.executable, str(root / "tools/checks/check_safety_tier.py")]),
        ("check:sbom-soup", [sys.executable, str(root / "tools/generators/gen_sbom.py"), "--check"]),
        ("check:welmec-ln", [sys.executable, str(root / "tools/checks/check_welmec_ln.py")]),
        ("check:coverage", [sys.executable, str(root / "tools/checks/check_coverage.py")]),
        ("check:evidence-pack", [sys.executable, str(root / "tools/generators/gen_evidence_pack.py"), "--check"]),
        ("check:customer-ifdefs", [sys.executable, str(root / "tools/checks/check_customer_ifdefs.py")]),
        ("check:exception-registry", [sys.executable, str(root / "tools/checks/check_exception_registry.py")]),
        ("check:board-static-resources", [sys.executable, str(root / "tools/checks/check_board_static_resources.py")]),
        ("check:branch-policy", [sys.executable, str(root / "tools/checks/check_branch_policy.py")]),
        ("check:port-registry", [sys.executable, str(root / "tools/checks/check_port_registry.py")]),
        ("check:context-map", [sys.executable, str(root / "tools/checks/check_context_map.py")]),
        ("check:customer-overlay", [sys.executable, str(root / "tools/checks/check_customer_overlay.py")]),
        ("check:verification-tiers", [sys.executable, str(root / "tools/checks/check_verification_tiers.py")]),
        ("check:rt-blocking", [sys.executable, str(root / "tools/checks/check_rt_blocking.py")]),
        ("check:sample-block", [sys.executable, str(root / "tools/checks/check_sample_block.py")]),
        ("check:wcet-evidence", [sys.executable, str(root / "tools/checks/check_wcet_evidence.py")]),
        ("check:hil-readiness", [sys.executable, str(root / "tools/checks/check_hil_readiness.py")]),
        ("check:sync-wrapper", [sys.executable, str(root / "tools/checks/check_sync_wrapper.py")]),
        ("check:soup-license", [sys.executable, str(root / "tools/checks/check_soup_license.py")]),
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
            sources_manifest = build_root / f"{target.name}-sources.txt"
            sources_manifest.unlink(missing_ok=True)
            matrix.check(f"{target.name}:link", [sys.executable, str(root / "tools/checks/check-firmware-link.py"),
                                                "--product", "meter_electricity_single_phase_cn",
                                                "--elf", str(bindings_elf),
                                                "--symbols", str(objects_map),
                                                "--map", str(link_map),
                                                "--analysis", str(analysis_dir),
                                                "--manifest", str(sources_manifest)],
                         cache_inputs=("domains", "components", "infra",
                                       "targets/metering/stategrid_single",
                                       "tools/checks/check-firmware-link.py",
                                       "tools/lib", "tools/product_manifest.py",
                                       "cmake"),
                         cache_outputs=(bindings_elf, objects_map, link_map,
                                        analysis_dir, sources_manifest))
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
                    try:
                        elf_input = elf.resolve().relative_to(root.resolve()).as_posix()
                    except ValueError:
                        elf_input = str(elf)
                    matrix.check(f"{label}:firmware", [
                        sys.executable, str(root / "tools/checks/check_idis_firmware.py"),
                        str(elf)],
                        cache_inputs=(elf_input,
                                      "tools/checks/check_idis_firmware.py",
                                      "tools/checks/check_elf_budgets.py"))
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
                  str(root / "tools/checks/check_product_component_usage.py"),
                  "--stategrid-manifest",
                  str(build_root / "stategrid_single-sources.txt")])

    if matrix.failures:
        print("== FAILED ==")
        for failure in matrix.failures:
            print(f"FAIL {failure}")
        return 1
    if run_fingerprint is not None:
        current = hashlib.sha256(
            (workspace_digest(root) + "\0" + env_sig).encode("utf-8")
        ).hexdigest()
        if current == run_fingerprint:
            save_cached_run(root, run_fingerprint)
    print("== all targets ok ==")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
