#!/usr/bin/env python3
"""Link the IAR source list into a final GNU ELF using the V85XXP map."""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_components
import legacy_baseline as baseline
import product_manifest

ROOT = Path(baseline.ROOT)
GNU_DIR = ROOT / "targets/stategrid_meter/firmware/gnu"


def compile_one(source: Path, obj: Path, flags: list[str]) -> subprocess.CompletedProcess:
    return subprocess.run(
        ["arm-none-eabi-gcc", *flags, "-c", str(source), "-o", str(obj)],
        capture_output=True,
        text=True,
        errors="replace",
        timeout=60,
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--keep", action="store_true")
    parser.add_argument("--product")
    args = parser.parse_args()

    selected = None
    if args.product:
        product_file = ROOT / "products" / args.product / "product.yaml"
        if not product_file.exists():
            print(f"unknown product: {args.product}")
            return 1
        ordered, errors = product_manifest.closure(
            product_file, product_manifest.component_index())
        if errors:
            print("\n".join(errors))
            return 1
        selected = set(ordered)

    import xml.etree.ElementTree as ET

    tree = ET.parse(baseline.EWP)
    configuration = baseline.first_configuration(tree)
    includes = [baseline.resolve(path)
                for path in baseline.collect_option(configuration, "CCIncludePath2")]
    defines = baseline.collect_option(configuration, "CCDefines")
    sources = baseline.collect_sources(tree)

    owners = []
    for component in check_components.discover():
        for owned in component.get("paths", []):
            owners.append((os.path.join(check_components.ROOT, owned), component))

    def owner_of(source):
        match = None
        for owned, component in owners:
            if source == owned or source.startswith(owned + os.sep):
                if match is None or len(owned) > len(match[0]):
                    match = (owned, component)
        return match[1].get("name") if match else None

    if selected is not None:
        skipped = []
        kept = []
        for source in sources:
            if owner_of(source) in selected:
                kept.append(source)
            else:
                skipped.append(os.path.relpath(source, ROOT))
        if skipped:
            print(f"product {args.product} does not select {len(skipped)} sources:")
            for rel in skipped[:20]:
                print("  " + rel)
            return 1
        sources = kept

    flags = [
        "-std=gnu11",
        "-mcpu=cortex-m0",
        "-mthumb",
        "-ffreestanding",
        "-w",
        "-fpermissive",
        "-Os",
        "-ffunction-sections",
        "-fdata-sections",
        "-I",
        str(ROOT),
    ]
    for path in includes:
        flags += ["-I", path]
    for define in defines:
        flags.append("-D" + define)

    build_dir = Path(tempfile.mkdtemp(prefix="blade-firmware-"))
    objects = []
    for index, source in enumerate(sources):
        if not os.path.isfile(source):
            continue
        obj = build_dir / f"{index:03d}.o"
        result = compile_one(Path(source), obj, flags)
        if result.returncode != 0:
            print(f"compile failed: {os.path.relpath(source, ROOT)}")
            print(result.stderr[:2000])
            if not args.keep:
                shutil.rmtree(build_dir, ignore_errors=True)
            return 1
        objects.append(obj)

    for extra in ("startup.c", "link_stubs.c"):
        result = compile_one(GNU_DIR / extra, build_dir / extra.replace(".c", ".o"), flags)
        if result.returncode != 0:
            print(f"compile failed: {extra}")
            print(result.stderr[:2000])
            if not args.keep:
                shutil.rmtree(build_dir, ignore_errors=True)
            return 1
        objects.append(build_dir / extra.replace(".c", ".o"))

    elf = build_dir / "firmware.elf"
    link = [
        "arm-none-eabi-gcc",
        "-mcpu=cortex-m0",
        "-mthumb",
        "-nostartfiles",
        "-T",
        str(GNU_DIR / "link.ld"),
        "-Wl,--gc-sections",
        "-Wl,-Map," + str(build_dir / "firmware.map"),
        "-o",
        str(elf),
        *(str(obj) for obj in objects),
        "-Wl,--start-group",
        "-lc",
        "-lgcc",
        "-lnosys",
        "-Wl,--end-group",
    ]
    result = subprocess.run(link, capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        print("firmware link failed")
        print(result.stderr[:4000])
        if args.keep:
            print(f"kept {build_dir}")
        else:
            shutil.rmtree(build_dir, ignore_errors=True)
        return 1

    undefined = subprocess.run(
        ["arm-none-eabi-nm", "-u", str(elf)],
        capture_output=True,
        text=True,
        errors="replace",
    )
    names = [line.split()[-1] for line in undefined.stdout.splitlines() if line.split()]
    if names:
        print("unexpected undefined symbols: " + ", ".join(names[:20]))
        if not args.keep:
            shutil.rmtree(build_dir, ignore_errors=True)
        return 1

    print(f"firmware link ok ({len(objects)} objects, {elf.stat().st_size} bytes)")
    if args.keep:
        print(f"kept {build_dir}")
    else:
        shutil.rmtree(build_dir, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
