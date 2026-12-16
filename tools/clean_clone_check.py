#!/usr/bin/env python3
"""Run ./ci.sh against a pristine export of HEAD.

The working tree can contain untracked files that mask a missing tracked
file. This exports the committed tree and runs the same CI entry point
there, so the result depends only on what a fresh clone would get. The
external RTOS kernels are explicit checkouts, so the working tree's paths are
forwarded when the environment does not name one.
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
from ci_matrix import (rtthread_kernel_dir, threadx_kernel_dir,
                       ucos3_kernel_dir, zephyr_workspace_dir)


def export_head(root: Path, dest: Path) -> None:
    archive = subprocess.Popen(
        ["git", "-C", str(root), "archive", "--format=tar", "HEAD"],
        stdout=subprocess.PIPE,
    )
    assert archive.stdout is not None
    extract = subprocess.run(["tar", "-x", "-C", str(dest)], stdin=archive.stdout)
    archive.stdout.close()
    if archive.wait() != 0 or extract.returncode != 0:
        raise SystemExit("failed to export HEAD")


def index_export(dest: Path) -> None:
    """Give the export the git index a real clone has.

    git archive carries no .git directory, but several ratchets list tracked
    files with git ls-files. Without an index they cannot run, and a fresh
    clone always has one.
    """
    subprocess.run(["git", "-C", str(dest), "init", "-q"], check=True)
    subprocess.run(["git", "-C", str(dest), "add", "-A"], check=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--keep", action="store_true", help="keep the export on success")
    args = parser.parse_args()

    root = args.root.resolve()
    dest = Path(tempfile.mkdtemp(prefix="blade-clean-"))
    keep = args.keep
    try:
        export_head(root, dest)
        index_export(dest)
        print(f"[clean-clone] {dest}", flush=True)
        env = os.environ.copy()
        kernel = root / "infra/third_party/freertos/FreeRTOS-KernelV11.3.3"
        if "FREERTOS_KERNEL_DIR" not in env and kernel.exists():
            env["FREERTOS_KERNEL_DIR"] = str(kernel.resolve())
            print(f"[clean-clone] external FreeRTOS: {env['FREERTOS_KERNEL_DIR']}", flush=True)
        threadx = threadx_kernel_dir(root)
        if "THREADX_KERNEL_DIR" not in env and threadx:
            env["THREADX_KERNEL_DIR"] = threadx
            print(f"[clean-clone] external ThreadX: {env['THREADX_KERNEL_DIR']}", flush=True)
        rtthread = rtthread_kernel_dir(root)
        if "RTTHREAD_KERNEL_DIR" not in env and rtthread:
            env["RTTHREAD_KERNEL_DIR"] = rtthread
            print(f"[clean-clone] external RT-Thread: {env['RTTHREAD_KERNEL_DIR']}", flush=True)
        ucos3 = ucos3_kernel_dir(root)
        if "UCOS3_KERNEL_DIR" not in env and ucos3:
            env["UCOS3_KERNEL_DIR"] = ucos3
            print(f"[clean-clone] external uC/OS-III: {env['UCOS3_KERNEL_DIR']}", flush=True)
        zephyr = zephyr_workspace_dir(root)
        if "ZEPHYR_KERNEL_DIR" not in env and zephyr:
            env["ZEPHYR_KERNEL_DIR"] = zephyr
            print(f"[clean-clone] external Zephyr: {env['ZEPHYR_KERNEL_DIR']}", flush=True)
        result = subprocess.run(["bash", str(dest / "ci.sh")], cwd=dest, env=env)
        if result.returncode != 0:
            keep = True
            print(f"[clean-clone] FAILED ({result.returncode}), kept {dest}", flush=True)
            return result.returncode
        print("[clean-clone] ok", flush=True)
        return 0
    finally:
        if not keep:
            shutil.rmtree(dest, ignore_errors=True)


if __name__ == "__main__":
    raise SystemExit(main())
