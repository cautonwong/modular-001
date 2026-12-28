#!/usr/bin/env python3
"""product.toml v2 topological closure solver and config explain attribution."""
from __future__ import annotations

import heapq
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parent
if str(TOOLS) not in sys.path:
    sys.path.insert(0, str(TOOLS))
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))
import modules

try:
    import tomllib
except ModuleNotFoundError:  # Python 3.10
    import tomli as tomllib

ROOT = Path(__file__).resolve().parents[2]
STATIC_ROM_FACTOR = 3
STATIC_RAM_DIVISOR = 8


class SolverError(Exception):
    pass


def load_allowlist(root: Path) -> set[tuple[str, str]]:
    allowed: set[tuple[str, str]] = set()
    path = Path(root) / "tools" / "component_cycles.txt"
    if not path.is_file():
        return allowed
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        parts = line.split()
        if len(parts) != 2:
            raise SolverError(f"{path}: bad cycle line {line!r}")
        allowed.add(tuple(sorted(parts)))
    return allowed


def _plane_rank(layer: str) -> int:
    if layer == "domain":
        return 0
    if layer in ("infra", "platform"):
        return 2
    if layer == "product":
        return 3
    return 1


def _sort_key(name: str, index: dict) -> tuple:
    unit = index.get(name, {})
    layer = unit.get("layer", "")
    layer_rank = modules.LAYERS.index(layer) if layer in modules.LAYERS else 99
    return (_plane_rank(layer), layer_rank, name)


def _find_cycle(remaining: set[str], deps: dict[str, set[str]]) -> list[str] | None:
    state: dict[str, int] = {}
    stack: list[str] = []

    def visit(node: str) -> list[str] | None:
        state[node] = 1
        stack.append(node)
        for dep in sorted(deps.get(node, set()) & remaining):
            if state.get(dep, 0) == 1:
                return stack[stack.index(dep):] + [dep]
            if state.get(dep, 0) == 0:
                found = visit(dep)
                if found:
                    return found
        stack.pop()
        state[node] = 2
        return None

    for node in sorted(remaining):
        if state.get(node, 0) == 0:
            found = visit(node)
            if found:
                return found
    return None


def _sccs(nodes: set[str], deps: dict[str, set[str]]) -> list[list[str]]:
    """Tarjan strongly connected components over node -> dependency edges."""
    index_counter = 0
    stack: list[str] = []
    on_stack: set[str] = set()
    indices: dict[str, int] = {}
    low: dict[str, int] = {}
    result: list[list[str]] = []

    def visit(node: str) -> None:
        nonlocal index_counter
        indices[node] = index_counter
        low[node] = index_counter
        index_counter += 1
        stack.append(node)
        on_stack.add(node)
        for dep in sorted(deps.get(node, set()) & nodes):
            if dep not in indices:
                visit(dep)
                low[node] = min(low[node], low[dep])
            elif dep in on_stack:
                low[node] = min(low[node], indices[dep])
        if low[node] == indices[node]:
            component = []
            while True:
                item = stack.pop()
                on_stack.remove(item)
                component.append(item)
                if item == node:
                    break
            result.append(component)

    for node in sorted(nodes):
        if node not in indices:
            visit(node)
    return result


def solve(selected: list[str], index: dict,
          allowlist: set[tuple[str, str]] | None = None) -> tuple[list[str], list[str]]:
    """Deterministic Kahn topological closure (dependencies before dependents)."""
    allowlist = allowlist or set()
    errors: list[str] = []
    closure: set[str] = set()
    stack: list[str] = []
    for name in selected:
        if name not in index:
            errors.append(f"unknown component {name}")
            continue
        stack.append(name)
    while stack:
        name = stack.pop()
        if name in closure:
            continue
        closure.add(name)
        for dep in index.get(name, {}).get("dependencies", []):
            if dep not in index:
                errors.append(f"{name}: unknown dependency {dep}")
                continue
            stack.append(dep)
    if errors:
        return [], errors

    dependencies = {
        name: {dep for dep in index.get(name, {}).get("dependencies", [])
               if dep in closure}
        for name in closure
    }
    # Fail closed on every non-trivial SCC before any cycle breaking: every
    # internal edge of every cycle/SCC must be registered in the allowlist.
    allowed_scc_nodes: set[str] = set()
    for component in _sccs(closure, dependencies):
        component_set = set(component)
        trivial = len(component) == 1 and component[0] not in dependencies.get(component[0], set())
        if trivial:
            continue
        for node in component:
            for dep in sorted(dependencies.get(node, set()) & component_set):
                if tuple(sorted((node, dep))) not in allowlist:
                    errors.append(
                        "dependency cycle not in allowlist: "
                        + " -> ".join(sorted(component))
                        + f" (edge {node} -> {dep})")
                    break
            if errors:
                break
        if errors:
            return [], errors
        allowed_scc_nodes.update(component_set)

    dependents: dict[str, set[str]] = {name: set() for name in closure}
    indegree: dict[str, int] = {}
    for name, deps in dependencies.items():
        indegree[name] = len(deps)
        for dep in deps:
            dependents[dep].add(name)

    heap: list[tuple] = []
    for name, degree in indegree.items():
        if degree == 0:
            heapq.heappush(heap, (_sort_key(name, index), name))
    ordered: list[str] = []
    remaining = set(closure)
    while remaining:
        if not heap:
            # Only break a cycle inside already-validated allowed SCC nodes.
            candidates = remaining & allowed_scc_nodes
            if not candidates:
                errors.append("dependency cycle detected")
                return [], errors
            forced = min(candidates, key=lambda item: _sort_key(item, index))
            heapq.heappush(heap, (_sort_key(forced, index), forced))
            indegree[forced] = 0
        _, name = heapq.heappop(heap)
        if name not in remaining:
            continue
        remaining.remove(name)
        ordered.append(name)
        for dependent in sorted(dependents.get(name, set())):
            if dependent not in remaining:
                continue
            indegree[dependent] -= 1
            if indegree[dependent] == 0:
                heapq.heappush(heap, (_sort_key(dependent, index), dependent))
    return ordered, errors

def solve_product(product_file: Path, root: Path, index: dict) -> tuple[list[str], list[str]]:
    import product_manifest
    data = product_manifest.load_product(product_file)
    selection = data["selection"]
    selected: list[str] = []
    for key in ("domains", "profiles", "components"):
        selected.extend(selection.get(key, []))
    return solve(selected, index, load_allowlist(root))


def _unit_sources(root: Path, unit: dict, index: dict) -> list[Path]:
    paths: list[Path] = []
    excludes = [root / path for path in unit.get("exclude", [])]
    owned_roots = sorted(
        ((root / owned, entry.get("name"))
         for entry in index.values()
         for owned in entry.get("paths", [])),
        key=lambda item: len(str(item[0])), reverse=True)
    for owned in unit.get("paths", []):
        base = root / owned
        if base.is_file():
            if base.suffix == ".c" and base not in excludes:
                paths.append(base)
            continue
        if not base.is_dir():
            continue
        for source in sorted(base.rglob("*.c")):
            if any(source == ex or ex in source.parents for ex in excludes):
                continue
            if "tests" in source.parts:
                continue
            owner_name = None
            for owner, name in owned_roots:
                if source == owner or owner in source.parents:
                    owner_name = name
                    break
            if owner_name is not None and owner_name != unit.get("name"):
                continue
            paths.append(source)
    return paths


def _owner_for_source(source: str, index: dict) -> str | None:
    normalized = source.replace("\\", "/").lstrip("./")
    best: tuple[int, str] | None = None
    for name, unit in index.items():
        for path in unit.get("paths", []):
            clean = path.replace("\\", "/").rstrip("/")
            if normalized == clean or normalized.startswith(clean + "/"):
                if best is None or len(clean) > best[0]:
                    best = (len(clean), name)
    return best[1] if best else None


def _static_attribution(root: Path, ordered: list[str], index: dict) -> list[dict]:
    entries = []
    raw: list[tuple[str, int]] = []
    for name in ordered:
        unit = index.get(name)
        if unit is None:
            continue
        sources = _unit_sources(root, unit, index)
        size = 0
        for source in sources:
            try:
                size += source.stat().st_size
            except OSError:
                pass
        raw.append((name, size))
    total_rom = sum(size * STATIC_ROM_FACTOR for _, size in raw)
    for name, size in raw:
        rom = size * STATIC_ROM_FACTOR
        ram = size // STATIC_RAM_DIVISOR
        entries.append({
            "component": name,
            "rom_bytes": rom,
            "ram_bytes": ram,
            "source": "static_estimate",
            "share": round(rom / total_rom, 4) if total_rom else 0.0,
        })
    return entries


def _measured_attribution(elf_data: dict, index: dict,
                          allowed_images: set[str]) -> tuple[list[dict], dict]:
    components: dict[str, dict[str, int]] = {}
    totals: dict[str, dict] = {}
    targets = elf_data.get("targets") if isinstance(elf_data, dict) else None
    if isinstance(targets, dict):
        entries_iter = [(image, report) for image, report in targets.items()
                        if image in allowed_images]
    else:
        entries_iter = [("_", elf_data)]
    for image, report in entries_iter:
        if not isinstance(report, dict):
            continue
        totals[image] = {
            key: report.get(key)
            for key in ("rom_span", "static_ram", "worst_stack", "total_ram")
            if key in report
        }
        direct = report.get("component_attribution")
        if isinstance(direct, dict):
            direct = [{"component": key, **(value if isinstance(value, dict) else
                                             {"rom_bytes": value})}
                      for key, value in direct.items()]
        if isinstance(direct, list):
            for item in direct:
                if not isinstance(item, dict) or "component" not in item:
                    continue
                comp = str(item["component"])
                bucket = components.setdefault(comp, {"rom": 0, "ram": 0})
                bucket["rom"] += int(item.get("rom_bytes", 0) or 0)
                bucket["ram"] += int(item.get("ram_bytes", 0) or 0)
        for field, target_key in (("breakdown", "ram"),
                                  ("rom_breakdown", "rom")):
            items = report.get(field)
            if not isinstance(items, list):
                continue
            for item in items:
                if not isinstance(item, (list, tuple)) or len(item) < 2:
                    continue
                source, amount = str(item[0]), int(item[1])
                comp = _owner_for_source(source, index) or source
                bucket = components.setdefault(comp, {"rom": 0, "ram": 0})
                bucket[target_key] += amount
    total_rom = sum(bucket["rom"] for bucket in components.values())
    entries = []
    for comp, bucket in sorted(components.items()):
        entries.append({
            "component": comp,
            "rom_bytes": bucket["rom"],
            "ram_bytes": bucket["ram"],
            "source": "elf_measured",
            "share": round(bucket["rom"] / total_rom, 4) if total_rom else 0.0,
        })
    return entries, totals


def _artifact_from_json(path: Path) -> dict:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        raise SolverError(f"{path}: invalid elf budgets JSON: {error}") from error


def _find_build_artifact(root: Path, data: dict, elf_budgets_json: str | None) -> tuple[dict | None, str | None]:
    if elf_budgets_json:
        path = Path(elf_budgets_json)
        if not path.is_file():
            raise SolverError(f"elf budgets JSON not found: {path}")
        return _artifact_from_json(path), path.as_posix()
    build = root / "build"
    if not build.is_dir():
        return None, None
    exact = build / "elf-budgets.json"
    if exact.is_file():
        try:
            return json.loads(exact.read_text(encoding="utf-8")), exact.as_posix()
        except (OSError, ValueError):
            pass
    image_names = set(data.get("budgets", {}))
    for suffix in (".json", ".tsv"):
        for candidate in sorted(build.rglob(f"*{suffix}")):
            if not candidate.is_file():
                continue
            stem = candidate.stem
            if not any(image == stem or image == candidate.name
                       or image in stem.split("_")
                       for image in image_names):
                continue
            if suffix == ".json":
                try:
                    return json.loads(candidate.read_text(encoding="utf-8")), \
                        candidate.as_posix()
                except (OSError, ValueError):
                    continue
            # A TSV source->bytes table is treated as measured input.
            lines = candidate.read_text(encoding="utf-8",
                                       errors="replace").splitlines()
            mapping = []
            for line in lines:
                fields = line.split("\t")
                if len(fields) >= 2 and fields[-1].strip().lstrip("-").isdigit():
                    mapping.append([fields[0], int(fields[-1])])
            return {"targets": {"_tsv": {"breakdown": mapping}}}, \
                candidate.as_posix()
    return None, None


def _ratchet_summary(root: Path, data: dict) -> tuple[dict, list[str]]:
    baseline_path = root / "tools" / "elf_budgets.toml"
    baseline = {}
    if baseline_path.is_file():
        with open(baseline_path, "rb") as handle:
            baseline = {entry["name"]: entry
                        for entry in tomllib.load(handle).get("target", [])}
    budgets_out: dict[str, dict] = {}
    issues: list[str] = []
    for image, budget in data["budgets"].items():
        entry = baseline.get(image)
        if entry is None:
            budgets_out[image] = {
                "declared": dict(budget),
                "baseline": None,
                "status": "missing_baseline",
            }
            issues.append(f"{image}: missing tools/elf_budgets.toml baseline")
            continue
        base_rom = entry["rom_limit"] + entry.get("rom_tolerance", 0)
        base_ram = entry["ram_bytes"]
        status = "equal"
        if budget["rom_bytes"] > base_rom or budget["ram_bytes"] > base_ram:
            status = "over_budget"
            issues.append(
                f"{image}: declared ROM/RAM {budget['rom_bytes']}/{budget['ram_bytes']} "
                f"exceeds baseline {base_rom}/{base_ram}")
        elif budget["rom_bytes"] < base_rom or budget["ram_bytes"] < base_ram:
            status = "under_baseline"
        budgets_out[image] = {
            "declared": {
                "rom_bytes": budget["rom_bytes"],
                "ram_bytes": budget["ram_bytes"],
                "stack_bytes": budget["stack_bytes"],
                "wcet_us": budget["wcet_us"],
            },
            "baseline": {
                "rom_limit": entry["rom_limit"],
                "rom_tolerance": entry.get("rom_tolerance", 0),
                "rom_bytes": base_rom,
                "ram_limit": entry.get("ram_limit"),
                "ram_bytes": base_ram,
            },
            "status": status,
        }
    status = {"ok": not issues, "issues": issues,
              "policy": "declared product.toml budgets may not rise above tools/elf_budgets.toml"}
    return budgets_out, [*issues], status


def ratchet_errors(data: dict, baseline: dict) -> list[str]:
    errors: list[str] = []
    for image, budget in data.get("budgets", {}).items():
        entry = baseline.get(image)
        if entry is None:
            errors.append(f"{image}: budget image not in elf baseline")
            continue
        base_rom = entry["rom_limit"] + entry.get("rom_tolerance", 0)
        if budget["rom_bytes"] > base_rom:
            errors.append(
                f"{image}: rom_bytes {budget['rom_bytes']} exceeds ratchet "
                f"baseline {base_rom}")
        if budget["ram_bytes"] > entry["ram_bytes"]:
            errors.append(
                f"{image}: ram_bytes {budget['ram_bytes']} exceeds ratchet "
                f"baseline {entry['ram_bytes']}")
    return errors


def explain(root: Path, spec: str, elf_budgets_json: str | None = None) -> dict:
    import product_manifest
    root = Path(root).resolve()
    product_file = product_manifest.find_product(spec, root)
    data = product_manifest.load_product(product_file)
    units, unit_errors = modules.load(root)
    if unit_errors:
        raise SolverError("; ".join(unit_errors))
    index = {unit["name"]: unit for unit in units}
    selected: list[str] = []
    for key in ("domains", "profiles", "components"):
        selected.extend(data["selection"].get(key, []))
    ordered, errors = solve(selected, index, load_allowlist(root))
    if errors:
        raise SolverError("; ".join(errors))
    budgets, _, ratchet = _ratchet_summary(root, data)

    artifact, artifact_path = _find_build_artifact(root, data, elf_budgets_json)
    measured_totals: dict = {}
    if artifact is not None:
        entries, measured_totals = _measured_attribution(
            artifact, index, set(data["budgets"]))
        if not entries:
            entries = _static_attribution(root, ordered, index)
            attribution_mode = "static_estimate"
            attribution_note = (
                "elf totals measured" if measured_totals else "build artifact had no matching product images"
            ) + "; per-component breakdown unavailable, entries are static_estimate"
        else:
            attribution_mode = "elf_measured"
            attribution_note = None
    else:
        attribution_mode = "static_estimate"
        entries = _static_attribution(root, ordered, index)
        attribution_note = None

    wear_checks = []
    for item in data.get("storage_wear", []):
        years = (item["endurance_cycles"] * item["sectors"]) / \
            (item["writes_per_day"] * 365.0)
        wear_checks.append({
            "region": item["region"],
            "device": item["device"],
            "proved_years": round(years, 2),
            "design_life_years": item["design_life_years"],
            "margin_years": round(years - item["design_life_years"], 2),
            "ok": years + 1e-9 >= item["design_life_years"],
        })

    result = {
        "target": f"{data['line']}/{data['target']}",
        "product_file": product_file.relative_to(root).as_posix(),
        "schema_version": data.get("schema_version", 1),
        "soc": data["platform"]["soc"],
        "runtimes": list(data["platform"]["runtimes"]),
        "selected": selected,
        "solved_closure": ordered,
        "added_by_solver": sorted(set(ordered) - set(selected)),
        "budgets": budgets,
        "component_attribution": entries,
        "attribution_mode": attribution_mode,
        "storage_wear_check": wear_checks,
        "ratchet_status": ratchet,
    }
    if attribution_note:
        result["attribution_note"] = attribution_note
    if artifact_path:
        result["elf_artifact"] = artifact_path
    if measured_totals:
        result["measured_totals"] = measured_totals
    return result


def explain_text(report: dict) -> str:
    lines = [
        f"target: {report['target']} (schema_version {report['schema_version']})",
        f"soc: {report['soc']} runtimes: {', '.join(report['runtimes'])}",
        "selected: " + ", ".join(report["selected"]),
        "solved_closure: " + " -> ".join(report["solved_closure"]),
        "added_by_solver: " + (", ".join(report["added_by_solver"]) or "(none)"),
        f"attribution_mode: {report['attribution_mode']}",
    ]
    if report.get("attribution_note"):
        lines.append(f"attribution_note: {report['attribution_note']}")
    lines.append("budgets:")
    for image, info in report["budgets"].items():
        base = info.get("baseline")
        lines.append(
            f"  {image}: declared rom={info['declared']['rom_bytes']} "
            f"ram={info['declared']['ram_bytes']} stack={info['declared']['stack_bytes']} "
            f"wcet_us={info['declared']['wcet_us']}; baseline="
            + (f"{base['rom_bytes']}/{base['ram_bytes']}" if base else "missing")
            + f" status={info['status']}")
    lines.append("component_attribution:")
    for entry in report["component_attribution"]:
        lines.append(
            f"  {entry['component']}: rom={entry['rom_bytes']} ram={entry['ram_bytes']} "
            f"share={entry['share']} source={entry['source']}")
    lines.append("storage_wear_check:")
    if not report["storage_wear_check"]:
        lines.append("  (none declared)")
    for item in report["storage_wear_check"]:
        lines.append(
            f"  {item['region']}: proved={item['proved_years']}y "
            f"design={item['design_life_years']}y margin={item['margin_years']}y "
            f"ok={item['ok']}")
    lines.append("ratchet_status: " + ("ok" if report["ratchet_status"]["ok"]
                                        else "; ".join(report["ratchet_status"]["issues"])))
    return "\n".join(lines)
