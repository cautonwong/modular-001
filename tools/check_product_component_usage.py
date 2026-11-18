#!/usr/bin/env python3
"""Prove every selected component source reaches a product build.

Firmware products: every .c under a selected component's paths, after the
manifest exclude and tests/ rules, must be an input to that product's link.
stategrid evidence is the GNU ELF link of the IAR .ewp source list that
tools/check-firmware-link.py performs; the linked sources are read back from
the manifest it writes after a successful link, so the .ewp alone is not
evidence. The two IDIS products use the ELF link statement in the generated
build.ninja. A source compiled only in tests, used only through its header,
or not used by the product is an explicit source exception with a reason in
tools/product_link_baseline.txt. A component with no .c is header-only.

A non-firmware product is recorded with a non_firmware reason, and every .c
of its selected components must resolve into the product manifest source
list. application.metering is selected only by meter_gas and meter_water,
neither of which builds an image.

A missing build, a link object with no compile rule, a newly unlinked source,
a stale exception, and an unregistered product all fail. --self-check proves
the per-source rule in memory and runs on every invocation.
"""
from __future__ import annotations

import argparse
import io
import os
import re
import subprocess
import sys
import tempfile
from contextlib import redirect_stdout
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import product_manifest

ROOT = product_manifest.ROOT
BASELINE = ROOT / "tools/product_link_baseline.txt"
FIRMWARE_LINK = ROOT / "tools/check-firmware-link.py"

# product -> ("ewp-link",) or ("ninja", build dir, elf).
FIRMWARE = {
    "meter_electricity_single_phase_cn": ("ewp-link",),
    "meter_electricity_single_phase_idis":
        ("ninja", "build/ci-idis_ip_meter", "idis.elf"),
    "meter_electricity_single_phase_idis_freertos":
        ("ninja", "build/ci-idis_ip_meter_freertos", "idis_freertos.elf"),
}


def logical_lines(text):
    """Join ninja line continuations so one statement is one string."""
    pending = ""
    for raw in text.splitlines():
        if raw.endswith("$"):
            pending += raw[:-1]
            continue
        yield pending + raw
        pending = ""
    if pending:
        yield pending


def ninja_sources(build_dir, elf):
    path = build_dir / "build.ninja"
    compile = {}
    link = None
    for line in logical_lines(path.read_text(encoding="utf-8", errors="replace")):
        match = re.match(r"build (.+?): (C_COMPILER\S*) (.+)", line)
        if match:
            outputs = match.group(1).split("|")[0].split()
            inputs = match.group(3).split("|")[0].split()
            if len(outputs) == 1 and inputs and inputs[0].endswith(".c"):
                compile[outputs[0]] = os.path.normpath(
                    os.path.abspath(build_dir / inputs[0]))
            continue
        match = re.match(r"build (.+?): (C_EXECUTABLE_LINKER\S*) (.+)", line)
        if match and match.group(1) == elf:
            link = match.group(3).split("|")[0].split()
    if link is None:
        raise RuntimeError(f"{path}: no link statement for {elf}")
    unmapped = [obj for obj in link if obj not in compile]
    if unmapped:
        raise RuntimeError(f"{path}: link object without a compile rule: {unmapped[0]}")
    return {compile[obj] for obj in link}


def ewp_link_sources():
    """Link the IAR source list with gcc and return the compiled sources."""
    print("stategrid: linking the IAR source list with gcc")
    with tempfile.TemporaryDirectory(prefix="product-link-") as tmp:
        manifest = Path(tmp) / "sources.txt"
        result = subprocess.run(
            [sys.executable, str(FIRMWARE_LINK), "--manifest", str(manifest)],
            cwd=ROOT, capture_output=True, text=True, errors="replace")
        if result.returncode != 0:
            lines = [line for line in
                     (result.stdout + result.stderr).splitlines() if line.strip()]
            raise RuntimeError("stategrid gcc link failed: "
                               + (lines[-1] if lines
                                  else f"exit {result.returncode}"))
        if not manifest.is_file():
            raise RuntimeError("stategrid gcc link wrote no source manifest")
        sources = [line for line in
                   manifest.read_text(encoding="utf-8").splitlines() if line.strip()]
    if not sources:
        raise RuntimeError("stategrid gcc link manifest is empty")
    return {os.path.normpath(source) for source in sources}


def linked_sources(spec):
    if spec[0] == "ewp-link":
        return ewp_link_sources()
    build_dir = ROOT / spec[1]
    if not (build_dir / "build.ninja").is_file():
        raise RuntimeError(f"{build_dir}: build.ninja missing; run the target build first")
    return ninja_sources(build_dir, spec[2])


def load_baseline(path):
    sources = {}
    non_firmware = {}
    if not path.exists():
        return sources, non_firmware
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        kind, rest = line.split(None, 1)
        try:
            if kind == "source":
                product, component, source, reason = rest.split(None, 3)
                sources[(product, component,
                         os.path.normpath(str(ROOT / source)))] = reason
            elif kind == "non_firmware":
                product, reason = rest.split(None, 1)
                non_firmware[product] = reason
            else:
                raise ValueError
        except ValueError:
            raise SystemExit(f"{path}: bad baseline line {raw!r}") from None
    return sources, non_firmware


def show(path):
    try:
        return str(path.relative_to(ROOT))
    except ValueError:
        return str(path)


def component_coverage(product, selected, index, linked, source_exceptions):
    """Return (errors, linked components, header-only components)."""
    errors = []
    linked_components = 0
    header_only = 0
    for name in selected:
        component = index.get(name)
        if component is None:
            errors.append(f"{product}: unknown component {name}")
            continue
        sources = product_manifest.component_sources(component)
        if not sources:
            header_only += 1
            continue
        hits = [source for source in sources
                if os.path.normpath(str(source)) in linked]
        missing = [source for source in sources
                   if os.path.normpath(str(source)) not in linked]
        if hits:
            linked_components += 1
        if missing:
            print(f"{product}: {name} {len(hits)}/{len(sources)} sources linked")
        for source in missing:
            key = (product, name, os.path.normpath(str(source)))
            if key in source_exceptions:
                continue
            errors.append(
                f"{product}: {name} source {show(source)} is not linked; "
                f"link it or add a source exception with a reason to {BASELINE.name}")
    return errors, linked_components, header_only


def non_firmware_errors(product_file, index):
    product = product_file.parent.name
    components, errors = product_manifest.closure(product_file, index)
    if errors:
        return errors
    manifest_sources = set()
    for name in components:
        for source in product_manifest.component_sources(index[name]):
            manifest_sources.add(os.path.normpath(str(source)))
    selected = product_manifest.parse_manifest(product_file).get("components", [])
    for name in selected:
        component = index.get(name)
        if component is None:
            errors.append(f"{product}: unknown component {name}")
            continue
        for source in product_manifest.component_sources(component):
            if os.path.normpath(str(source)) not in manifest_sources:
                errors.append(
                    f"{product}: {name} source {show(source)} is not in the "
                    f"product manifest source list")
    print(f"{product}: non-firmware, {len(components)} components, "
          f"{len(manifest_sources)} manifest sources, no link")
    return errors


def check():
    errors = []
    index = product_manifest.component_index()
    source_exceptions, non_firmware = load_baseline(BASELINE)
    evidence = {}
    products = {}

    for product_file in product_manifest.product_paths():
        product = product_file.parent.name
        products[product] = product_file
        if product not in FIRMWARE:
            if product in non_firmware:
                errors.extend(non_firmware_errors(product_file, index))
            else:
                errors.append(
                    f"{product}: no firmware link and no non_firmware reason "
                    f"in {BASELINE.name}")
            continue
        try:
            linked = linked_sources(FIRMWARE[product])
        except (OSError, RuntimeError) as error:
            errors.append(str(error))
            continue
        evidence[product] = linked
        selected = product_manifest.parse_manifest(product_file).get("components", [])
        product_errors, linked_count, header_only = component_coverage(
            product, selected, index, linked, source_exceptions)
        errors.extend(product_errors)
        print(f"{product}: {len(selected)} selected, {linked_count} with linked "
              f"sources, {header_only} header-only")

    for product in sorted(set(FIRMWARE) - set(products)):
        errors.append(f"{product}: firmware product.yaml is missing")

    for product in sorted(non_firmware):
        if product not in products:
            errors.append(
                f"{BASELINE.name}: non_firmware {product} has no product.yaml")
        elif product in FIRMWARE:
            errors.append(
                f"{BASELINE.name}: non_firmware {product} is a firmware product")

    for product, name, source in sorted(source_exceptions):
        key = (product, name, os.path.normpath(source))
        component = index.get(name)
        if product not in evidence or component is None:
            errors.append(f"{BASELINE.name}: {product} {name} names no firmware component")
            continue
        selected = product_manifest.parse_manifest(products[product]).get("components", [])
        if name not in selected:
            errors.append(f"{BASELINE.name}: {product} {name} is not selected; exception is stale")
            continue
        if key[2] not in {os.path.normpath(str(path))
                          for path in product_manifest.component_sources(component)}:
            errors.append(f"{BASELINE.name}: {product} {name} does not own "
                          f"{os.path.relpath(source, ROOT)}")
            continue
        if key[2] in evidence[product]:
            errors.append(f"{BASELINE.name}: {product} {os.path.relpath(source, ROOT)} "
                          f"is linked; exception is stale")
            continue

    if errors:
        for error in errors:
            print(error)
        return 1
    print(f"product link ok ({len(FIRMWARE)} firmware products, "
          f"{len(source_exceptions)} source exceptions, "
          f"{len(non_firmware)} non-firmware products)")
    return 0


def self_check():
    with tempfile.TemporaryDirectory(prefix="product-link-self-") as tmp:
        root = Path(tmp)
        linked = root / "linked.c"
        unlinked = root / "unlinked.c"
        linked.write_text("", encoding="utf-8")
        unlinked.write_text("", encoding="utf-8")
        index = {"demo.partial": {"name": "demo.partial", "paths": [str(root)]}}
        linked_set = {os.path.normpath(str(linked))}
        with redirect_stdout(io.StringIO()):
            errors, _, _ = component_coverage(
                "demo", ["demo.partial"], index, linked_set, {})
        if len(errors) != 1 or "unlinked.c" not in errors[0]:
            print("product link self-check failed: a partially linked component "
                  f"was not rejected on its unlinked source: {errors}")
            return 1
        exceptions = {
            ("demo", "demo.partial", os.path.normpath(str(unlinked))): "probe"}
        with redirect_stdout(io.StringIO()):
            errors, _, _ = component_coverage(
                "demo", ["demo.partial"], index, linked_set, exceptions)
        if errors:
            print("product link self-check failed: a recorded source exception "
                  f"was rejected: {errors}")
            return 1
        with redirect_stdout(io.StringIO()):
            errors, _, _ = component_coverage(
                "demo", ["demo.partial"], index,
                linked_set | {os.path.normpath(str(unlinked))}, {})
        if errors:
            print(f"product link self-check failed: fully linked sources were "
                  f"rejected: {errors}")
            return 1
    print("product link self-check ok: a partially linked component fails on its "
          "unlinked source; a recorded source exception passes")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.self_check:
        return self_check()
    if self_check() != 0:
        return 1
    return check()


if __name__ == "__main__":
    sys.exit(main())
