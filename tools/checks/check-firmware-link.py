#!/usr/bin/env python3
"""Link a product source list into a final GNU ELF using the V85XXP map.

--symbols writes the numbered object to repo-relative source map that
check_user_alloc.py needs to attribute linker-map addresses back to sources.
"""

from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))
import legacy_baseline as baseline
import product_manifest

ROOT = Path(baseline.ROOT)
GNU_DIR = ROOT / "targets/metering/stategrid_single/firmware/gnu"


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
    parser.add_argument("--elf", metavar="FILE",
                        help="copy the linked ELF here for later checks")
    parser.add_argument("--manifest", metavar="FILE",
                        help="write the linked source list after a successful link")
    parser.add_argument("--symbols", metavar="FILE",
                        help="write the object -> source map after a successful link")
    parser.add_argument("--map", metavar="FILE",
                        help="copy the linker map here after a successful link")
    parser.add_argument("--analysis", metavar="DIR",
                        help="copy the .su and .ci analysis files here")
    parser.add_argument("--product")
    args = parser.parse_args()

    product_sources = None
    if args.product:
        try:
            product_file = product_manifest.find_product(args.product)
        except product_manifest.ProductError as error:
            print(error)
            return 1
        index = product_manifest.unit_index()
        ordered, errors = product_manifest.closure(product_file, index)
        if errors:
            print("\n".join(errors))
            return 1
        product_sources = []
        seen = set()
        for name in ordered:
            for source in product_manifest.unit_sources(index[name], index):
                key = os.path.normpath(str(source))
                if key not in seen:
                    seen.add(key)
                    product_sources.append(key)

    import xml.etree.ElementTree as ET

    tree = ET.parse(baseline.EWP)
    configuration = baseline.first_configuration(tree)
    includes = [baseline.resolve(path)
                for path in baseline.collect_option(configuration, "CCIncludePath2")]
    defines = baseline.collect_option(configuration, "CCDefines")
    sources = baseline.collect_sources(tree)

    if product_sources is not None:
        ewp_sources = {os.path.normpath(source) for source in sources}
        missing = sorted(set(product_sources) - ewp_sources)
        extra = sorted(ewp_sources - set(product_sources))
        if missing or extra:
            if missing:
                print(f"product {args.product} sources missing from the IAR project:")
                for source in missing:
                    print("  " + os.path.relpath(source, ROOT))
            if extra:
                print(f"IAR project sources outside product {args.product}:")
                for source in extra:
                    print("  " + os.path.relpath(source, ROOT))
            print("the product source list and the .ewp must match; "
                  "update the manifest or the IAR project")
            return 1
        sources = product_sources

    flags = [
        "-std=gnu11",
        "-mcpu=cortex-m0",
        "-mthumb",
        "-ffreestanding",
        "-w",
        "-fpermissive",
        "-Oz",
        "-fno-tree-loop-im",
        "-fno-move-loop-invariants",
        "-fno-tree-loop-ivcanon",
        "-g",
        "-flto",
        "-ffunction-sections",
        "-fdata-sections",
        "-fstack-usage",
        "-fcallgraph-info=su",
        "-I",
        str(ROOT),
        "-I",
        str(ROOT / "components/profiles/stategrid_single/object/generated/meta"),
    ]
    for path in includes:
        flags += ["-I", path]
    for define in defines:
        flags.append("-D" + define)

    build_dir = Path(tempfile.mkdtemp(prefix="blade-firmware-"))
    objects = []
    linked_sources = []
    object_sources = {}
    compile_jobs = []
    for index, source in enumerate(sources):
        if not os.path.isfile(source):
            continue
        compile_jobs.append((Path(source), build_dir / f"{index:03d}.o",
                             os.path.relpath(source, ROOT)))
    for extra in ("startup.c", "link_stubs.c"):
        extra_source = GNU_DIR / extra
        compile_jobs.append((extra_source, build_dir / extra.replace(".c", ".o"),
                             extra))
    extra_sources = {job[0] for job in compile_jobs[len(compile_jobs) - 2:]}
    workers = max(1, min(8, os.cpu_count() or 1))
    with ThreadPoolExecutor(max_workers=workers) as pool:
        results = list(pool.map(
            lambda job: compile_one(job[0], job[1], flags), compile_jobs))
    for (source, obj, label), result in zip(compile_jobs, results):
        if result.returncode != 0:
            print(f"compile failed: {label}")
            print(result.stderr[:2000])
            if not args.keep:
                shutil.rmtree(build_dir, ignore_errors=True)
            return 1
        objects.append(obj)
        if source not in extra_sources:
            linked_sources.append(str(source))
        object_sources[str(obj)] = label

    elf = build_dir / "firmware.elf"
    link = [
        "arm-none-eabi-gcc",
        "-mcpu=cortex-m0",
        "-mthumb",
        "-flto",
        "-fstack-usage",
        "-fcallgraph-info=su",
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
        "-lm",
        "-Wl,--end-group",
    ]
    result = subprocess.run(link, capture_output=True, text=True,
                            errors="replace", cwd=build_dir)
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

    if args.elf:
        target = Path(args.elf)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(elf, target)
        print(f"linked ELF: {target}")

    if args.map:
        target = Path(args.map)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(build_dir / "firmware.map", target)
        print(f"linker map: {target}")

    if args.symbols:
        target = Path(args.symbols)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(
            "".join(f"{obj}\t{source}\n"
                    for obj, source in sorted(object_sources.items())),
            encoding="utf-8")
        print(f"object map: {target}")

    if args.analysis:
        target = Path(args.analysis)
        target.mkdir(parents=True, exist_ok=True)
        copied = 0
        for pattern in ("*.su", "*.ci"):
            for path in build_dir.rglob(pattern):
                shutil.copyfile(path, target / path.name)
                copied += 1
        print(f"analysis files: {target} ({copied} .su/.ci)")

    if args.manifest:
        Path(args.manifest).write_text(
            "".join(f"{source}\n" for source in linked_sources), encoding="utf-8")

    print(f"firmware link ok ({len(objects)} objects, {elf.stat().st_size} bytes)")
    if args.keep:
        print(f"kept {build_dir}")
    else:
        shutil.rmtree(build_dir, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
