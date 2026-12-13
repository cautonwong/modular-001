#!/usr/bin/env python3
"""Check unit boundaries: include direction, ownership, and product selection.

Each unit is declared in a `module.cmake` descriptor with a layer. The checker
maps every include to a layer and fails when a unit includes a layer it may not
depend on. Declared
`dependencies:` are checked against the same FORBIDDEN table, so a manifest
cannot bypass the include ban. Legacy components are checked for metadata
only.

The declared dependencies and the resolved component-to-component includes
form one graph. A DFS reports every dependency cycle with its full path, and
a per-component BFS fails when any component whose layer is in FORBIDDEN is
reachable, printing the path that reaches it. tools/component_edges_exceptions.txt
registers `rule|src|dst|reason` lines for forbidden edges; a line that no
longer matches a forbidden edge is stale and fails.

A relative include is resolved against the including file's directory before
its layer is classified, so a parent-relative path cannot dodge the ban.
System includes and paths outside the repo are skipped.

--self-check builds a throwaway git tree and proves the include ban for both a
repo-relative and a parent-relative include, the dependency-direction ban for
protocol and services, a cycle, a transitive upward edge with its path, a
stale exception, and a clean component. It also drops untracked
caches, a stray untracked source and a backup manifest into the tree and
requires the verdict to match the tracked-only run. The self-check runs on
every invocation, so the CI gate always exercises it.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))
import legacy_baseline
import modules as descriptor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def _git_tracked(root):
    """Repo-relative tracked paths, or None when root is not a git worktree."""
    try:
        output = subprocess.check_output(
            ["git", "-C", root, "ls-files", "-z"],
            stderr=subprocess.DEVNULL)
    except (OSError, subprocess.CalledProcessError):
        return None
    return [path for path in output.decode("utf-8", "replace").split("\0")
            if path]


def iter_files(root, base=""):
    """Yield repo-relative files under base.

    A git worktree enumerates tracked files only, so an untracked .pyc or a
    stray untracked file cannot change the verdict and a dirty tree matches a
    clean `git archive` export. A throwaway self-check tree (not a repo)
    falls back to os.walk and skips generated caches.
    """
    tracked = _git_tracked(root)
    if tracked is not None:
        prefix = base.strip("/")
        if prefix:
            prefix += "/"
        for path in tracked:
            if path.startswith(prefix):
                yield path
        return
    root_dir = os.path.join(root, base) if base else root
    for dirpath, dirs, files in os.walk(root_dir):
        dirs[:] = [name for name in dirs
                   if not name.startswith(".") and name not in
                   ("__pycache__", "build")]
        for filename in files:
            if filename.endswith(".pyc"):
                continue
            yield os.path.relpath(os.path.join(dirpath, filename), root)
COMPONENT_ROOTS = ("components", "domains", "infra", "targets")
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
    # Profiles are reusable industry object models. They sit above the
    # protocol/domains/service layers and below the product composition root;
    # they never see hardware (infra/platform) or a product target.
    "profiles": {"infra", "platform", LEGACY_LAYER, "product"},
    "storage": {"platform", LEGACY_LAYER, "product"},
    "security": {"platform", LEGACY_LAYER, "product"},
    "ipc": {"domain", "protocol", "services", "profiles", "storage",
            "security", "infra", "platform", LEGACY_LAYER, "product"},
    # The AI runtime consumes domains (its strongly-typed result), services
    # (signature verification) and core. It never sees a vendor NPU SDK, a
    # protocol table, persistent storage or hardware.
    "ai": {"protocol", "profiles", "storage", "security", "ipc", "infra",
           "platform", LEGACY_LAYER, "product"},
    # The versioned module ABI reuses the OTA verifier (services) and the
    # schema-generated tables; it never sees a product or hardware.
    "mod_abi": {"profiles", "protocol", "infra", "platform", LEGACY_LAYER,
                "product"},
    "infra": {"core", "domain", "protocol", "services", "profiles", "storage",
              "security", LEGACY_LAYER, "product"},
    "platform": {"core", "domain", "protocol", "services", "profiles",
                 "storage", "security", LEGACY_LAYER, "product"},
    "product": set(),
}
# The pre-migration application layer and the v0.5 flat roots are gone. Any
# path that reintroduces one fails, including a relative include that
# normalizes into it.
BANNED_DIRS = ("application", "domain", "products",
               "targets/stategrid_meter", "targets/idis_single")
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
SOURCE = re.compile(r"\.(c|h)$")
EXCEPTIONS = "component_edges_exceptions.txt"
_EXACT_CACHE = {}
# One FIFO storage type. A copy reappears as a struct with the same fields.
FIFO_FIELDS = {"buf_ptr", "rd", "wr", "buf_size"}
STRUCT_BODY = re.compile(r"struct\s+\w+\s*\{([^{}]*)\}", re.DOTALL)
STRUCT_MEMBER = re.compile(r"\b(\w+)\s*(?:\[[^\]]*\])?\s*;")


def _manifest_value(text):
    text = text.strip()
    if text.startswith("[") and text.endswith("]"):
        return [item.strip().strip("'\"") for item in text[1:-1].split(",")
                if item.strip()]
    if text.lower() in ("true", "false"):
        return text.lower() == "true"
    return text.strip("'\"")


def parse_manifest(path):
    data = {}
    block = None
    entry = None
    kind = None
    with open(path, encoding="utf-8", errors="replace") as handle:
        for number, raw in enumerate(handle, 1):
            text = raw.split("#", 1)[0].rstrip()
            if not text.strip():
                continue
            line = text.strip()
            if block is not None and text[0].isspace():
                if line.startswith("- "):
                    if kind == "mapping" and entry is None:
                        raise SystemExit(
                            f"{path}:{number}: list item outside a mapping entry")
                    item = line[2:].strip().strip("'\"")
                    if item:
                        if kind == "mapping":
                            data[block][entry].append(item)
                        else:
                            if kind is None:
                                kind = "list"
                            data[block].append(item)
                    continue
                if ":" not in line:
                    continue
                if kind == "list":
                    raise SystemExit(
                        f"{path}:{number}: mapping entry after list items")
                if kind is None:
                    kind = "mapping"
                    data[block] = {}
                key, _, value = line.partition(":")
                key = key.strip()
                value = value.strip()
                data[block][key] = _manifest_value(value) if value else []
                entry = key if not value else None
                continue
            block = None
            entry = None
            kind = None
            if line.startswith("- ") or ":" not in line:
                continue
            key, value = line.split(":", 1)
            key = key.strip()
            value = value.strip()
            if not value:
                data[key] = []
                block = key
            else:
                data[key] = _manifest_value(value)
    return data


def discover(root=ROOT):
    units, errors = descriptor.load(Path(root))
    if errors:
        raise SystemExit("\n".join(errors))
    return units


def load_edge_exceptions(root, names):
    """Parse and validate `rule|src|dst|reason` exception lines."""
    path = os.path.join(root, "tools", EXCEPTIONS)
    entries = {}
    errors = []
    if not os.path.isfile(path):
        return entries, errors
    with open(path, encoding="utf-8", errors="replace") as handle:
        for number, raw in enumerate(handle, 1):
            text = raw.split("#", 1)[0].strip()
            if not text:
                continue
            fields = [field.strip() for field in text.split("|")]
            if len(fields) != 4 or not all(fields):
                errors.append(f"tools/{EXCEPTIONS}:{number}: expected "
                              "rule|src|dst|reason")
                continue
            rule, src, dst, _reason = fields
            if rule != "layer":
                errors.append(f"tools/{EXCEPTIONS}:{number}: unknown rule "
                              f"{rule!r}")
                continue
            if src not in names or dst not in names:
                missing = src if src not in names else dst
                errors.append(f"tools/{EXCEPTIONS}:{number}: unknown component "
                              f"{missing}")
                continue
            if names[dst].get("layer") not in FORBIDDEN.get(
                    names[src].get("layer"), set()):
                errors.append(f"tools/{EXCEPTIONS}:{number}: {src} -> {dst} "
                              "is not a forbidden edge")
                continue
            if (src, dst) in entries:
                errors.append(f"tools/{EXCEPTIONS}:{number}: duplicate "
                              f"exception {src} -> {dst}")
                continue
            entries[(src, dst)] = {"line": number, "raw": text}
    return entries, errors


def _exists_exact(path):
    """True only when every path component matches the on-disk name.

    A case-insensitive mount (WSL /home) makes isfile() accept a
    differently-cased include, which would invent a component dependency.
    """
    path = os.path.abspath(path)
    parent = os.path.dirname(path)
    if parent == path:
        return os.path.isdir(path)
    try:
        listing = _EXACT_CACHE.get(parent)
        if listing is None:
            listing = set(os.listdir(parent))
            _EXACT_CACHE[parent] = listing
    except OSError:
        return False
    return os.path.basename(path) in listing and _exists_exact(parent)


def target_layer(include):
    if include.startswith("components/"):
        parts = include.split("/")
        if len(parts) > 2:
            category = parts[1]
            if category in ("core", "protocol", "services", "profiles",
                            "storage", "security", "ipc", "ai", "mod_abi",
                            "platform"):
                return category
        return "infra"
    if include.startswith("domains/"):
        return "domain"
    for layer in ("infra", "targets", "products"):
        if include.startswith(layer + "/"):
            return "product" if layer in ("targets", "products") else layer
    return None


def _banned_segments(path):
    parts = path.replace("\\", "/").split("/")
    for banned in BANNED_DIRS:
        wanted = banned.split("/")
        for index in range(len(parts) - len(wanted) + 1):
            if parts[index:index + len(wanted)] == wanted:
                return True
    return False


def banned_path(include, source, root):
    """True when an include names a banned directory, raw or normalized."""
    if _banned_segments(include):
        return True
    resolved = os.path.normpath(os.path.join(os.path.dirname(source), include))
    rel = os.path.relpath(resolved, root).replace(os.sep, "/")
    return _banned_segments(rel)


def include_layer(include, source, component, root=ROOT):
    """Layer of an include, resolving a relative path against the source dir."""
    layer = target_layer(include)
    if layer is not None:
        return layer
    resolved = os.path.normpath(os.path.join(os.path.dirname(source), include))
    if not _exists_exact(resolved):
        return None
    rel = os.path.relpath(resolved, root)
    if rel == ".." or rel.startswith(".." + os.sep):
        return None
    owned = [os.path.join(root, path) for path in component.get("paths", [])]
    if any(resolved == path or resolved.startswith(path + os.sep) for path in owned):
        return None
    return target_layer(rel.replace(os.sep, "/"))


def ewp_projects(root=ROOT):
    """Include directories and source lists of every IAR project in the tree."""
    projects = []
    for rel in sorted(iter_files(root)):
        if not rel.endswith(".ewp"):
            continue
        path = os.path.join(root, rel)
        tree = ET.parse(path)
        configuration = legacy_baseline.first_configuration(tree)
        project_dir = os.path.dirname(path)
        includes = []
        for raw in legacy_baseline.collect_option(configuration, "CCIncludePath2"):
            resolved = os.path.normpath(
                raw.replace("$PROJ_DIR$", project_dir).replace("\\", "/"))
            if os.path.isdir(resolved):
                includes.append(resolved)
        sources = set()
        for element in tree.getroot().iter("name"):
            text = element.text or ""
            if text.endswith(".c"):
                sources.add(os.path.normpath(
                    text.replace("$PROJ_DIR$", project_dir).replace("\\", "/")))
        projects.append({"ewp": path, "includes": includes, "sources": sources})
    return sorted(projects, key=lambda project: project["ewp"])


def projects_for_source(path, projects):
    """Projects whose include trail reaches the file, most specific first."""
    best_length = -1
    best = []
    for project in projects:
        if path in project["sources"]:
            return [project]
        for include_dir in project["includes"]:
            if path == include_dir or path.startswith(include_dir + os.sep):
                if len(include_dir) > best_length:
                    best_length = len(include_dir)
                    best = [project]
                elif len(include_dir) == best_length and project not in best:
                    best.append(project)
    return best


def resolve_include(source, include, projects, root=ROOT):
    include = include.replace("\\", "/")
    candidates = [os.path.join(os.path.dirname(source), include)]
    for project in projects_for_source(source, projects):
        candidates.extend(os.path.join(base, include) for base in project["includes"])
    candidates.append(os.path.join(root, include))
    for candidate in candidates:
        candidate = os.path.normpath(candidate)
        if _exists_exact(candidate):
            return candidate
    return None


def check(root=ROOT):
    errors = []
    for banned in BANNED_DIRS:
        if os.path.isdir(os.path.join(root, banned)):
            errors.append(
                f"{banned}/ is banned; move the code to components/services "
                "or the product that owns it")
    components = discover(root)
    projects = ewp_projects(root)
    source_owner = {
        os.path.normpath(os.path.join(root, path)): component
        for component in components
        for path in component.get("paths", [])
    }

    def component_for(path):
        return source_owner.get(os.path.normpath(path))

    names = {}
    include_edges = set()
    for component in components:
        rel = component["_file"]
        for key in ("name", "layer", "paths"):
            if key not in component:
                errors.append(f"{rel}: missing {key}")
        name = component.get("name")
        layer = component.get("layer")
        if name in names:
            errors.append(f"{rel}: duplicate component name {name}")
        names[name] = component
        if layer not in LAYERS:
            errors.append(f"{rel}: unknown layer {layer}")
        for path in component.get("paths", []):
            if not os.path.exists(os.path.join(root, path)):
                errors.append(f"{rel}: path does not exist: {path}")
        for path in component.get("exclude", []):
            if not os.path.exists(os.path.join(root, path)):
                errors.append(f"{rel}: exclude path does not exist: {path}")

        if layer == "product":
            continue

        excludes = [os.path.join(root, path) for path in component.get("exclude", [])]
        for owned in component.get("paths", []):
            owned_root = os.path.join(root, owned)
            if os.path.isfile(owned_root):
                candidates = [owned_root]
            else:
                candidates = [os.path.join(root, rel)
                              for rel in sorted(iter_files(root, owned))
                              if not any(os.path.join(root, rel) == ex
                                         or os.path.join(root, rel).startswith(
                                             ex + os.sep)
                                         for ex in excludes)]
            if candidates:
                for source in candidates:
                    if not SOURCE.search(source):
                        continue
                    if any(source == ex for ex in excludes):
                        continue
                    # A nested component owns its subtree. Without this skip
                    # the parent component would re-walk the child's files
                    # and report the child as an undeclared dependency.
                    if component_for(source) is not component:
                        continue
                    rel_source = os.path.relpath(source, root)
                    with open(source, encoding="utf-8", errors="replace") as handle:
                        text = handle.read()
                    if "/components/core/fifo/" not in "/" + rel_source.replace(
                            os.sep, "/"):
                        for body in STRUCT_BODY.findall(text):
                            members = set(STRUCT_MEMBER.findall(body))
                            if len(members & FIFO_FIELDS) >= 3:
                                errors.append(
                                    f"{rel_source}: a second FIFO type; use "
                                    "struct fifo_t from "
                                    "components/core/fifo/fifo.h"
                                )
                                break
                    for number, line in enumerate(text.splitlines(), 1):
                            match = INCLUDE.match(line)
                            if not match:
                                continue
                            include = match.group(1)
                            if banned_path(include, source, root):
                                errors.append(
                                    f"{rel_source}:{number}: application/ is "
                                    f"banned: {include}")
                                continue
                            target = include_layer(include, source, component, root)
                            if target is not None and target != layer:
                                if target in FORBIDDEN.get(layer, set()):
                                    errors.append(
                                        f"{rel_source}:{number}: {layer} component "
                                        f"may not include {include} ({target})"
                                    )
                            dependency = None
                            resolved = resolve_include(source, include, projects, root)
                            if resolved is not None:
                                dependency = component_for(resolved)
                            if (dependency is not None
                                    and dependency is not component
                                    and dependency.get("name") not in component.get(
                                        "dependencies", [])):
                                errors.append(
                                    f"{rel_source}:{number}: undeclared component "
                                    f"dependency {dependency.get('name')} "
                                    f"for {include}"
                                )
                            if (dependency is not None
                                    and dependency is not component
                                    and name is not None
                                    and dependency.get("name") is not None):
                                include_edges.add((name, dependency["name"]))

    exceptions, exception_errors = load_edge_exceptions(root, names)
    errors.extend(exception_errors)
    used_exceptions = set()

    edges = set(include_edges)
    for component in components:
        rel = component["_file"]
        for dependency in component.get("dependencies", []):
            if dependency not in names:
                errors.append(f"{rel}: unknown dependency {dependency}")
            else:
                edges.add((component.get("name"), dependency))
                if names[dependency].get("layer") in FORBIDDEN.get(component.get("layer"), set()):
                    key = (component.get("name"), dependency)
                    if key in exceptions:
                        used_exceptions.add(key)
                    else:
                        errors.append(
                            f"{rel}: {component.get('layer')} component may not depend "
                            f"on {dependency} ({names[dependency].get('layer')})"
                        )

    adjacency = {name: set() for name in names if name is not None}
    for source, destination in edges:
        if source in adjacency and destination in adjacency and source != destination:
            adjacency[source].add(destination)

    WHITE, GRAY, BLACK = 0, 1, 2
    color = {name: WHITE for name in adjacency}
    stack = []

    def visit(node):
        color[node] = GRAY
        stack.append(node)
        for dependency in sorted(adjacency[node]):
            if color[dependency] == GRAY:
                cycle = stack[stack.index(dependency):] + [dependency]
                errors.append("component cycle: " + " -> ".join(cycle))
            elif color[dependency] == WHITE:
                visit(dependency)
        stack.pop()
        color[node] = BLACK

    for name in sorted(adjacency):
        if color[name] == WHITE:
            visit(name)

    for source in sorted(adjacency):
        reached = {source: [source]}
        pending = [source]
        while pending:
            current = pending.pop(0)
            for destination in sorted(adjacency[current]):
                if destination in reached:
                    continue
                path = reached[current] + [destination]
                reached[destination] = path
                pending.append(destination)
                if len(path) <= 2:
                    continue
                if names[destination].get("layer") in FORBIDDEN.get(
                        names[source].get("layer"), set()):
                    key = (source, destination)
                    if key in exceptions:
                        used_exceptions.add(key)
                    else:
                        rel = names[source]["_file"]
                        errors.append(
                            f"{rel}: {names[source].get('layer')} component "
                            f"{source} may not transitively depend on "
                            f"{destination} ({names[destination].get('layer')}) "
                            "via " + " -> ".join(path))

    for key, entry in sorted(exceptions.items(),
                             key=lambda item: item[1]["line"]):
        if key not in used_exceptions:
            errors.append(
                f"tools/{EXCEPTIONS}:{entry['line']}: stale exception "
                f"{key[0]} -> {key[1]} (edge no longer exists; delete this entry)")

    owned_roots = [
        os.path.join(root, path)
        for component in components
        for path in component.get("paths", [])
    ]
    excluded = descriptor.registry(Path(root) / "tools/module_excludes.txt")
    for base in COMPONENT_ROOTS:
        for rel in sorted(iter_files(root, base)):
            if not SOURCE.search(os.path.basename(rel)):
                continue
            source = os.path.join(root, rel)
            if "tests" in os.path.relpath(source, root).split(os.sep):
                continue
            if os.path.relpath(source, root).replace(os.sep, "/") in excluded:
                continue
            if not any(
                source == owned or source.startswith(owned + os.sep)
                for owned in owned_roots
            ):
                rel_source = os.path.relpath(source, root)
                errors.append(f"{rel_source}: source is not owned by any component")

    # Product recipes may only select components that exist.
    for base in ("targets",):
        for rel in sorted(iter_files(root, base)):
            if os.path.basename(rel) != "product.toml":
                continue
            path = os.path.join(root, rel)
            try:
                import tomllib
            except ModuleNotFoundError:
                import tomli as tomllib
            with open(path, "rb") as handle:
                data = tomllib.load(handle)
            rel = os.path.relpath(path, root)
            if not data.get("name"):
                errors.append(f"{rel}: missing name")
            selection = data.get("selection", {})
            selected = []
            for key in ("domains", "profiles", "components"):
                selected.extend(selection.get(key, []))
            for component in selected:
                if component not in names:
                    errors.append(f"{rel}: unknown component {component}")

            # A product must select the full dependency closure, otherwise a
            # generated build would miss headers or implementations.
            seen = set()
            pending = [name for name in selected if name in names]
            while pending:
                name = pending.pop()
                if name in seen:
                    continue
                seen.add(name)
                for dependency in names[name].get("dependencies", []):
                    if dependency not in names:
                        continue
                    if dependency not in selected:
                        errors.append(
                            f"{rel}: component {name} needs {dependency}, "
                            f"but the product does not select it"
                        )
                    pending.append(dependency)

    return errors


def _write(root, relative, text):
    path = os.path.join(root, relative)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as handle:
        handle.write(text)


def _unit(name, layer, sources, dependencies=()):
    lines = [f"hfp_module_unit({name} {layer})"]
    lines.extend(f"hfp_module_source({name} {path})" for path in sources)
    lines.extend(f"hfp_module_uses({name} {dep})" for dep in dependencies)
    return lines


def self_check():
    with tempfile.TemporaryDirectory() as tmp:
        _write(tmp, "application/ports/uart_timeout.h",
               "#ifndef DEMO_FIFO_H\n#define DEMO_FIFO_H\n#endif\n")
        descriptor = ["# self-check fixture"]
        for name, layer, dependencies in (
                ("demo.clean", "protocol", "[demo.protocol]"),
                ("demo.protocol", "protocol", "[]"),
                ("demo.protocol_include", "protocol", "[]"),
                ("demo.protocol_relative", "protocol", "[]"),
                ("demo.protocol_dep", "protocol", "[demo.trans_infra]"),
                ("demo.services_dep", "services", "[demo.protocol]"),
                ("demo.cycle_a", "protocol", "[demo.cycle_b]"),
                ("demo.cycle_b", "protocol", "[demo.cycle_a]"),
                ("demo.trans_domain", "domain", "[demo.trans_services]"),
                ("demo.trans_services", "services", "[demo.trans_infra]"),
                ("demo.trans_infra", "infra", "[]"),
                ("demo.profiles_clean", "profiles", "[demo.protocol]"),
                ("demo.profiles_bad", "profiles", "[]"),
                ("demo.protocol_core", "protocol", "[demo.core]"),
                ("demo.domain_core", "domain", "[]"),
                ("demo.infra_core", "infra", "[]"),
                ("demo.core", "core", "[]"),
                ("demo.fifo", "protocol", "[]")):
            short = name.split(".")[1]
            path = f"components/demo/{short}"
            deps = [item.strip() for item in dependencies.strip("[]").split(",")
                    if item.strip()]
            sources = [f"{path}/{short}.c"]
            if name == "demo.fifo":
                sources.append(f"{path}/fifo.h")
            descriptor.extend(_unit(name, layer, sources, deps))
            _write(tmp, f"{path}/{short}.c", "")
        _write(tmp, "modules/demo/module.cmake",
               "\n".join(descriptor) + "\n")
        _write(tmp, "components/core/types/type_def.h",
               "#ifndef DEMO_TYPE_DEF_H\n#define DEMO_TYPE_DEF_H\n#endif\n")
        _write(tmp, "tools/component_edges_exceptions.txt",
               "layer|demo.trans_services|demo.trans_infra|"
               "self-check: except the direct hop\n"
               "layer|demo.protocol|demo.trans_infra|self-check: stale fixture\n")
        _write(tmp, "components/demo/protocol_include/protocol_include.c",
               '#include "application/ports/uart_timeout.h"\n')
        _write(tmp, "components/demo/protocol_relative/protocol_relative.c",
               '#include "../../../application/ports/uart_timeout.h"\n')
        _write(tmp, "components/demo/profiles_bad/profiles_bad.c",
               '#include "infra/demo/infra.h"\n')
        _write(tmp, "components/demo/protocol_core/protocol_core.c",
               '#include "components/core/types/type_def.h"\n')
        _write(tmp, "components/demo/domain_core/domain_core.c",
               '#include "components/core/types/type_def.h"\n')
        _write(tmp, "components/demo/infra_core/infra_core.c",
               '#include "components/core/types/type_def.h"\n')
        _write(tmp, "components/demo/fifo/fifo.h",
               "struct second_fifo {\n    uint8_t *buf_ptr;\n"
               "    volatile uint16_t rd;\n    volatile uint16_t wr;\n"
               "    uint16_t buf_size;\n};\n")

        # Exercise the git-backed enumeration: the fixtures are tracked, so
        # an untracked cache or stray file must not change the verdict.
        subprocess.run(["git", "init", "-q", tmp], check=True)
        subprocess.run(["git", "-C", tmp, "add", "-A"], check=True)
        joined = "\n".join(check(tmp))
        expected = (
            "application/ is banned",
            "application/ is banned: application/ports/uart_timeout.h",
            "application/ is banned: ../../../application/ports/uart_timeout.h",
            "protocol component may not depend on demo.trans_infra (infra)",
            "services component may not depend on demo.protocol (protocol)",
            "profiles component may not include infra/demo/infra.h (infra)",
            "components/demo/fifo/fifo.h: a second FIFO type",
            "component cycle: demo.cycle_a -> demo.cycle_b -> demo.cycle_a",
            "domain component demo.trans_domain may not transitively depend on "
            "demo.trans_infra (infra) via demo.trans_domain -> demo.trans_services -> "
            "demo.trans_infra",
            "stale exception demo.protocol -> demo.trans_infra",
            "domain component may not include "
            "components/core/types/type_def.h (core)",
            "infra component may not include "
            "components/core/types/type_def.h (core)",
        )
        for fragment in expected:
            if fragment not in joined:
                print(f"components self-check failed: missing {fragment!r}")
                return False
        if "demo.clean" in joined:
            print("components self-check failed: clean component was rejected")
            return False
        if "demo.profiles_clean" in joined:
            print("components self-check failed: clean profiles component was "
                  "rejected")
            return False
        if "demo.protocol_core" in joined:
            print("components self-check failed: a protocol component must be "
                  "able to include components/core")
            return False
        if "services component may not depend on demo.trans_infra" in joined:
            print("components self-check failed: used exception did not suppress "
                  "the direct edge")
            return False
        _write(tmp, "components/demo/clean/__pycache__/clean.cpython-311.pyc",
               "untracked cache\n")
        _write(tmp, "components/demo/clean/stray.pyc", "untracked cache\n")
        _write(tmp, "components/demo/clean/untracked_extra.c",
               '#include "infra/demo/infra.h"\n')
        _write(tmp, "components/demo/clean/module.cmake.bak",
               "hfp_module_unit(demo.ghost protocol)\n")
        dirty = "\n".join(check(tmp))
        if dirty != joined:
            print("units self-check failed: an untracked file changed the "
                  "verdict")
            return False
    print("units self-check ok: banned application paths (absolute and "
          "parent-relative), dependency direction, components/core allowed "
          "inside components, infra->components rejected, cycles, transitive edges "
          "with paths, stale exceptions, clean pass")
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
        print(f"units ok ({len(discover())} units)")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
