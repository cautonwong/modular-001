#!/usr/bin/env python3
"""Check the module-only tree: descriptors, DAG, ownership and coverage.

The module manifests and their `module.cmake` unit lists are the only
delivery boundary. This checker proves the properties the migration relies on:

- R0 descriptor schema: only the three literal statements, known layers, sources
  that exist, one declaration per unit. Metadata is strict for
  `hfp-module.yml` and lenient for an external `zephyr/module.yml`; a module
  root may carry only one.
- R1 floor: the 13 CORE_MODULES must be present; additional industry
  modules are discovered from modules/*/hfp-module.yml and
  modules/*/zephyr/module.yml without touching modules.py. The unit index must
  be non-empty.
- R2/R3 module DAG: no cycle, declared depends resolve to discovered modules,
  and domain-only modules may not depend on profiles/protocol/infra/platform/
  product modules.
- R4 `nd-core` never depends on `nd-profiles-*`.
- R5/R6 declared edges equal the unit edges: a cross-module unit use missing
  from `build.depends` and an edge no unit uses both fail.
- R7 source coverage: every tracked `.c/.h` is a unit source, an exclusion with
  a reason token, or a test owner.
- R8 registries: unknown module, missing path, or unknown reason token fails.
- R9 the rules that used to live in `check_components.py` (banned roots, the
  second FIFO struct, product selection closure) stay in `check_units.py`,
  which CI runs beside this checker.
- R10 retired manifest: no file named after the retired manifest exists
  anywhere and no `tools/` script names it. W6-03's exit condition was a
  one-off `rg`; this rule keeps it true, because the next reader would
  otherwise copy the dead artefact back in.

Unit include direction and the include ban stay in `check_units.py` because they
need the IAR include trail. This checker validates the declared graph.
"""

import argparse
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import affected
import modules

ROOT = Path(__file__).resolve().parents[2]


def unit_layer_errors(units) -> list:
    errors = []
    by_name = {unit["name"]: unit for unit in units}
    for unit in units:
        for dependency in unit["dependencies"]:
            target = by_name.get(dependency)
            if target is None:
                continue
            if target["layer"] in modules.FORBIDDEN.get(unit["layer"], set()):
                errors.append(
                    f"{unit['_file']}: {unit['layer']} unit {unit['name']} may "
                    f"not use {dependency} ({target['layer']})")
            if unit["module"] == "nd-core" and (target["module"] or "").startswith(
                    "nd-profiles-"):
                errors.append(
                    f"{unit['_file']}: nd-core unit {unit['name']} may not use "
                    f"{dependency} in {target['module']}")
    return errors


def floor_errors(root, units) -> list:
    errors = []
    found = sorted(modules.discover_modules(root))
    missing_core = sorted(set(modules.CORE_MODULES) - set(found))
    if missing_core:
        errors.append(
            f"modules: core floor missing required manifests {missing_core}; "
            f"expected at least {len(modules.CORE_MODULES)} core manifests, "
            f"found {found}")
    for name in modules.CORE_MODULES:
        descriptor = root / "modules" / name / "module.cmake"
        if not descriptor.is_file():
            errors.append(f"modules/{name}: module.cmake is missing")
    for manifest in sorted(root.glob("modules/*/hfp-module.yml")):
        descriptor = manifest.parent / "module.cmake"
        if not descriptor.is_file():
            errors.append(f"modules/{manifest.parent.name}: module.cmake is missing")
    if not units:
        errors.append("module unit index is empty")
    for product in sorted(root.glob("targets/*/*/product.toml")):
        descriptor = product.parent / "module.cmake"
        if not descriptor.is_file():
            errors.append(f"{product.parent.relative_to(root)}: module.cmake "
                          "is missing")
    return errors


def unit_errors(root=ROOT) -> list:
    """Run the unit/include boundary checker for a given tree."""
    import check_units
    return check_units.check(root)


def retired_manifest_errors(root) -> list:
    retired = "component" + ".yaml"
    skip = {".git", "build", ".local", "__pycache__", "node_modules",
            "backupfiles"}
    errors = []
    for base, dirs, files in os.walk(root):
        dirs[:] = sorted(name for name in dirs if name not in skip)
        relative_base = Path(base).relative_to(root)
        for name in sorted(files):
            path = Path(base) / name
            relative = (relative_base / name).as_posix()
            if name == retired:
                errors.append(f"{relative}: retired module manifest; a unit is "
                              "declared in modules/<module>/module.cmake")
                continue
            if not relative.startswith("tools/") or path.suffix not in (".py", ".sh"):
                continue
            try:
                text = path.read_text(encoding="utf-8")
            except (OSError, UnicodeDecodeError):
                continue
            if retired in text:
                errors.append(f"{relative}: still reads the retired module "
                              "manifest; a unit is declared in "
                              "modules/<module>/module.cmake")
    return errors


def check(root=ROOT):
    units, errors = modules.load(root)
    errors = list(errors)
    errors.extend(modules.module_errors(root))
    errors.extend(modules.zephyr_module_errors(root))
    errors.extend(modules.implied_module_errors(root))
    errors.extend(unit_layer_errors(units))
    errors.extend(floor_errors(root, units))
    errors.extend(modules.registry_errors(root))
    errors.extend(modules.coverage_errors(root))
    errors.extend(retired_manifest_errors(root))
    return errors


def _write(root, relative, text):
    path = root / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _tree(root):
    for name in modules.CORE_MODULES:
        depends = {"nd-proto-dl698": ["nd-core"],
                   "nd-profiles-stategrid": ["nd-proto-dl698"]}.get(name, [])
        lines = [f"name: {name}", "build:", f"  cmake: modules/{name}/module.cmake"]
        if name == "nd-core":
            lines.append("blobs: []")
        if depends:
            lines.append("  depends:")
            lines.extend(f"    - {dependency}" for dependency in depends)
        _write(root, f"modules/{name}/hfp-module.yml", "\n".join(lines) + "\n")
        _write(root, f"modules/{name}/module.cmake", "")
    _write(root, "modules/nd-core/module.cmake",
           "hfp_module_unit(core.one core)\n"
           "hfp_module_source(core.one components/one/a.c)\n")
    _write(root, "modules/nd-proto-dl698/module.cmake",
           "hfp_module_unit(proto.two protocol)\n"
           "hfp_module_source(proto.two components/two/b.c)\n"
           "hfp_module_uses(proto.two core.one)\n")
    _write(root, "modules/nd-profiles-stategrid/module.cmake",
           "hfp_module_unit(prof.three profiles)\n"
           "hfp_module_source(prof.three components/three/c.c)\n"
           "hfp_module_uses(prof.three proto.two)\n")
    for source in ("components/one/a.c", "components/two/b.c",
                   "components/three/c.c"):
        _write(root, source, "")
    _write(root, "targets/line/t/product.toml",
           'name = "demo_line_t"\nversion = "0.1.0"\nline = "line"\n'
           'target = "t"\n[platform]\nsoc = "demo/soc"\n'
           'runtimes = ["baremetal"]\n[selection]\ndomains = []\n'
           'profiles = ["prof.three"]\ncomponents = ["core.one", "proto.two"]\n'
           '[budgets.img]\nrom_bytes = 100\nram_bytes = 200\n'
           'stack_bytes = 10\nwcet_us = 2000\n')
    _write(root, "targets/line/t/module.cmake",
           "hfp_module_unit(target.t product)\n"
           "hfp_module_source(target.t targets/line/t/app.c)\n")
    _write(root, "targets/line/t/app.c", "")
    _write(root, "tools/module_excludes.txt",
           "nd-core|components/one/skip.c|host-only\n")
    _write(root, "components/one/skip.c", "")
    _write(root, "tools/module_exclude_reasons.txt",
           "host-only|Host runner only\n")
    _write(root, "tools/module_test_owners.txt",
           "nd-core|tests/unit/test_one.c\n")
    _write(root, "tests/unit/test_one.c", "")
    # Positive Zephyr inlet: the full standard schema plus keys HFP ignores.
    _write(root, "modules/nd-zephyr-ext/zephyr/module.yml",
           "name: nd-zephyr-ext\n"
           "build:\n"
           "  cmake: zephyr/CMakeLists.txt\n"
           "  kconfig: zephyr/Kconfig\n"
           "  cmake-ext: true\n"
           "  kconfig-ext: true\n"
           "  depends:\n"
           "    - nd-core\n"
           "  settings:\n"
           "    board_root: .\n"
           "blobs:\n"
           "  - path: lib/libext.a\n"
           "    sha256: 00\n"
           "    type: img\n"
           "    version: 1.0.0\n"
           "    license: Proprietary\n"
           "tests:\n"
           "  - test: ext\n"
           "twister:\n"
           "  - tag: ext\n"
           "description: ignored, HFP does not consume it\n")


def _synthetic_drive(root):
    _write(root, "modules/nd-domain-drive/hfp-module.yml",
           "name: nd-domain-drive\nbuild:\n"
           "  cmake: modules/nd-domain-drive/module.cmake\n")
    _write(root, "modules/nd-domain-drive/module.cmake",
           "hfp_module_unit(domain.drive domain)\n"
           "hfp_module_source(domain.drive domains/drive/foc.c)\n")
    _write(root, "domains/drive/foc.c", "")
    _write(root, "targets/drive/bldc_pump/product.toml",
           'name = "drive_bldc_pump"\nversion = "0.1.0"\nline = "drive"\n'
           'target = "bldc_pump"\n[platform]\nsoc = "demo/soc"\n'
           'runtimes = ["baremetal"]\n[selection]\ndomains = ["domain.drive"]\n'
           'profiles = []\ncomponents = []\n[budgets.bldc_pump]\n'
           'rom_bytes = 1024\nram_bytes = 1024\nstack_bytes = 256\n'
           'wcet_us = 2000\n')
    _write(root, "targets/drive/bldc_pump/module.cmake",
           "hfp_module_unit(target.drive.bldc_pump product)\n"
           "hfp_module_source(target.drive.bldc_pump "
           "targets/drive/bldc_pump/app/main.c)\n")
    _write(root, "targets/drive/bldc_pump/app/main.c", "")


def self_check():
    import tempfile

    def errors_after(mutation):
        with tempfile.TemporaryDirectory(prefix="modules-self-") as tmp:
            root = Path(tmp)
            _tree(root)
            mutation(root)
            return "\n".join(check(root))

    baseline = errors_after(lambda root: None)
    if baseline:
        print(f"modules self-check failed: clean tree rejected:\n{baseline}")
        return False

    # Zero-center-change synthetic industry: a new module and product are
    # discovered from disk without editing tools/lib/modules.py.
    with tempfile.TemporaryDirectory(prefix="modules-synth-") as tmp:
        root = Path(tmp)
        _tree(root)
        _synthetic_drive(root)
        errors = modules.module_errors(root)
        if errors:
            print("modules self-check failed: synthetic industry module "
                  f"rejected: {errors}")
            return False
        uerrors = unit_errors(root)
        if uerrors:
            print("modules self-check failed: synthetic industry units "
                  f"rejected: {uerrors}")
            return False
        full_errors = check(root)
        if full_errors:
            print("modules self-check failed: synthetic industry full check "
                  f"rejected: {full_errors}")
            return False
        plan = affected.compute_plan(
            root, changed_files=["domains/drive/foc.c"]).to_dict()
        if (plan["mode"] != "affected"
                or plan["affected_targets"] != ["drive/bldc_pump"]):
            print("modules self-check failed: synthetic affected plan "
                  f"did not hit bldc_pump: {plan}")
            return False

    with tempfile.TemporaryDirectory(prefix="modules-self-") as tmp:
        root = Path(tmp)
        _tree(root)
        inlet = modules.zephyr_manifests(root)[0]
        if inlet["name"] != "nd-zephyr-ext" or inlet["depends"] != ["nd-core"]:
            print("modules self-check failed: Zephyr descriptor did not feed "
                  f"the graph: name={inlet['name']!r} "
                  f"depends={inlet['depends']!r}")
            return False

    cases = {
        "module cycle": lambda root: _write(
            root, "modules/nd-core/hfp-module.yml",
            "name: nd-core\nbuild:\n  cmake: modules/nd-core/module.cmake\n"
            "  depends:\n    - nd-profiles-stategrid\n"),
        "may not use prof.three": lambda root: _write(
            root, "modules/nd-proto-dl698/module.cmake",
            "hfp_module_unit(proto.two protocol)\n"
            "hfp_module_source(proto.two components/two/b.c)\n"
            "hfp_module_uses(proto.two core.one)\n"
            "hfp_module_uses(proto.two prof.three)\n"),
        "nd-core unit core.one may not use prof.three": lambda root: _write(
            root, "modules/nd-core/module.cmake",
            "hfp_module_unit(core.one core)\n"
            "hfp_module_source(core.one components/one/a.c)\n"
            "hfp_module_uses(core.one prof.three)\n"),
        "build.depends does not declare it": lambda root: _write(
            root, "modules/nd-proto-dl698/hfp-module.yml",
            "name: nd-proto-dl698\nbuild:\n  cmake: modules/nd-proto-dl698/module.cmake\n"),
        "declared but no unit edge uses it": lambda root: _write(
            root, "modules/nd-core/hfp-module.yml",
            "name: nd-core\nbuild:\n  cmake: modules/nd-core/module.cmake\n"
            "  depends:\n    - nd-third-party\n"),
        "core floor missing": lambda root: (
            root / "modules/nd-algo-ai-bin/hfp-module.yml").unlink(),
        "unknown dependency": lambda root: (
            _write(root, "modules/nd-domain-drive/hfp-module.yml",
                   "name: nd-domain-drive\nbuild:\n"
                   "  cmake: modules/nd-domain-drive/module.cmake\n"
                   "  depends:\n    - nd-missing-dependency\n"),
            _write(root, "modules/nd-domain-drive/module.cmake", "")),
        "domain-only module": lambda root: (
            _write(root, "modules/nd-domain-drive/hfp-module.yml",
                   "name: nd-domain-drive\nbuild:\n"
                   "  cmake: modules/nd-domain-drive/module.cmake\n"
                   "  depends:\n    - nd-profiles-stategrid\n"
                   "    - nd-hal-st\n"),
            _write(root, "modules/nd-domain-drive/module.cmake",
                   "hfp_module_unit(domain.drive domain)\n"
                   "hfp_module_source(domain.drive domains/drive/foc.c)\n"),
            _write(root, "domains/drive/foc.c", "")),
        "infra/platform-only module": lambda root: (
            _write(root, "modules/nd-hal-gd32/hfp-module.yml",
                   "name: nd-hal-gd32\nbuild:\n"
                   "  cmake: modules/nd-hal-gd32/module.cmake\n"
                   "  depends:\n    - nd-core\n"),
            _write(root, "modules/nd-hal-gd32/module.cmake",
                   "hfp_module_unit(platform.hal_gd32 infra)\n"
                   "hfp_module_source(platform.hal_gd32 "
                   "infra/soc/gd32/hal.c)\n"),
            _write(root, "infra/soc/gd32/hal.c", "")),
        "not owned by any unit": lambda root: _write(
            root, "components/stray/x.c", ""),
        "unknown descriptor statement": lambda root: _write(
            root, "modules/nd-core/module.cmake",
            "hfp_module_unit(core.one core)\n"
            "hfp_module_source(core.one components/one/a.c)\n"
            "set(SOURCES a.c)\n"),
        "unknown reason token": lambda root: _write(
            root, "tools/module_excludes.txt",
            "nd-core|components/one/skip.c|made-up\n"),
        "unit index is empty": lambda root: (
            _write(root, "modules/nd-core/module.cmake", ""),
            _write(root, "modules/nd-proto-dl698/module.cmake", ""),
            _write(root, "modules/nd-profiles-stategrid/module.cmake", ""),
            _write(root, "targets/line/t/module.cmake", "")),
        # Strict HFP side: the stable codes for schema drift stay enforced.
        "HFP-DESC-KEY": lambda root: _write(
            root, "modules/nd-core/hfp-module.yml",
            "name: nd-core\nbuild:\n  cmake: modules/nd-core/module.cmake\n"
            "abi: x\n"),
        "HFP-DESC-BUILD": lambda root: _write(
            root, "modules/nd-core/hfp-module.yml",
            "name: nd-core\nbuild:\n  cmake: modules/nd-core/module.cmake\n"
            "  owner: x\n"),
        "HFP-DESC-CMAKE": lambda root: _write(
            root, "modules/nd-core/hfp-module.yml",
            "name: nd-core\nbuild:\n  kconfig: Kconfig\n"),
        "HFP-DESC-BLOB": lambda root: _write(
            root, "modules/nd-core/hfp-module.yml",
            "name: nd-core\nbuild:\n  cmake: modules/nd-core/module.cmake\n"
            "blobs:\n  - path: lib/x.a\n    url: https://example\n"),
        # Lenient Zephyr inlet: HFP keys are rejected, malformed build is not
        # ignored, and a module root with both descriptors is a conflict.
        "ZEPHYR-DESC-HFP-KEY": lambda root: _write(
            root, "modules/nd-zephyr-ext/zephyr/module.yml",
            "name: nd-zephyr-ext\nhfp:\n  depends:\n    - nd-core\n"
            "build:\n  cmake: zephyr/CMakeLists.txt\n"),
        "ZEPHYR-DESC-BUILD": lambda root: _write(
            root, "modules/nd-zephyr-ext/zephyr/module.yml",
            "name: nd-zephyr-ext\nbuild: zephyr/CMakeLists.txt\n"),
        "HFP-DESC-CONFLICT": lambda root: _write(
            root, "modules/nd-zephyr-ext/hfp-module.yml",
            "name: nd-zephyr-ext\nbuild:\n"
            "  cmake: modules/nd-zephyr-ext/module.cmake\n"),
        # R10: a unit is declared in module.cmake; the retired manifest must
        # not come back through a new script or a stray file.
        "still reads the retired module manifest": lambda root: _write(
            root, "tools/inlet.py",
            "MANIFEST = 'component" + ".yaml'\n"),
        "retired module manifest": lambda root: _write(
            root, "modules/nd-core/component" + ".yaml", "name: x\n"),
        # W6-D1: a 0-unit descriptor must still report its parse errors.
        "modules/nd-algo-ai-bin/module.cmake:1: unknown descriptor statement":
            lambda root: _write(
                root, "modules/nd-algo-ai-bin/module.cmake",
                "set(EVIL_CMAKE_CODE foo)\n"),
        # W6-D2: a path cannot be both a unit source and a test-owner exemption.
        "owned by unit core.one and exempted": lambda root: _write(
            root, "tools/module_test_owners.txt",
            "nd-core|tests/unit/test_one.c\n"
            "nd-core|components/one/a.c\n"),
        # W6-D5: a scalar build is a shape error, not a silently empty map.
        "build must be a mapping": lambda root: _write(
            root, "modules/nd-core/hfp-module.yml",
            "name: nd-core\nbuild: junk\n"),
    }
    for fragment, mutation in cases.items():
        text = errors_after(mutation)
        if fragment not in text:
            print(f"modules self-check failed: {fragment!r} not reported; got "
                  f"{text!r}")
            return False
    # W6-R2-3: quoted scalars are not empty mappings or lists, a flow empty
    # depends list cannot be continued as a block, an empty blob path is a
    # blob error, and the owned/excludes/tests registries are disjoint.
    for fragment, mutation in [
        ("build must be a mapping", lambda root: _write(
            root, "modules/nd-core/hfp-module.yml",
            "name: nd-core\nbuild: \"\"\n")),
        ("blobs must be a list of standard entries", lambda root: _write(
            root, "modules/nd-core/hfp-module.yml",
            "name: nd-core\nbuild:\n  cmake: modules/nd-core/module.cmake\n"
            "blobs: \"[]\"\n")),
        ("list item outside build.depends", lambda root: _write(
            root, "modules/nd-core/hfp-module.yml",
            "name: nd-core\nbuild:\n  cmake: modules/nd-core/module.cmake\n"
            "  depends: []\n    - nd-third-party\n")),
        ("blob path must not be empty", lambda root: _write(
            root, "modules/nd-core/hfp-module.yml",
            "name: nd-core\nbuild:\n  cmake: modules/nd-core/module.cmake\n"
            "blobs:\n  - path:\n")),
        ("owned by unit core.one and also excluded", lambda root: _write(
            root, "tools/module_excludes.txt",
            "nd-core|components/one/skip.c|host-only\n"
            "nd-core|components/one/a.c|host-only\n")),
        ("the three registries must be disjoint", lambda root: _write(
            root, "tools/module_test_owners.txt",
            "nd-core|tests/unit/test_one.c\n"
            "nd-core|components/one/skip.c\n")),
    ]:
        text = errors_after(mutation)
        if fragment not in text:
            print(f"modules self-check failed: {fragment!r} not reported; got "
                  f"{text!r}")
            return False
    print("modules self-check ok: clean tree, 13-core floor, synthetic "
          "nd-domain-drive + bldc_pump zero-center-change discovery, empty index, "
          "cycle, unknown dependency, domain-only/infra-only reverse dependency, module and "
          "unit layer, nd-core -> profiles, used-but-undeclared, "
          "declared-but-unused, coverage orphan, unknown statement and unknown "
          "reason token all behave; strict HFP codes for unknown key, unknown "
          "build key, missing build.cmake and blob drift fire; a full Zephyr "
          "descriptor is accepted, while HFP keys in it, a malformed build block "
          "and a both-descriptor module root fail; a stray or newly referenced "
          "retired module manifest fails",
          file=sys.stderr)
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if not self_check():
        return 1
    if args.self_check:
        return 0
    errors = check()
    for error in errors:
        print(error)
    if not errors:
        print(f"modules ok ({len(modules.index())} units, "
              f"{len(modules.discover_modules())} modules)")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
