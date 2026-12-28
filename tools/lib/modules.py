#!/usr/bin/env python3
"""Module descriptors: the unit index, module DAG, and their validation.

One descriptor per module lives at `modules/<module>/module.cmake`, with its
Zephyr-standard metadata in `modules/<module>/hfp-module.yml`. A product owns
its units in `targets/<line>/<product>/module.cmake` and has no module manifest,
so a product does not add a module.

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

# The 13 core modules are a deletion floor, not an admission whitelist.
# New industry modules are discovered from modules/*/hfp-module.yml and
# modules/*/zephyr/module.yml without editing this file.
CORE_MODULES = (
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
    "nd-hal-renergy",
    "nd-algo-ai-bin",
)
# Compatibility alias for callers that inspect the protected floor.
MODULES = CORE_MODULES

# Layer sets that a domain-only module may never depend on.
DOMAIN_ONLY_FORBIDDEN_DEP_LAYERS = {"profiles", "protocol", "infra",
                                    "platform", "product"}
# An infra/platform-only module may never depend on upper layers.
INFRA_PLATFORM_LAYERS = {"infra", "platform"}
INFRA_PLATFORM_FORBIDDEN_DEP_LAYERS = {
    "core", "domain", "protocol", "services", "profiles", "storage",
    "security", "ipc", "ai", "mod_abi", "product",
}

YAML_KEYS = {"name", "build", "blobs"}
BUILD_KEYS = {"cmake", "kconfig", "depends"}
BLOB_KEYS = {"path", "sha256", "type", "version", "license"}

# An HFP descriptor is strict about its key set. An external Zephyr module
# descriptor (`zephyr/module.yml`) accepts the full Zephyr schema and ignores
# keys HFP does not consume. The code prefix is the stable contract; the prose
# after it may grow.
HFP_UNKNOWN_KEY = "HFP-DESC-KEY"
HFP_UNKNOWN_BUILD_KEY = "HFP-DESC-BUILD"
HFP_UNSUPPORTED_SHAPE = "HFP-DESC-SHAPE"
HFP_NAME = "HFP-DESC-NAME"
HFP_CMAKE = "HFP-DESC-CMAKE"
HFP_DEPENDS = "HFP-DESC-DEPENDS"
HFP_BLOB = "HFP-DESC-BLOB"
HFP_CONFLICT = "HFP-DESC-CONFLICT"
ZEPHYR_MALFORMED_BUILD = "ZEPHYR-DESC-BUILD"
ZEPHYR_HFP_KEY = "ZEPHYR-DESC-HFP-KEY"
ZEPHYR_NAME = "ZEPHYR-DESC-NAME"
ZEPHYR_SHAPE = "ZEPHYR-DESC-SHAPE"

# Keys that claim HFP metadata. A third-party Zephyr repository that carries
# one is trying to fake an HFP field; ignoring it could silently drop a graph
# edge, so it fails instead of being skipped.
HFP_RESERVED_KEYS = {"hfp", "hfp-module", "hfp_module", "abi", "unit", "units"}


class DescriptorError(Exception):
    pass


def discover_modules(root: Path = ROOT) -> tuple[str, ...]:
    """Discover module directories from module manifests (no center list)."""
    names: set[str] = set()
    for path in root.glob("modules/*/hfp-module.yml"):
        names.add(path.parent.name)
    for path in root.glob("modules/*/zephyr/module.yml"):
        if len(path.parents) >= 2:
            names.add(path.parents[1].name)
    return tuple(sorted(names))


def discover_products(root: Path = ROOT) -> dict[str, str]:
    """Discover product composition roots from targets/*/*/product.toml."""
    products: dict[str, str] = {}
    try:
        import tomllib
    except ModuleNotFoundError:  # Python 3.10
        import tomli as tomllib
    for manifest in sorted(root.glob("targets/*/*/product.toml")):
        try:
            with open(manifest, "rb") as handle:
                data = tomllib.load(handle)
        except Exception:
            continue
        line = data.get("line")
        target = data.get("target")
        if not isinstance(line, str) or not isinstance(target, str):
            continue
        relative = manifest.parent.relative_to(root).as_posix()
        products[f"product-{line}-{target}"] = relative
    return products


PRODUCTS = discover_products()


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


def parse_descriptor(path: Path, root: Path = ROOT) -> tuple[list[dict], list[str]]:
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
    return [units[name] for name in order], errors


def load(root: Path = ROOT) -> tuple[list[dict], list[str]]:
    """Every unit with a merged error list; duplicate units across files fail."""
    units: list[dict] = []
    errors: list[str] = []
    names: dict[str, str] = {}
    for path in descriptor_paths(root):
        parsed, descriptor_errors = parse_descriptor(path, root)
        errors.extend(descriptor_errors)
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


def _descriptor_lines(path: Path):
    """Yield (line number, indent, text) for meaningful lines; comments are gone."""
    for number, raw in enumerate(
            path.read_text(encoding="utf-8").splitlines(), 1):
        text = raw.split("#", 1)[0].rstrip()
        if text.strip():
            yield number, len(text) - len(text.lstrip()), text.strip()


def _error(code: str, relative: str, number: int, message: str) -> str:
    return f"{code}: {relative}:{number}: {message}"


def _scalar(value: str) -> str:
    return value.strip().strip("'\"")


def _flow_list(value: str) -> list[str] | None:
    """Parse the inline `[a, b]` form; None means it is not a flow sequence."""
    if not (value.startswith("[") and value.endswith("]")):
        return None
    inner = value[1:-1].strip()
    return [_scalar(item) for item in inner.split(",") if _scalar(item)]


def _hfp_reserved(key: str) -> bool:
    return key in HFP_RESERVED_KEYS or key.startswith(("hfp-", "hfp_"))


def parse_hfp_manifest(path: Path, root: Path = ROOT) -> dict:
    """Strict HFP descriptor: only the Zephyr subset HFP owns, no fallback."""
    relative = path.relative_to(root).as_posix()
    name_on_disk = path.parent.name
    data = {"name": None, "cmake": None, "depends": [], "blobs": [],
            "_kind": "hfp", "_file": relative}
    errors: list[str] = []
    section = None
    list_key = None
    blob = None
    for number, indent, text in _descriptor_lines(path):
        if indent == 0:
            list_key = None
            blob = None
            key, separator, value = text.partition(":")
            key = key.strip()
            if not separator:
                errors.append(_error(HFP_UNSUPPORTED_SHAPE, relative, number,
                                     "expected `key: value`"))
                section = None
                continue
            if key not in YAML_KEYS:
                errors.append(_error(HFP_UNKNOWN_KEY, relative, number,
                                     f"unknown key {key}"))
                section = None
                continue
            section = None
            if key == "name":
                data["name"] = _scalar(value)
            elif key == "build":
                if value.strip():
                    errors.append(_error(HFP_UNSUPPORTED_SHAPE, relative,
                                         number, "build must be a mapping"))
                else:
                    section = "build"
            elif key == "blobs":
                raw = value.strip()
                if raw == "[]":
                    pass
                elif raw:
                    errors.append(_error(HFP_BLOB, relative, number,
                                         "blobs must be a list of standard entries"))
                else:
                    section = "blobs"
            continue
        if section == "build":
            if text.startswith("- "):
                if list_key == "depends":
                    data["depends"].append(_scalar(text[2:]))
                else:
                    errors.append(_error(HFP_UNSUPPORTED_SHAPE, relative, number,
                                         "list item outside build.depends"))
                continue
            key, separator, value = text.partition(":")
            key = key.strip()
            if not separator or key not in BUILD_KEYS:
                errors.append(_error(HFP_UNKNOWN_BUILD_KEY, relative, number,
                                     f"unknown build key {key}"))
                continue
            if key == "depends":
                data["depends"] = []
                inline = _scalar(value)
                if inline == "[]":
                    # A flow empty list is complete: block items after it are
                    # a shape error, not an extension of the list.
                    list_key = None
                elif inline:
                    list_key = None
                    errors.append(_error(HFP_UNSUPPORTED_SHAPE, relative, number,
                                         "build.depends must be a block list"))
                else:
                    list_key = "depends"
            else:
                list_key = None
                data[key] = _scalar(value)
            continue
        if section == "blobs":
            if text.startswith("- "):
                blob = []
                data["blobs"].append(blob)
                entry = text[2:].strip()
            else:
                entry = text
                if blob is None:
                    errors.append(_error(HFP_BLOB, relative, number,
                                         "blob field outside a list entry"))
                    continue
            key, separator, value = entry.partition(":")
            key = key.strip()
            blob.append(key)
            if not separator or key not in BLOB_KEYS:
                errors.append(_error(HFP_BLOB, relative, number,
                                     f"non-standard blob field {key}"))
            elif key == "path" and not _scalar(value):
                errors.append(_error(HFP_BLOB, relative, number,
                                     "blob path must not be empty"))
            continue
        errors.append(_error(HFP_UNSUPPORTED_SHAPE, relative, number,
                             "unsupported YAML shape"))
    for entry in data["blobs"]:
        if "path" not in entry:
            errors.append(_error(HFP_BLOB, relative, 1, "blob entry has no path"))
    if data["name"] != name_on_disk:
        errors.append(_error(HFP_NAME, relative, 1,
                             f"name {data['name']!r} does not match directory "
                             f"{name_on_disk!r}"))
    if data["cmake"] != f"modules/{name_on_disk}/module.cmake":
        errors.append(_error(HFP_CMAKE, relative, 1,
                             f"build.cmake must be "
                             f"modules/{name_on_disk}/module.cmake"))
    discovered = set(discover_modules(root))
    for dependency in data["depends"]:
        if dependency not in discovered:
            errors.append(_error(HFP_DEPENDS, relative, 1,
                                 f"unknown dependency {dependency}"))
    data["_errors"] = errors
    return data


def parse_zephyr_manifest(path: Path, root: Path = ROOT) -> dict:
    """Lenient external Zephyr descriptor: full Zephyr schema, HFP keys rejected.

    Only `name` and `build.depends` feed the module graph. `build.settings`,
    `tests`, `twister` and unknown keys are accepted and ignored, so a stock
    `zephyr/module.yml` never has to be edited to be readable.
    """
    relative = path.relative_to(root).as_posix()
    data = {"name": None, "depends": [], "blobs": [],
            "_kind": "zephyr", "_file": relative}
    errors: list[str] = []
    section = None
    list_key = None
    build_indent = None
    blob = None
    for number, indent, text in _descriptor_lines(path):
        if indent == 0:
            list_key = None
            blob = None
            build_indent = None
            key, separator, value = text.partition(":")
            key = key.strip()
            if not separator:
                errors.append(_error(ZEPHYR_SHAPE, relative, number,
                                     "expected `key: value`"))
                section = None
                continue
            if _hfp_reserved(key):
                errors.append(_error(ZEPHYR_HFP_KEY, relative, number,
                                     f"HFP-only key {key} in a Zephyr descriptor"))
                section = None
                continue
            if key == "name":
                name = _scalar(value)
                if not name:
                    errors.append(_error(ZEPHYR_NAME, relative, number,
                                         "name is required"))
                data["name"] = name or None
                section = None
                continue
            if key == "build":
                if _scalar(value) not in ("", "{}"):
                    errors.append(_error(ZEPHYR_MALFORMED_BUILD, relative,
                                         number, "build must be a mapping"))
                    section = None
                    continue
                section = "build"
                continue
            if key == "blobs":
                if _scalar(value) not in ("", "[]"):
                    errors.append(_error(ZEPHYR_SHAPE, relative, number,
                                         "blobs must be a list"))
                    section = None
                    continue
                section = "blobs"
                continue
            # tests, twister and unknown top-level blocks are ignored.
            section = key
            continue
        if section == "build":
            if text.startswith("- "):
                if list_key == "depends":
                    item = _scalar(text[2:])
                    if item:
                        data["depends"].append(item)
                    else:
                        errors.append(_error(ZEPHYR_MALFORMED_BUILD, relative,
                                             number, "empty build.depends item"))
                continue
            if build_indent is None:
                build_indent = indent
            if indent != build_indent:
                continue
            key, separator, value = text.partition(":")
            key = key.strip()
            if not separator:
                errors.append(_error(ZEPHYR_MALFORMED_BUILD, relative, number,
                                     f"malformed build entry {text!r}"))
                continue
            if key == "depends":
                inline = _scalar(value)
                if not inline:
                    data["depends"] = []
                    list_key = "depends"
                else:
                    items = _flow_list(inline)
                    if items is None:
                        errors.append(_error(ZEPHYR_MALFORMED_BUILD, relative,
                                             number,
                                             "build.depends must be a list"))
                    else:
                        data["depends"] = items
                    list_key = None
                continue
            # cmake, kconfig, cmake-ext, kconfig-ext, settings, unknown keys:
            # accepted; HFP does not consume these values.
            list_key = None
            continue
        if section == "blobs":
            if text.startswith("- "):
                blob = []
                data["blobs"].append(blob)
                entry = text[2:].strip()
            else:
                entry = text
                if blob is None:
                    continue
            key, separator, _ = entry.partition(":")
            if separator:
                blob.append(key.strip())
            continue
        # Inside tests/twister/unknown blocks: accepted and ignored.
    if data["name"] is None and not any(
            error.startswith(f"{ZEPHYR_NAME}:") for error in errors):
        errors.append(_error(ZEPHYR_NAME, relative, 1, "name is required"))
    data["_errors"] = errors
    return data


def module_manifests(root: Path = ROOT) -> list[dict]:
    """Parse the strict HFP descriptors; Zephyr descriptors are a separate inlet."""
    modules = []
    errors = []
    for path in sorted(root.glob("modules/*/hfp-module.yml")):
        data = parse_hfp_manifest(path, root)
        errors.extend(data["_errors"])
        modules.append(data)
    return modules + [{"_errors": errors}]


def zephyr_manifests(root: Path = ROOT) -> list[dict]:
    modules = []
    errors = []
    for path in sorted(root.glob("modules/*/zephyr/module.yml")):
        data = parse_zephyr_manifest(path, root)
        errors.extend(data["_errors"])
        modules.append(data)
    return modules + [{"_errors": errors}]


def zephyr_module_errors(root: Path = ROOT) -> list[str]:
    """Validate external descriptors and refuse a module root that has both."""
    manifests = zephyr_manifests(root)
    errors = list(manifests[-1]["_errors"])
    for directory in sorted(root.glob("modules/*")):
        strict = directory / "hfp-module.yml"
        lenient = directory / "zephyr" / "module.yml"
        if strict.is_file() and lenient.is_file():
            relative = strict.relative_to(root).as_posix()
            errors.append(_error(
                HFP_CONFLICT, relative, 1,
                "both hfp-module.yml and zephyr/module.yml exist; an HFP "
                "descriptor is never downgraded to Zephyr parsing"))
    return errors


def module_layers(root: Path = ROOT, names=()) -> dict[str, set[str]]:
    """Layer set of the declared units for each module name."""
    layers: dict[str, set[str]] = {name: set() for name in names}
    units, _ = load(root)
    for unit in units:
        module = unit.get("module")
        if module in layers:
            layers[module].add(unit["layer"])
    return layers


def module_errors(root: Path = ROOT) -> list[str]:
    modules = module_manifests(root)
    errors = list(modules[-1]["_errors"])
    named = {module["name"]: module for module in modules if module.get("name")}
    discovered = set(discover_modules(root))
    missing_core = sorted(set(CORE_MODULES) - set(named))
    if missing_core:
        errors.append(
            f"modules: core floor missing required manifests {missing_core}; "
            f"expected at least {len(CORE_MODULES)} core manifests, found "
            f"{sorted(named)}")
    layers = module_layers(root, named)
    for name, module in named.items():
        for dependency in module["depends"]:
            if dependency not in discovered or dependency not in named:
                if not any(error.startswith(f"{HFP_DEPENDS}:") and
                           "unknown dependency" in error and dependency in error
                           for error in errors):
                    errors.append(
                        f"{module['_file']}: unknown dependency {dependency}")
                continue
            mine = layers.get(name, set())
            dependency_layers = layers.get(dependency, set())
            if mine == {"domain"} and (dependency_layers &
                                       DOMAIN_ONLY_FORBIDDEN_DEP_LAYERS):
                errors.append(
                    f"{module['_file']}: domain-only module {name} may not "
                    f"depend on {dependency} ({', '.join(sorted(dependency_layers))})")
            if (mine and mine <= INFRA_PLATFORM_LAYERS and
                    dependency_layers & INFRA_PLATFORM_FORBIDDEN_DEP_LAYERS):
                errors.append(
                    f"{module['_file']}: infra/platform-only module {name} may "
                    f"not depend on {dependency} "
                    f"({', '.join(sorted(dependency_layers))})")
    adjacency = {name: set(module["depends"]) for name, module in named.items()}
    state: dict[str, int] = {}
    stack: list[str] = []

    def visit(node):
        state[node] = 1
        stack.append(node)
        for dependency in sorted(adjacency[node]):
            if dependency not in adjacency:
                continue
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
        if path in owned and path in tests:
            errors.append(f"{path}: owned by unit {owned[path]} and exempted "
                          "in tools/module_test_owners.txt; a unit source "
                          "cannot dodge the ratchet as a test fixture")
            continue
        if path in owned and path in excludes:
            errors.append(f"{path}: owned by unit {owned[path]} and also "
                          "excluded in tools/module_excludes.txt; a unit source "
                          "cannot also be an exclusion")
            continue
        if path in excludes and path in tests:
            errors.append(f"{path}: excluded in tools/module_excludes.txt and "
                          "also a test owner in tools/module_test_owners.txt; "
                          "the three registries must be disjoint")
            continue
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
    products = discover_products(root)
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
            owner = fields[0] if fields else ""
            path_ok = len(fields) == 2 and (root / fields[1]).exists()
            known = (owner in modules or owner in products
                     or owner.startswith("product-"))
            if len(fields) != 2 or not known:
                errors.append(f"tools/module_test_owners.txt:{number}: expected "
                              "known-module|path")
                continue
            if not path_ok:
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
