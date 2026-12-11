#!/usr/bin/env python3
"""Module descriptors: the unit index, module DAG, and their validation.

One descriptor per module lives at `modules/<module>/module.cmake`, with its
Zephyr-standard metadata in `modules/<module>/hfp-module.yml`. A product owns
its units in `targets/<line>/<product>/module.cmake` and has no module manifest,
so the module count stays at twelve.

`module.cmake` is a literal sublanguage, one statement per line:

    hfp_module_unit(<unit> <layer>)
    hfp_module_source(<unit> <path>)
    hfp_module_uses(<unit> <unit>)

The unit name and layer are the old component name and layer, unchanged. Unit
sources are explicit files; no directory walk happens here, so source coverage
is decidable. A statement this parser does not recognise is an error.
"""

from __future__ import annotations

import os
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

UNIT = re.compile(r"^hfp_module_unit\(([A-Za-z0-9_.-]+) ([a-z_]+)\)$")
SOURCE = re.compile(r"^hfp_module_source\(([A-Za-z0-9_.-]+) ([^()\s]+)\)$")
USES = re.compile(r"^hfp_module_uses\(([A-Za-z0-9_.-]+) ([A-Za-z0-9_.-]+)\)$")

LAYERS = ("core", "domain", "protocol", "services", "profiles", "storage",
          "security", "ipc", "ai", "mod_abi", "infra", "platform", "product")
LEGACY_LAYER = "legacy"
FORBIDDEN = {
    "core": {"domain", "protocol", "services", "profiles", "infra", "platform",
             LEGACY_LAYER, "product"},
    "domain": {"core", "protocol", "services", "profiles", "storage",
               "security", "infra", "platform", LEGACY_LAYER, "product"},
    "protocol": {"profiles", "infra", "platform", LEGACY_LAYER, "product"},
    "services": {"profiles", "protocol", "infra", "platform", LEGACY_LAYER,
                 "product"},
    "profiles": {"infra", "platform", LEGACY_LAYER, "product"},
    "storage": {"platform", LEGACY_LAYER, "product"},
    "security": {"platform", LEGACY_LAYER, "product"},
    "ipc": {"domain", "protocol", "services", "profiles", "storage",
            "security", "infra", "platform", LEGACY_LAYER, "product"},
    "ai": {"protocol", "profiles", "storage", "security", "ipc", "infra",
           "platform", LEGACY_LAYER, "product"},
    "mod_abi": {"profiles", "protocol", "infra", "platform", LEGACY_LAYER,
                "product"},
    "infra": {"core", "domain", "protocol", "services", "profiles", "storage",
              "security", LEGACY_LAYER, "product"},
    "platform": {"core", "domain", "protocol", "services", "profiles",
                 "storage", "security", LEGACY_LAYER, "product"},
    "product": set(),
}

MODULES = (
    "nd-third-party",
    "nd-core",
    "nd-proto-dl645",
    "nd-proto-dl698",
    "nd-proto-dlms",
    "nd-proto-modbus",
    "nd-profiles-stategrid",
    "nd-profiles-idis",
    "nd-hal-v85xxp",
    "nd-hal-st",
    "nd-hal-nxp",
    "nd-algo-ai-bin",
)

# The module DAG from ADR-0009 §2.1. An edge not listed here is a violation.
ALLOWED = {
    "nd-third-party": set(),
    "nd-core": {"nd-third-party"},
    "nd-proto-dl645": {"nd-core"},
    "nd-proto-dl698": {"nd-core"},
    "nd-proto-dlms": {"nd-core"},
    "nd-proto-modbus": {"nd-core"},
    "nd-profiles-stategrid": {"nd-core", "nd-proto-dl645", "nd-proto-dl698"},
    "nd-profiles-idis": {"nd-core", "nd-proto-dlms"},
    "nd-hal-v85xxp": {"nd-third-party"},
    "nd-hal-st": {"nd-third-party"},
    "nd-hal-nxp": {"nd-third-party"},
    "nd-algo-ai-bin": {"nd-core"},
}

# Product composition roots own their acceptance and product-wiring tests.
PRODUCTS = {
    "product-metering-stategrid": "targets/metering/stategrid_single",
    "product-metering-idis": "targets/metering/idis_single",
    "product-energy-bms-pcs": "targets/energy_control/bms_pcs_dualcore",
    "product-edge-arc-diag": "targets/edge_ai/arc_diag_node",
}

YAML_KEYS = {"name", "build", "blobs"}
BUILD_KEYS = {"cmake", "kconfig", "depends"}
BLOB_KEYS = {"path", "sha256", "type", "version", "license"}


class DescriptorError(Exception):
    pass


def descriptor_paths(root: Path = ROOT) -> list[Path]:
    paths = sorted(root.glob("modules/*/module.cmake"))
    paths.extend(sorted(root.glob("targets/*/*/module.cmake")))
    return paths


def module_name(path: Path, root: Path = ROOT) -> str | None:
    try:
        relative = path.relative_to(root).parts
    except ValueError:
        return None
    if len(relative) == 3 and relative[0] == "modules":
        return relative[1]
    return None


def parse_descriptor(path: Path, root: Path = ROOT) -> list[dict]:
    units: dict[str, dict] = {}
    order: list[str] = []
    errors: list[str] = []
    module = module_name(path, root)
    relative = path.relative_to(root).as_posix()
    for number, raw in enumerate(
            path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        match = UNIT.match(line)
        if match:
            name, layer = match.groups()
            if name in units:
                errors.append(f"{relative}:{number}: duplicate unit {name}")
                continue
            units[name] = {"name": name, "layer": layer, "paths": [],
                           "dependencies": [], "exclude": [],
                           "module": module, "_file": relative}
            order.append(name)
            continue
        match = SOURCE.match(line)
        if match:
            name, source = match.groups()
            if name not in units:
                errors.append(f"{relative}:{number}: source for undeclared "
                              f"unit {name}")
                continue
            units[name]["paths"].append(source)
            continue
        match = USES.match(line)
        if match:
            name, dependency = match.groups()
            if name not in units:
                errors.append(f"{relative}:{number}: uses for undeclared "
                              f"unit {name}")
                continue
            units[name]["dependencies"].append(dependency)
            continue
        errors.append(f"{relative}:{number}: unknown descriptor statement")
    for name in order:
        unit = units[name]
        if unit["layer"] not in LAYERS + (LEGACY_LAYER,):
            errors.append(f"{relative}: unit {name} has unknown layer "
                          f"{unit['layer']}")
        seen: set[str] = set()
        for source in unit["paths"]:
            if source in seen:
                errors.append(f"{relative}: unit {name} lists {source} twice")
            seen.add(source)
            if not (root / source).is_file():
                errors.append(f"{relative}: unit {name} source does not exist: "
                              f"{source}")
    return [units[name] | {"_errors": errors} for name in order]


def load(root: Path = ROOT) -> tuple[list[dict], list[str]]:
    """Every unit with a merged error list; duplicate units across files fail."""
    units: list[dict] = []
    errors: list[str] = []
    names: dict[str, str] = {}
    for path in descriptor_paths(root):
        parsed = parse_descriptor(path, root)
        errors.extend(parsed[0]["_errors"] if parsed else [])
        for unit in parsed:
            if unit["name"] in names:
                errors.append(f"{unit['_file']}: unit {unit['name']} also "
                              f"declared in {names[unit['name']]}")
                continue
            names[unit["name"]] = unit["_file"]
            units.append(unit)
    return units, errors


def index(root: Path = ROOT) -> dict[str, dict]:
    units, errors = load(root)
    if errors:
        raise DescriptorError("\n".join(errors))
    return {unit["name"]: unit for unit in units}


def module_manifests(root: Path = ROOT) -> list[dict]:
    """Parse hfp-module.yml files without PyYAML: fields are simple scalars/lists."""
    modules = []
    errors = []
    for path in sorted(root.glob("modules/*/hfp-module.yml")):
        name = path.parent.name
        data = {"name": None, "cmake": None, "depends": [], "_file":
                path.relative_to(root).as_posix()}
        section = None
        list_key = None
        for number, raw in enumerate(
                path.read_text(encoding="utf-8").splitlines(), 1):
            line = raw.split("#", 1)[0].rstrip()
            if not line.strip():
                continue
            if not line[0].isspace():
                key, _, value = line.partition(":")
                key = key.strip()
                if key not in YAML_KEYS:
                    errors.append(f"{data['_file']}:{number}: unknown key {key}")
                if key == "name":
                    data["name"] = value.strip().strip("'\"")
                section = key if key in ("build", "blobs") else None
                list_key = None
                continue
            if line.strip().startswith("- "):
                item = line.strip()[2:].strip().strip("'\"")
                if list_key == "depends":
                    data["depends"].append(item)
                continue
            if section == "build":
                key, _, value = line.partition(":")
                key = key.strip()
                if key not in BUILD_KEYS:
                    errors.append(f"{data['_file']}:{number}: unknown build key {key}")
                if key == "depends":
                    list_key = "depends"
                    data["depends"] = []
                elif key == "cmake":
                    data["cmake"] = value.strip().strip("'\"")
                continue
            errors.append(f"{data['_file']}:{number}: unsupported YAML shape")
        if data["name"] != name:
            errors.append(f"{data['_file']}: name {data['name']!r} does not match "
                          f"directory {name!r}")
        if data["cmake"] != f"modules/{name}/module.cmake":
            errors.append(f"{data['_file']}: build.cmake must be "
                          f"modules/{name}/module.cmake")
        for dependency in data["depends"]:
            if dependency not in MODULES:
                errors.append(f"{data['_file']}: unknown dependency {dependency}")
        modules.append(data)
    return modules + [{"_errors": errors}]


def module_errors(root: Path = ROOT) -> list[str]:
    modules = module_manifests(root)
    errors = list(modules[-1]["_errors"])
    named = {module["name"]: module for module in modules if module.get("name")}
    if sorted(named) != sorted(MODULES):
        errors.append(f"modules: expected {len(MODULES)} manifests "
                      f"{sorted(MODULES)}, found {sorted(named)}")
        return errors
    for name, module in named.items():
        for dependency in module["depends"]:
            if dependency not in named:
                errors.append(f"{module['_file']}: unknown dependency {dependency}")
            elif dependency not in ALLOWED[name]:
                errors.append(f"{module['_file']}: {name} -> {dependency} is "
                              "not an allowed module edge")
    adjacency = {name: set(module["depends"]) for name, module in named.items()}
    state: dict[str, int] = {}
    stack: list[str] = []

    def visit(node):
        state[node] = 1
        stack.append(node)
        for dependency in sorted(adjacency[node]):
            if state.get(dependency) == 1:
                cycle = stack[stack.index(dependency):] + [dependency]
                errors.append("module cycle: " + " -> ".join(cycle))
            elif state.get(dependency, 0) == 0:
                visit(dependency)
        stack.pop()
        state[node] = 2

    for name in sorted(adjacency):
        if state.get(name, 0) == 0:
            visit(name)
    return errors


def coverage_errors(root: Path = ROOT) -> list[str]:
    """Every tracked .c/.h is owned by a unit, an exclude, or a test owner."""
    import subprocess

    units, errors = load(root)
    errors = list(errors)
    owned: dict[str, str] = {}
    for unit in units:
        for source in unit["paths"]:
            if source in owned:
                errors.append(f"{source}: owned by {owned[source]} and "
                              f"{unit['name']}")
            owned[source] = unit["name"]
    excludes = registry(root / "tools/module_excludes.txt")
    tests = registry(root / "tools/module_test_owners.txt")
    if (root / ".git").exists():
        tracked = subprocess.check_output(
            ["git", "-C", str(root), "ls-files", "-z", "*.c", "*.h"]).decode().split("\0")
    else:
        tracked = []
        for base in ("components", "domains", "infra", "targets", "tests",
                     "formal", "tools"):
            for path in (root / base).rglob("*"):
                if path.suffix in (".c", ".h") and "build" not in path.parts:
                    tracked.append(path.relative_to(root).as_posix())
    for path in (entry for entry in tracked if entry):
        if (path in owned or path in excludes or path in tests
                or path.startswith("tests/") and path in tests):
            continue
        errors.append(f"{path}: not owned by any unit, exclude or test owner")
    for path in excludes:
        if path not in tracked:
            errors.append(f"tools/module_excludes.txt: stale path {path}")
    for path in tests:
        if path not in tracked:
            errors.append(f"tools/module_test_owners.txt: stale path {path}")
    return errors


def reason_tokens(root: Path = ROOT) -> set[str]:
    tokens = set()
    path = root / "tools/module_exclude_reasons.txt"
    if not path.exists():
        return tokens
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.split("#", 1)[0].strip()
        if line:
            tokens.add(line.split("|", 1)[0].strip())
    return tokens


def registry_errors(root: Path = ROOT) -> list[str]:
    errors = []
    modules = {path.parent.name for path in root.glob("modules/*/module.cmake")}
    owners = modules | set(PRODUCTS)
    tokens = reason_tokens(root)
    path = root / "tools/module_excludes.txt"
    if path.exists():
        for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            fields = line.split("|")
            if len(fields) != 3:
                errors.append(f"tools/module_excludes.txt:{number}: expected "
                              "module|path|reason-token")
                continue
            module, source, token = (field.strip() for field in fields)
            if module not in modules:
                errors.append(f"tools/module_excludes.txt:{number}: unknown "
                              f"module {module}")
            if token not in tokens:
                errors.append(f"tools/module_excludes.txt:{number}: unknown "
                              f"reason token {token!r}")
            if not (root / source).exists():
                errors.append(f"tools/module_excludes.txt:{number}: missing {source}")
    path = root / "tools/module_test_owners.txt"
    if path.exists():
        for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [field.strip() for field in line.split("|")]
            if len(fields) != 2 or fields[0] not in owners:
                errors.append(f"tools/module_test_owners.txt:{number}: expected "
                              "known-module|path")
                continue
            if not (root / fields[1]).exists():
                errors.append(f"tools/module_test_owners.txt:{number}: missing "
                              f"{fields[1]}")
    return errors


def registry(path: Path) -> dict[str, str]:
    entries: dict[str, str] = {}
    if not path.exists():
        return entries
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        fields = line.split("|")
        if len(fields) < 2:
            raise DescriptorError(f"{path.name}:{number}: expected at least "
                                  "module|path")
        entries[fields[1]] = fields[0]
    return entries


def unit_edges(root: Path = ROOT) -> tuple[set[tuple[str, str]], list[str]]:
    """Cross-module unit edges implied by declared unit dependencies."""
    units, errors = load(root)
    by_name = {unit["name"]: unit for unit in units}
    edges = set()
    for unit in units:
        for dependency in unit["dependencies"]:
            if dependency not in by_name:
                errors.append(f"{unit['_file']}: unit {unit['name']} uses "
                              f"unknown unit {dependency}")
                continue
            source_module = unit["module"]
            target_module = by_name[dependency]["module"]
            if source_module and target_module and source_module != target_module:
                edges.add((source_module, target_module))
    return edges, errors


def implied_module_errors(root: Path = ROOT) -> list[str]:
    """build.depends must cover every cross-module unit edge, and nothing more."""
    modules = module_manifests(root)
    named = {module["name"]: module for module in modules if module.get("name")}
    if not named:
        return []
    edges, errors = unit_edges(root)
    declared = {(name, dependency) for name, module in named.items()
                for dependency in module["depends"]}
    for edge in sorted(edges - declared):
        errors.append(f"{edge[0]} -> {edge[1]}: a unit uses a unit in "
                      f"{edge[1]} but build.depends does not declare it")
    for edge in sorted(declared - edges):
        errors.append(f"{named[edge[0]]['_file']}: {edge[0]} -> {edge[1]} is "
                      "declared but no unit edge uses it")
    return errors
