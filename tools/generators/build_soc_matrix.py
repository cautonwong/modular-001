#!/usr/bin/env python3
"""Build and verify the multi-SoC / multi-RTOS platform matrix.

Three SoC families: v85xxp V8500 (the existing IDIS images), STM32U5 and
NXP MCXN947. Live RTOS images build when their external kernel checkout is
present: FreeRTOS on MCXN947; ThreadX, uC/OS-III, RT-Thread and Zephyr on
STM32U5 (UCOS3_KERNEL_DIR / RTTHREAD_KERNEL_DIR / ZEPHYR_KERNEL_DIR workspace).

The same `domains/common` and `components/core/fifo` sources are compiled
into every image. The script reads compile_commands.json and fails when the
shared source set or any shared file digest differs between images.
"""
from __future__ import annotations

import argparse
import configparser
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
IMAGES = (
    ("stm32u5_baremetal", "stm32u5", "baremetal", "live"),
    ("mcxn947_baremetal", "mcxn947", "baremetal", "live"),
    ("mcxn947_freertos", "mcxn947", "freertos", "live"),
    ("stm32u5_threadx", "stm32u5", "threadx", "live"),
    ("stm32u5_ucos3", "stm32u5", "ucos3", "live"),
    ("stm32u5_rtthread", "stm32u5", "rtthread", "live"),
    ("stm32u5_zephyr", "stm32u5", "zephyr", "live"),
)
CONTRACTS = ("zephyr", "rtthread")


def run(command: list[str], cwd: Path | None = None,
        env: dict[str, str] | None = None) -> int:
    print("+", " ".join(command), flush=True)
    return subprocess.run(command, cwd=cwd, env=env).returncode


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def shared_sources(build: Path) -> dict[str, dict[str, str]]:
    result: dict[str, dict[str, str]] = {}
    sources: list[tuple[Path, dict[str, str]]] = [
        (build / "compile_commands.json", {}),
        (build / "zephyr/compile_commands.json", {"app": "stm32u5_zephyr"}),
    ]
    for path, aliases in sources:
        if not path.is_file():
            continue
        compile_commands = json.loads(path.read_text(encoding="utf-8"))
        per_target: dict[str, set[str]] = {}
        for entry in compile_commands:
            output = entry.get("output", "")
            marker = "CMakeFiles/"
            if marker not in output:
                continue
            target = output.split(marker, 1)[1].split(".dir/", 1)[0]
            target = aliases.get(target, target)
            source = Path(entry["file"]).resolve()
            try:
                relative = source.relative_to(ROOT).as_posix()
            except ValueError:
                continue
            if relative.startswith(("domains/", "components/")):
                per_target.setdefault(target, set()).add(relative)
        for target, files in per_target.items():
            result[target] = {name: digest(ROOT / name)
                              for name in sorted(files)}
    return result


def zephyr_workspace() -> Path | None:
    env = os.environ.get("ZEPHYR_KERNEL_DIR", "")
    if not env:
        return None
    workspace = Path(env).resolve()
    return workspace if (workspace / ".west/config").is_file() else None


def build_zephyr(build: Path, workspace: Path) -> bool:
    config = configparser.ConfigParser()
    config.read(workspace / ".west/config")
    env = os.environ.copy()
    zephyr_base = env.get("ZEPHYR_BASE", "")
    if not zephyr_base:
        manifest = config.get("manifest", "path", fallback="")
        if not manifest:
            return False
        zephyr_base = str(workspace / manifest)
    # Resolve workspace symlinks: CMake writes depfiles relative to the real
    # Zephyr path, so a symlinked ZEPHYR_BASE makes the generated linker
    # scripts look stale on every run.
    env["ZEPHYR_BASE"] = str(Path(zephyr_base).resolve())
    zbuild = build / "zephyr"
    cache = zbuild / "CMakeCache.txt"
    if cache.is_file():
        cached = re.search(r"^ZEPHYR_BASE:PATH=(.+)$",
                           cache.read_text(encoding="utf-8", errors="replace"),
                           re.M)
        if cached and cached.group(1) != env["ZEPHYR_BASE"]:
            shutil.rmtree(zbuild)
    if run([sys.executable, "-m", "west", "build", "-b", "b_u585i_iot02a",
            "-d", str(zbuild), "-s", str(ROOT / "tests/platform/zephyr")],
           cwd=workspace, env=env) != 0:
        return False
    elf = zbuild / "zephyr/zephyr.elf"
    if not elf.is_file():
        return False
    shutil.copy2(elf, build / "stm32u5_zephyr.elf")
    return True


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--build-dir", type=Path,
                        default=ROOT / "build/soc-matrix")
    parser.add_argument("--strict", action="store_true",
                        help="fail when a live kernel is absent")
    parser.add_argument("--require-kernels", action="store_true",
                        help="fail when any live RTOS kernel is absent (or set HFP_REQUIRE_ALL_RTOS=ON)")
    args = parser.parse_args()
    build = args.build_dir.resolve()

    freertos = Path(os.environ.get(
        "FREERTOS_KERNEL_DIR",
        str(ROOT / "infra/third_party/freertos/FreeRTOS-KernelV11.3.3")))
    threadx = Path(os.environ.get(
        "THREADX_KERNEL_DIR",
        str(ROOT / "infra/third_party/threadx/ThreadX")))
    ucos3 = Path(os.environ.get(
        "UCOS3_KERNEL_DIR",
        str(ROOT / "infra/third_party/ucos3/uC-OS3-3.08.02")))
    rtthread_env = os.environ.get("RTTHREAD_KERNEL_DIR", "")
    rtthread = Path(rtthread_env) if rtthread_env else None
    commanded = ["cmake", "-S", str(ROOT / "tests/platform"), "-B", str(build),
                 "-G", "Ninja",
                 "-DCMAKE_TOOLCHAIN_FILE="
                 + str(ROOT / "cmake/toolchains/arm-none-eabi.cmake"),
                 "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
                 f"-DFREERTOS_KERNEL_DIR={freertos}",
                 f"-DTHREADX_KERNEL_DIR={threadx}",
                 f"-DUCOS3_KERNEL_DIR={ucos3}",
                 f"-DRTTHREAD_KERNEL_DIR={rtthread_env}"]
    if run(commanded) != 0 or run(["cmake", "--build", str(build)]) != 0:
        print("FAIL matrix build")
        return 1
    zephyr = zephyr_workspace()
    if zephyr is not None and not build_zephyr(build, zephyr):
        print("FAIL matrix build: Zephyr image")
        return 1

    expected = []
    for name, soc, rtos, _kind in IMAGES:
        elf = build / f"{name}.elf"
        if not elf.is_file():
            if rtos == "freertos" and not (freertos / "tasks.c").is_file():
                print(f"SKIP {name}: FreeRTOS kernel absent")
                continue
            if rtos == "threadx" and not (
                    threadx / "common/src/tx_initialize_kernel_enter.c").is_file():
                print(f"SKIP {name}: ThreadX kernel absent")
                continue
            if rtos == "ucos3" and not (ucos3 / "Source/os_core.c").is_file():
                print(f"SKIP {name}: uC/OS-III kernel absent")
                continue
            if rtos == "rtthread" and (
                    rtthread is None
                    or not (rtthread / "src/thread.c").is_file()):
                print(f"SKIP {name}: RT-Thread kernel absent")
                continue
            if rtos == "zephyr" and zephyr is None:
                print(f"SKIP {name}: Zephyr workspace absent")
                continue
            print(f"FAIL {name}: ELF missing")
            return 1
        expected.append((name, soc, rtos, elf))

    failures = 0
    for name, soc, rtos, elf in expected:
        if run([sys.executable, str(ROOT / "tools/checks/check_soc_elf.py"),
                "--elf", str(elf), "--soc", soc, "--rtos", rtos]) != 0:
            failures += 1
        else:
            print(f"ok {name}: SoC primitives and {rtos} glue linked")

    require_kernels = (
        args.strict
        or args.require_kernels
        or os.environ.get("HFP_REQUIRE_ALL_RTOS", "").upper() in ("1", "ON", "TRUE")
    )
    if require_kernels and len(expected) < len(IMAGES):
        print("FAIL strict: not every live RTOS image was built")
        failures += 1

    shared = shared_sources(build)
    image_targets = {name: shared.get(name) for name, _s, _r, _e in expected}
    baseline = None
    for name, files in image_targets.items():
        if not files:
            print(f"FAIL {name}: no shared domain/component compile units")
            failures += 1
            continue
        if baseline is None:
            baseline = files
        elif files != baseline:
            print(f"FAIL {name}: shared source set/digest differs")
            failures += 1

    live_rtos = sorted({rtos for _n, _s, rtos, _e in expected
                        if rtos != "baremetal"})
    matrix = {
        "socs": {name: {"elf": str(elf), "soc": soc, "rtos": rtos}
                 for name, soc, rtos, elf in expected},
        "live_rtos": live_rtos,
        "contract_rtos": sorted(rtos for rtos in CONTRACTS
                                if rtos not in live_rtos),
        "shared_sources": {name: files for name, files in image_targets.items() if files},
    }
    (build / "matrix.json").write_text(
        json.dumps(matrix, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    for name in CONTRACTS:
        library = build / f"libcontract_{name}.a"
        if not library.exists():
            # Object libraries have no archive; CMake still built the object.
            objects = [path for path in
                       build.glob(f"CMakeFiles/contract_{name}.dir/**/*")
                       if path.suffix in (".o", ".obj")]
            if not objects:
                print(f"FAIL contract_{name}: no compiled object")
                failures += 1
            else:
                print(f"ok contract_{name}: entry compiled against native stubs")
    if failures:
        print(f"FAIL matrix: {failures} failure(s)")
        return 1
    print(f"ok matrix: {len(expected)} images, shared sources identical")
    return 0


if __name__ == "__main__":
    sys.exit(main())
