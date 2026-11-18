#!/usr/bin/env python3
"""Prove every firmware product links a source for each selected component.

A component selected in a product.yaml must reach that product's firmware
link: at least one of its .c sources, after the manifest exclude and tests/
rules, is a link input. Header-only components pass. A component that is
used through headers only, whose sources are test-only, or that enters only
through the manifest closure is an explicit exception in
tools/product_link_baseline.txt, one line per product and component, with a
reason. A source that is linked only in other builds is a source-level
exception, so a partial selection stays visible instead of disappearing.

The linked set comes from the build artifact, not from the manifest: the IAR
.ewp for the stategrid firmware, and the ELF link statement in the generated
build.ninja for the CMake IDIS targets. A missing build, a link object that
has no compile rule, and a stale exception all fail.
"""
from __future__ import annotations

import os
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import legacy_baseline
import product_manifest

ROOT = product_manifest.ROOT
BASELINE = ROOT / "tools/product_link_baseline.txt"

# product -> ("ewp", project) or ("ninja", build dir, elf).
FIRMWARE = {
    "meter_electricity_single_phase_cn":
        ("ewp", "targets/stategrid_meter/iar for arm/VG_DTZY.ewp"),
    "meter_electricity_single_phase_idis":
        ("ninja", "build/ci-idis_ip_meter", "idis.elf"),
    "meter_electricity_single_phase_idis_freertos":
        ("ninja", "build/ci-idis_ip_meter_freertos", "idis_freertos.elf"),
}
NON_FIRMWARE = {"comm_plc", "comm_rf", "meter_gas", "meter_water"}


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


def ewp_sources(project):
    tree = ET.parse(project)
    return {os.path.normpath(source) for source in legacy_baseline.collect_sources(tree)}


def linked_sources(spec):
    if spec[0] == "ewp":
        return ewp_sources(ROOT / spec[1])
    build_dir = ROOT / spec[1]
    if not (build_dir / "build.ninja").is_file():
        raise RuntimeError(f"{build_dir}: build.ninja missing; run the target build first")
    return ninja_sources(build_dir, spec[2])


def load_baseline(path):
    components = {}
    sources = {}
    if not path.exists():
        return components, sources
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        kind, rest = line.split(None, 1)
        try:
            if kind == "component":
                product, component, reason = rest.split(None, 2)
                components[(product, component)] = reason
            elif kind == "source":
                product, component, source, reason = rest.split(None, 3)
                sources[(product, component,
                         os.path.normpath(str(ROOT / source)))] = reason
            else:
                raise ValueError
        except ValueError:
            raise SystemExit(f"{path}: bad baseline line {raw!r}") from None
    return components, sources


def check():
    errors = []
    index = product_manifest.component_index()
    exceptions, source_exceptions = load_baseline(BASELINE)
    used_components = set()
    evidence = {}
    products = {}

    for product_file in product_manifest.product_paths():
        product = product_file.parent.name
        products[product] = product_file
        if product not in FIRMWARE:
            if product not in NON_FIRMWARE:
                errors.append(
                    f"{product}: no firmware link evidence; add it to FIRMWARE "
                    f"or NON_FIRMWARE in {Path(__file__).name}")
            continue
        try:
            linked = linked_sources(FIRMWARE[product])
        except (OSError, RuntimeError) as error:
            errors.append(str(error))
            continue
        evidence[product] = linked
        selected = product_manifest.parse_manifest(product_file).get("components", [])
        linked_count = 0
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
            if not hits:
                if (product, name) in exceptions:
                    used_components.add((product, name))
                else:
                    errors.append(
                        f"{product}: {name} selected but no .c is linked; "
                        f"link one or add an exception to {BASELINE.name}")
                continue
            linked_count += 1
            if len(hits) < len(sources):
                print(f"{product}: {name} {len(hits)}/{len(sources)} sources linked")
        print(f"{product}: {len(selected)} selected, {linked_count} with linked "
              f"sources, {header_only} header-only")

    for product in sorted(set(FIRMWARE) - set(products)):
        errors.append(f"{product}: firmware product.yaml is missing")

    for product, name in sorted(exceptions):
        if (product, name) not in used_components:
            errors.append(
                f"{BASELINE.name}: {product} {name} exception is stale; "
                f"the component links a source or is not selected")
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
    print(f"product link ok ({len(FIRMWARE)} products, "
          f"{len(exceptions)} component exceptions, "
          f"{len(source_exceptions)} source exceptions)")
    return 0


if __name__ == "__main__":
    sys.exit(check())
