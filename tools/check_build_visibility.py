#!/usr/bin/env python3
"""Compile the plane-visibility fixtures through the same include views the
product CMake uses. A forbidden include must fail with a compiler
file-not-found error; each negative case is paired with a positive control so
a broken include path cannot pass by accident.
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_CC = "arm-none-eabi-gcc"
CFLAGS = ["-mcpu=cortex-m0", "-mthumb", "-ffreestanding", "-fsyntax-only"]


def view(base: Path, name: str, roots: list[str]) -> Path:
    path = base / name
    path.mkdir(parents=True)
    for relative in roots:
        source = ROOT / relative
        if not source.exists():
            raise SystemExit(f"visibility root missing: {relative}")
        target = path / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        # A target view exposes one product: create the parent chain and link
        # only that product directory.
        if relative.startswith("targets/") and relative.count("/") == 2:
            target.parent.mkdir(parents=True, exist_ok=True)
        target.symlink_to(source, target_is_directory=True)
    return path


def build_views(base: Path) -> dict[str, Path]:
    return {
        "domains": view(base, "domains", ["domains"]),
        "components": view(base, "components",
                           ["domains", "components"]),
        "infra": view(base, "infra", ["infra"]),
        "stategrid": view(base, "stategrid",
                          ["domains", "components", "infra",
                           "targets/metering/stategrid_single"]),
    }


CASES = (
    ("domains may not include infra", "domains",
     '#include "infra/soc/v85xxp/v8500/time_link.h"\n', "fail"),
    ("domains may not include components", "domains",
     '#include "components/core/types/type_def.h"\n', "fail"),
    ("infra may not include components", "infra",
     '#include "components/core/types/type_def.h"\n', "fail"),
    ("infra may not include domains", "infra",
     '#include "domains/common/status.h"\n', "fail"),
    ("components may not include infra", "components",
     '#include "infra/soc/v85xxp/v8500/time_link.h"\n', "fail"),
    ("stategrid may not include idis", "stategrid",
     '#include "targets/metering/idis_single/app/app_core.h"\n', "fail"),
    ("domains include domains", "domains",
     '#include "domains/common/status.h"\n', "pass"),
    ("components include core", "components",
     '#include "components/core/types/type_def.h"\n', "pass"),
    ("components include domains", "components",
     '#include "domains/common/status.h"\n', "pass"),
    ("infra include infra", "infra",
     '#include "infra/soc/v85xxp/v8500/time_link.h"\n', "pass"),
    ("stategrid include own target", "stategrid",
     '#include "targets/metering/stategrid_single/app/app_core.h"\n', "pass"),
)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--cc", default=os.environ.get("CC", DEFAULT_CC))
    args = parser.parse_args()
    failures = []
    with tempfile.TemporaryDirectory(prefix="hfp-visibility-") as temporary:
        base = Path(temporary)
        views = build_views(base)
        source = base / "case.c"
        for label, plane, text, expected in CASES:
            source.write_text(text, encoding="utf-8")
            command = [args.cc, *CFLAGS, "-I", str(views[plane]), str(source)]
            result = subprocess.run(command, capture_output=True, text=True)
            ok = (result.returncode != 0) == (expected == "fail")
            if not ok:
                failures.append(
                    f"{label}: expected {expected}, compiler exit "
                    f"{result.returncode}\n{result.stderr}")
                continue
            if expected == "fail":
                if "No such file or directory" not in result.stderr:
                    failures.append(
                        f"{label}: failed for another reason\n{result.stderr}")
                else:
                    first = next(line for line in result.stderr.splitlines()
                                 if "No such file" in line)
                    print(f"expected failure: {label}: {first.strip()}")
            else:
                print(f"expected pass: {label}")
    for failure in failures:
        print(failure, file=sys.stderr)
    if failures:
        return 1
    print("build visibility ok: plane and cross-product includes fail, "
          "allowed includes compile")
    return 0


if __name__ == "__main__":
    sys.exit(main())
