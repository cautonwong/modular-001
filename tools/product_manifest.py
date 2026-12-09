#!/usr/bin/env python3
"""Resolve a target's product.toml into the component dependency closure.

One TOML recipe per firmware target lives at
`targets/<line>/<target>/product.toml`. It selects domains, components and
profiles, names the SoC/runtimes, and declares the hard budgets. The output is
a deterministic CMake source list grouped by plane; there is no per-product
source narrowing escape hatch, so a component contributes every source it
owns or it is split.

The ROM/RAM budget numbers are cross-checked against tools/elf_budgets.toml so
the recipe and the measured ELF gate cannot drift.
"""

from __future__ import annotations

import argparse
import json
import os
import re
from pathlib import Path
import sys
import tempfile

try:
    import tomllib
except ModuleNotFoundError:  # Python 3.10
    import tomli as tomllib

sys.path.insert(0, str(Path(__file__).resolve().parent / "checks"))
from check_components import ROOT as ROOT_TEXT, discover

ROOT = Path(ROOT_TEXT)
CYCLE_ALLOWLIST = ROOT / "tools/component_cycles.txt"
ELF_BUDGETS = ROOT / "tools/elf_budgets.toml"
TOP_KEYS = {"name", "version", "line", "target", "platform", "selection",
            "modules", "budgets", "notes"}
SELECTION_KEYS = {"domains", "components", "profiles", "order"}
PLATFORM_KEYS = {"soc", "runtimes", "transports", "phases"}
BUDGET_KEYS = {"rom_bytes", "ram_bytes", "stack_bytes", "wcet_us"}
# Profile M static module slots: product.toml is the only place a product
# reserves module space; the build turns these into compile definitions.
MODULE_KEYS = {"max_modules", "slot_flash_base", "slot_flash_bytes",
               "slot_ram_base", "slot_ram_bytes", "mpu_align_bytes"}
RUNTIMES = {"baremetal", "freertos"}
TRANSPORTS = {"poll", "irq"}
# Platform components are compiled by the target build from the declared SoC
# path and the vendor tree; they do not contribute to the component source
# lists.
IGNORED_PREFIXES = ("soc.", "third_party.", "infra.soc", "infra.rtos.")


class ProductError(Exception):
    pass


def load_toml(path: Path) -> dict:
    try:
        with open(path, "rb") as handle:
            return tomllib.load(handle)
    except tomllib.TOMLDecodeError as error:
        raise ProductError(f"{path}: {error}") from error


def load_product(path: Path) -> dict:
    data = load_toml(path)
    unknown = set(data) - TOP_KEYS
    if unknown:
        raise ProductError(f"{path}: unknown key(s) {sorted(unknown)}; "
                           "a product cannot narrow or extend the schema")
    for key in ("name", "version", "line", "target"):
        if not isinstance(data.get(key), str) or not data[key]:
            raise ProductError(f"{path}: {key} must be a non-empty string")
    platform = data.get("platform")
    if not isinstance(platform, dict):
        raise ProductError(f"{path}: [platform] is required")
    unknown = set(platform) - PLATFORM_KEYS
    if unknown:
        raise ProductError(f"{path}: unknown platform key(s) {sorted(unknown)}")
    if not isinstance(platform.get("soc"), str) or not platform["soc"]:
        raise ProductError(f"{path}: platform.soc is required")
    runtimes = platform.get("runtimes")
    if (not isinstance(runtimes, list) or not runtimes
            or any(item not in RUNTIMES for item in runtimes)):
        raise ProductError(f"{path}: platform.runtimes must list "
                           f"{sorted(RUNTIMES)}")
    transports = platform.get("transports", [])
    if (not isinstance(transports, list)
            or any(item not in TRANSPORTS for item in transports)):
        raise ProductError(f"{path}: platform.transports must list "
                           f"{sorted(TRANSPORTS)}")
    if "phases" in platform and (not isinstance(platform["phases"], int)
                                 or platform["phases"] < 1):
        raise ProductError(f"{path}: platform.phases must be a positive int")

    selection = data.get("selection")
    if not isinstance(selection, dict):
        raise ProductError(f"{path}: [selection] is required")
    unknown = set(selection) - SELECTION_KEYS
    if unknown:
        raise ProductError(f"{path}: unknown selection key(s) {sorted(unknown)}")
    selected = []
    for key in ("domains", "profiles", "components"):
        value = selection.get(key, [])
        if not isinstance(value, list) or any(
                not isinstance(item, str) or not item for item in value):
            raise ProductError(f"{path}: selection.{key} must be a string list")
        selected.extend(value)
    if not selected:
        raise ProductError(f"{path}: selection is empty")
    if len(selected) != len(set(selected)):
        raise ProductError(f"{path}: duplicate selected component")
    order = selection.get("order", [])
    if order:
        if (not isinstance(order, list)
                or any(not isinstance(item, str) for item in order)):
            raise ProductError(f"{path}: selection.order must be a string list")
        if len(order) != len(set(order)) or set(order) != set(selected):
            raise ProductError(f"{path}: selection.order must list every "
                               "selected component exactly once")

    budgets = data.get("budgets")
    if not isinstance(budgets, dict) or not budgets:
        raise ProductError(f"{path}: [budgets] needs at least one image")
    for image, budget in budgets.items():
        if not isinstance(budget, dict) or set(budget) != BUDGET_KEYS:
            raise ProductError(
                f"{path}: budget {image!r} must declare exactly "
                f"{sorted(BUDGET_KEYS)}")
        for field, value in budget.items():
            if not isinstance(value, int) or value <= 0:
                raise ProductError(
                    f"{path}: budget {image}.{field} must be a positive int")

    modules = data.get("modules")
    if modules is not None:
        if not isinstance(modules, dict) or set(modules) != MODULE_KEYS:
            raise ProductError(
                f"{path}: [modules] must declare exactly {sorted(MODULE_KEYS)}")
        for field, value in modules.items():
            if not isinstance(value, int) or value <= 0:
                raise ProductError(
                    f"{path}: modules.{field} must be a positive int")
        if modules["max_modules"] > 32:
            raise ProductError(
                f"{path}: modules.max_modules must fit the 32-bit active_mask")
        align = modules["mpu_align_bytes"]
        if align & (align - 1):
            raise ProductError(
                f"{path}: modules.mpu_align_bytes must be a power of two")
        for field in ("slot_flash_base", "slot_ram_base"):
            if modules[field] % align:
                raise ProductError(
                    f"{path}: modules.{field} must be MPU-aligned")
        if (modules["slot_flash_base"]
                + modules["max_modules"] * modules["slot_flash_bytes"]
                > 0x100000000):
            raise ProductError(f"{path}: modules flash span overflows 32 bits")
        if (modules["slot_ram_base"]
                + modules["max_modules"] * modules["slot_ram_bytes"]
                > 0x100000000):
            raise ProductError(f"{path}: modules RAM span overflows 32 bits")
    return data


def product_paths(root: Path = ROOT) -> list[Path]:
    return sorted(root.glob("targets/*/*/product.toml"))


def component_index() -> dict:
    return {component["name"]: component for component in discover(str(ROOT))}


def cycle_allowlist() -> set:
    allowed = set()
    path = ROOT / "tools/component_cycles.txt"
    if not path.exists():
        return allowed
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        parts = line.split()
        if len(parts) != 2:
            raise SystemExit(f"{path}: bad cycle line {line!r}")
        allowed.add(tuple(sorted(parts)))
    return allowed


def find_product(name_or_path: str, root: Path = ROOT) -> Path:
    given = Path(name_or_path)
    if given.suffix == ".toml" and given.is_file():
        return given
    candidate = root / name_or_path
    if candidate.suffix != ".toml" and candidate.is_dir():
        candidate = candidate / "product.toml"
    if candidate.is_file():
        return candidate
    for path in product_paths(root):
        data = load_toml(path)
        if name_or_path in (data.get("name"), data.get("target")):
            return path
    raise ProductError(f"unknown product or target: {name_or_path}")


def closure(product_file: Path, index: dict) -> tuple[list[str], list[str]]:
    data = load_product(product_file)
    selection = data["selection"]
    selected = selection.get("order")
    if not selected:
        selected = []
        for key in ("domains", "profiles", "components"):
            selected.extend(selection.get(key, []))
    errors: list[str] = []
    ordered: list[str] = []
    seen: set = set()
    visiting: set = set()
    allowed = cycle_allowlist()

    def visit(name, parent=None):
        if name in seen:
            return
        if name not in index:
            errors.append(f"{product_file.relative_to(ROOT)}: unknown "
                          f"component {name}")
            return
        if name in visiting:
            if parent is not None and tuple(sorted((parent, name))) in allowed:
                return
            errors.append(
                f"{product_file.relative_to(ROOT)}: dependency cycle at {name}")
            return
        visiting.add(name)
        for dependency in index[name].get("dependencies", []):
            visit(dependency, name)
        visiting.discard(name)
        seen.add(name)
        ordered.append(name)

    for name in selected:
        visit(name)
    return ordered, errors


def component_sources(component, index=None) -> list[Path]:
    """Sources a component owns; a nested component owns its own subtree."""
    paths = []
    excludes = [ROOT / path for path in component.get("exclude", [])]
    owned_roots = []
    if index is not None:
        owned_roots = sorted(
            ((ROOT / owned, entry.get("name"))
             for entry in index.values()
             for owned in entry.get("paths", [])),
            key=lambda item: len(str(item[0])), reverse=True)
    for owned in component.get("paths", []):
        root = ROOT / owned
        if root.is_file():
            if root.suffix == ".c" and root not in excludes:
                paths.append(root)
            continue
        if not root.is_dir():
            continue
        for source in sorted(root.rglob("*.c")):
            if any(source == ex or ex in source.parents for ex in excludes):
                continue
            if "tests" in source.parts:
                continue
            owner_name = None
            for owner, name in owned_roots:
                if source == owner or owner in source.parents:
                    owner_name = name
                    break
            if owner_name is not None and owner_name != component.get("name"):
                continue
            paths.append(source)
    return paths


def category(name: str) -> str:
    if name.startswith("domain."):
        return "domain"
    if name.startswith("profiles."):
        return "profiles"
    if name.startswith("protocol."):
        return "protocol"
    if name.startswith("services."):
        return "services"
    if name.startswith("storage."):
        return "storage"
    if name.startswith("security."):
        return "security"
    if name.startswith("ipc."):
        return "ipc"
    if name.startswith("ai."):
        return "ai"
    if name.startswith("core."):
        return "core"
    if name == "mod_abi":
        return "mod_abi"
    if name.startswith("driver."):
        return "driver"
    if name.startswith("target.") or name.startswith("platform."):
        return "target"
    if name.startswith(IGNORED_PREFIXES):
        return "platform"
    raise ProductError(f"{name}: component has no source category")


def product_sources(product_file: Path, index: dict):
    """Resolve a product into ([(component, [source])], errors)."""
    components, errors = closure(product_file, index)
    groups = []
    for name in components:
        component = index.get(name)
        if component is None:
            continue
        groups.append((name, component_sources(component, index)))
    return groups, errors


def elf_budget_table() -> dict:
    path = ROOT / "tools/elf_budgets.toml"
    if not path.is_file():
        return {}
    data = load_toml(path)
    return {entry["name"]: entry for entry in data.get("target", [])}


HARNESS_ROOTS = ("tests", "formal")
SOURCE_ROOTS = ("domains", "components", "infra")


def harness_text(root: Path) -> str:
    """Every text file a test or formal harness may use to name a source."""
    chunks = []
    for base in HARNESS_ROOTS:
        paths = sorted((root / base).rglob("*")) if (root / base).is_dir() else []
        for path in paths:
            if path.is_file() and path.stat().st_size <= 2 * 1024 * 1024:
                chunks.append(path.read_text(encoding="utf-8",
                                             errors="replace"))
    for tests_dir in sorted(root.glob("targets/*/*/tests")):
        for path in sorted(tests_dir.rglob("*")):
            if path.is_file() and path.stat().st_size <= 2 * 1024 * 1024:
                chunks.append(path.read_text(encoding="utf-8",
                                             errors="replace"))
    return "\n".join(chunks)


def reachability_report(as_json: bool = False) -> int:
    """Report components no product selects and sources nothing compiles.

    Read-only: the audit proves what a deletion leaves behind. A source is
    harness-compiled when a file under tests/, formal/ or a target's tests/
    names its repo-relative path (direct source list or an #include of the
    .c). Vendor trees are not owned sources.
    """
    index = component_index()
    selected_components: set = set()
    selected_sources: set = set()
    errors: list[str] = []
    for product_file in product_paths():
        components, product_errors = closure(product_file, index)
        errors.extend(product_errors)
        selected_components.update(components)
        for name in components:
            component = index.get(name)
            if component is not None:
                for source in component_sources(component, index):
                    selected_sources.add(source.relative_to(ROOT).as_posix())
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1

    manifests = sorted(((entry.get("_file"), name)
                        for name, entry in index.items()), key=lambda row: row[1])
    unselected = [(name, Path(path).relative_to(ROOT).as_posix())
                  for path, name in manifests if name not in selected_components]

    owned = []
    for base in SOURCE_ROOTS:
        for source in sorted((ROOT / base).rglob("*.c")):
            parts = source.relative_to(ROOT).parts
            if "tests" in parts or "third_party" in parts or "vendor" in parts:
                continue
            owned.append(source.relative_to(ROOT).as_posix())
    harness = harness_text(ROOT)
    glob_dirs = set(re.findall(r"\$\{BLADE_ROOT\}/([^\"\s]+?)/\*", harness))

    def harness_compiled(rel: str) -> bool:
        return rel in harness or any(rel.startswith(dir_ + "/")
                                     for dir_ in glob_dirs)

    selected_owned = [rel for rel in owned if rel in selected_sources]
    harness_only = [rel for rel in owned
                    if rel not in selected_sources and harness_compiled(rel)]
    unreachable = [rel for rel in owned
                   if rel not in selected_sources and not harness_compiled(rel)]

    report = {
        "components": {
            "total": len(manifests),
            "selected": len(selected_components),
            "unselected": [{"name": name, "manifest": path}
                           for name, path in unselected],
        },
        "sources": {
            "owned": len(owned),
            "selected": len(selected_owned),
            "harness_only": harness_only,
            "unreachable": unreachable,
        },
    }
    if as_json:
        print(json.dumps(report, indent=2, sort_keys=True))
        return 0
    print(f"component manifests: {report['components']['total']} "
          f"({report['components']['selected']} selected by >= 1 product.toml, "
          f"{len(unselected)} unselected)")
    for name, manifest in unselected:
        print(f"  unselected component {name}: {manifest}")
    print(f"owned sources: {len(owned)} .c under domains/, components/, infra/")
    print(f"  selected by a product: {len(selected_owned)}")
    print(f"  harness-only: {len(harness_only)}")
    print(f"  unreachable: {len(unreachable)}")
    for rel in harness_only:
        print(f"  harness-only source {rel}")
    for rel in unreachable:
        print(f"  unreachable source {rel}")
    return 0


def check_product(path: Path, index: dict) -> list[str]:
    errors: list[str] = []
    try:
        data = load_product(path)
    except ProductError as error:
        return [str(error)]
    relative = path.relative_to(ROOT).as_posix()
    expected_parent = ROOT / "targets" / data["line"]
    if path.parent.parent != expected_parent:
        errors.append(f"{relative}: line {data['line']!r} does not match the "
                      f"directory {path.parent.parent.relative_to(ROOT)}")
    if path.parent.name != data["target"]:
        errors.append(f"{relative}: target {data['target']!r} does not match "
                      f"directory {path.parent.name!r}")
    soc_path = ROOT / "infra" / "soc" / data["platform"]["soc"]
    if not soc_path.is_dir():
        errors.append(f"{relative}: SoC directory {soc_path.relative_to(ROOT)} "
                      "does not exist")
    soc_component = "soc." + data["platform"]["soc"].replace("/", "_")
    if soc_component not in data["selection"].get("components", []):
        errors.append(f"{relative}: selection must include {soc_component}")

    groups, closure_errors = product_sources(path, index)
    errors.extend(closure_errors)
    selected = {name for name, _ in groups}
    for name in data["selection"].get("domains", []):
        if not name.startswith("domain."):
            errors.append(f"{relative}: {name} is not a domain component")
    for name in data["selection"].get("profiles", []):
        if not name.startswith("profiles."):
            errors.append(f"{relative}: {name} is not a profile component")
    for name, _ in groups:
        if name.startswith("domain.") and name not in data["selection"]["domains"]:
            errors.append(f"{relative}: domain dependency {name} must be "
                          "listed under selection.domains")
    del selected

    budgets = elf_budget_table()
    for image, budget in data["budgets"].items():
        entry = budgets.get(image)
        if entry is None:
            errors.append(f"{relative}: budget image {image!r} is not in "
                          "tools/elf_budgets.toml")
            continue
        rom = entry["rom_limit"] + entry.get("rom_tolerance", 0)
        if budget["rom_bytes"] != rom:
            errors.append(f"{relative}: {image} rom_bytes {budget['rom_bytes']} "
                          f"!= elf budget {rom}")
        if budget["ram_bytes"] != entry["ram_bytes"]:
            errors.append(f"{relative}: {image} ram_bytes {budget['ram_bytes']} "
                          f"!= elf budget {entry['ram_bytes']}")
    return errors


def render_cmake(product_file: Path, index: dict) -> str:
    data = load_product(product_file)
    groups, errors = product_sources(product_file, index)
    if errors:
        raise SystemExit("\n".join(errors))
    lines = [
        f'set(PRODUCT_NAME "{data["name"]}")',
        f'set(PRODUCT_LINE "{data["line"]}")',
        f'set(PRODUCT_TARGET "{data["target"]}")',
        f'set(PRODUCT_SOC "infra/soc/{data["platform"]["soc"]}")',
        "set(PRODUCT_RUNTIMES " + " ".join(
            data["platform"]["runtimes"]) + ")",
        "set(PRODUCT_TRANSPORTS " + " ".join(
            data["platform"].get("transports", [])) + ")",
        f'set(PRODUCT_PHASES {data["platform"].get("phases", 1)})',
    ]
    for field, value in sorted(data.get("modules", {}).items()):
        lines.append(f"set(PRODUCT_MODULES_{field.upper()} {value})")
    lines.append("set(PRODUCT_COMPONENTS")
    lines.extend(f'    "{name}"' for name, _ in groups)
    lines.append(")")
    # Per-component lists in closure order. The target build creates one
    # hfp_domains_* / hfp_comp_* / hfp_infra_* library per entry and links
    # them in this order, so the translation-unit order stays deterministic.
    lines.append("set(PRODUCT_COMPONENT_ORDER")
    lines.extend(f'    "{name}"' for name, _ in groups if category(name) != "platform")
    lines.append(")")
    for name, sources in groups:
        if category(name) == "platform":
            continue
        variable = "PRODUCT_COMPONENT_" + name.replace(".", "_").replace("-", "_")
        lines.append(f"set({variable}_SOURCES")
        lines.extend(f'    "{source.relative_to(ROOT).as_posix()}"'
                     for source in sources)
        lines.append(")")
    return "\n".join(lines) + "\n"


def self_check() -> int:
    """Prove closure, key rejection and budget drift in a throwaway tree."""
    global ROOT
    with tempfile.TemporaryDirectory(prefix="product-manifest-self-") as tmp:
        root = Path(tmp)
        for relative in ("domains/core/a.c", "components/one/b.c",
                         "components/core/types/c.c", "targets/line/t/app/t.c"):
            path = root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("", encoding="utf-8")
        (root / "tools").mkdir()
        (root / "tools/elf_budgets.toml").write_text(
            "[settings]\n[[target]]\nname = \"img\"\nrom_limit = 100\n"
            "ram_bytes = 200\n", encoding="utf-8")
        manifests = {
            "domains/core/component.yaml": (
                "name: domain.core\nlayer: domain\npaths: [domains/core]\n"
                "dependencies: []\n"),
            "components/one/component.yaml": (
                "name: protocol.one\nlayer: protocol\npaths: [components/one]\n"
                "dependencies: [domain.core, core.types]\n"),
            "components/core/types/component.yaml": (
                "name: core.types\nlayer: infra\n"
                "paths: [components/core/types]\ndependencies: []\n"),
        }
        for relative, text in manifests.items():
            (root / relative).write_text(text, encoding="utf-8")
        product = root / "targets/line/t/product.toml"
        product.parent.mkdir(parents=True, exist_ok=True)
        product.write_text(
            'name = "demo"\nversion = "0.1.0"\nline = "line"\n'
            'target = "t"\n[platform]\nsoc = "v/s"\nruntimes = ["baremetal"]\n'
            '[selection]\ndomains = ["domain.core"]\n'
            'components = ["protocol.one", "core.types"]\n'
            'profiles = []\n[budgets.img]\nrom_bytes = 100\n'
            'ram_bytes = 200\nstack_bytes = 10\nwcet_us = 2000\n',
            encoding="utf-8")
        saved = ROOT
        ROOT = root
        try:
            index = component_index()
            groups, errors = product_sources(product, index)
            flat = [source.name for _, sources in groups for source in sources]
            if errors or flat != ["a.c", "c.c", "b.c"]:
                print("product manifest self-check failed: closure order "
                      f"{flat} {errors}")
                return 1
            product.write_text(
                product.read_text() + 'sources = {}\n', encoding="utf-8")
            try:
                product_sources(product, index)
            except ProductError:
                pass
            else:
                print("product manifest self-check failed: a sources escape "
                      "hatch was accepted")
                return 1
            product.write_text(
                product.read_text().replace('sources = {}\n', '')
                .replace('rom_bytes = 100', 'rom_bytes = 101'))
            errors = check_product(product, index)
            if not any("rom_bytes" in error for error in errors):
                print("product manifest self-check failed: budget drift was "
                      f"accepted: {errors}")
                return 1
            product.write_text(
                product.read_text().replace('rom_bytes = 101',
                                            'rom_bytes = 100'))
            rendered = render_cmake(product, index)
        finally:
            ROOT = saved
    if ("set(PRODUCT_COMPONENT_ORDER" not in rendered
            or '"domain.core"' not in rendered
            or "set(PRODUCT_COMPONENT_domain_core_SOURCES" not in rendered
            or '"domains/core/a.c"' not in rendered):
        print("product manifest self-check failed: per-component order or "
              "source list wrong")
        return 1
    print("product manifest self-check ok: TOML closure, per-component "
          "ordered lists, no sources escape hatch and budget drift all behave",
          file=sys.stderr)
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--check-all", action="store_true")
    parser.add_argument("--check", metavar="PRODUCT", nargs="?",
                        const="", help="check one product or all products")
    parser.add_argument("--cmake", metavar="PRODUCT")
    parser.add_argument("--output", metavar="FILE")
    parser.add_argument("--self-check", action="store_true")
    parser.add_argument("--reachability-report", action="store_true",
                        help="report unselected components and unreachable "
                             "owned sources; no files are written")
    parser.add_argument("--json", action="store_true",
                        help="emit the reachability report as JSON")
    args = parser.parse_args()

    if args.reachability_report:
        return reachability_report(as_json=args.json)
    if args.json:
        parser.error("--json applies to --reachability-report")

    if args.self_check:
        return self_check()
    if self_check() != 0:
        return 1

    index = component_index()
    if args.check_all or args.check is not None:
        paths = product_paths()
        if args.check:
            paths = [find_product(args.check)]
        failed = False
        for product_file in paths:
            errors = check_product(product_file, index)
            if errors:
                failed = True
                for error in errors:
                    print(error)
            else:
                print(f"{product_file.relative_to(ROOT)}: "
                      f"{len(product_sources(product_file, index)[0])} "
                      "components")
        return 1 if failed else 0

    if args.cmake:
        try:
            product_file = find_product(args.cmake)
        except ProductError as error:
            print(error, file=sys.stderr)
            return 1
        rendered = render_cmake(product_file, index)
        if args.output:
            target = Path(args.output)
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text(rendered)
        else:
            sys.stdout.write(rendered)
        return 0

    parser.error("select --check-all, --check [PRODUCT] or --cmake PRODUCT")
    return 2


if __name__ == "__main__":
    sys.exit(main())
