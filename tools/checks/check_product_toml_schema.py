#!/usr/bin/env python3
"""product.toml v2 schema, solver and explain gate.

Every invocation runs an embedded self-check covering 7 fixture classes before
scanning the real repository's product recipes.
"""
from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(TOOLS / "lib"))
import config_solver
import modules
import product_manifest

V2_TARGETS = {
    "targets/energy_control/bms_pcs_dualcore/product.toml",
    "targets/energy_control/rn8615_dualcore/product.toml",
    "targets/edge_ai/arc_diag_node/product.toml",
    "targets/edge_ai/rnc406_ref/product.toml",
}
VALID_PRODUCT = '''schema_version = 2
name = "line_t"
version = "0.1.0"
line = "line"
target = "t"

[platform]
soc = "v/s"
runtimes = ["baremetal"]

[selection]
domains = ["domain.base"]
profiles = []
components = ["core.types", "protocol.frame", "services.use"]

[safety]
tier = "L1"
market = "eu"
welmec_l_units = ["kwh"]

[realtime]
hard_loop_us = 250
critical_section_max_us = 40
direct_bypass = ["pwm"]

[[queues]]
name = "events"
tier = "soft_queue"
depth = 16
full_policy = "coalesce"
step_budget_us = 50

[[storage_wear]]
region = "energy"
device = "eeprom"
writes_per_day = 10
endurance_cycles = 100000
sectors = 100
design_life_years = 10

[budgets.img]
rom_bytes = 100
ram_bytes = 200
stack_bytes = 10
wcet_us = 2000
'''


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _fixture(root: Path) -> Path:
    (root / "modules/nd-test").mkdir(parents=True)
    (root / "tools").mkdir(parents=True)
    (root / "tools/elf_budgets.toml").write_text(
        '[settings]\n[[target]]\nname = "img"\nrom_limit = 100\n'
        'rom_tolerance = 0\nram_limit = 180\nram_bytes = 200\n', encoding="utf-8")
    for rel in ("domains/base/base.c", "components/core/types/types.c",
                "components/proto/frame.c", "components/services/use.c",
                "components/cyc/a.c", "components/cyc/b.c"):
        _write(root / rel, "int placeholder;\n")
    _write(root / "modules/nd-test/module.cmake",
           "hfp_module_unit(domain.base domain)\n"
           "hfp_module_source(domain.base domains/base/base.c)\n"
           "hfp_module_unit(core.types core)\n"
           "hfp_module_source(core.types components/core/types/types.c)\n"
           "hfp_module_unit(protocol.frame protocol)\n"
           "hfp_module_source(protocol.frame components/proto/frame.c)\n"
           "hfp_module_uses(protocol.frame domain.base)\n"
           "hfp_module_uses(protocol.frame core.types)\n"
           "hfp_module_unit(services.use services)\n"
           "hfp_module_source(services.use components/services/use.c)\n"
           "hfp_module_uses(services.use protocol.frame)\n"
           "hfp_module_unit(cyc.a protocol)\n"
           "hfp_module_source(cyc.a components/cyc/a.c)\n"
           "hfp_module_uses(cyc.a cyc.b)\n"
           "hfp_module_unit(cyc.b protocol)\n"
           "hfp_module_source(cyc.b components/cyc/b.c)\n"
           "hfp_module_uses(cyc.b cyc.a)\n")
    product = root / "targets/line/t/product.toml"
    _write(product, VALID_PRODUCT)
    return product


def self_check() -> list[str]:
    failures: list[str] = []

    def expect_error(name: str, fn, needle: str) -> None:
        try:
            result = fn()
        except product_manifest.ProductError as error:
            if needle not in str(error):
                failures.append(f"{name}: error lacks {needle!r}: {error}")
            return
        failures.append(f"{name}: accepted ({result!r})")

    with tempfile.TemporaryDirectory(prefix="product-v2-self-") as tmp:
        root = Path(tmp)
        product = _fixture(root)
        units, unit_errors = modules.load(root)
        index = {unit["name"]: unit for unit in units}

        # 1. Valid v2 with optional sections and no order -> deterministic topo.
        data = product_manifest.load_product(product)
        ordered, errors = product_manifest.closure(product, index)
        if errors:
            failures.append(f"valid v2 rejected: {errors}")
        else:
            ordered2, _ = product_manifest.closure(product, index)
            if ordered != ordered2:
                failures.append("solver order is not deterministic")
            positions = {name: pos for pos, name in enumerate(ordered)}
            for name in ordered:
                for dep in index[name].get("dependencies", []):
                    if dep in positions and positions[dep] > positions[name]:
                        failures.append(
                            f"solver order places {name} before dependency {dep}")
        if data.get("schema_version") != 2:
            failures.append("valid v2 did not report schema_version 2")

        # 2. v2 hand-written order must be rejected.
        _write(product, VALID_PRODUCT.replace(
            "components = [\"core.types\", \"protocol.frame\", \"services.use\"]\n",
            "components = [\"core.types\", \"protocol.frame\", \"services.use\"]\n"
            "order = [\"domain.base\", \"core.types\", \"protocol.frame\", \"services.use\"]\n"))
        expect_error("v2 hand order", lambda: product_manifest.load_product(product),
                     "selection.order")
        _write(product, VALID_PRODUCT)

        # 3. Unknown component, invalid safety tier, invalid queue policy.
        _write(product, VALID_PRODUCT.replace(
            'components = ["core.types", "protocol.frame", "services.use"]',
            'components = ["core.types", "protocol.frame", "services.missing"]'))
        _, errors = product_manifest.closure(product, index)
        if not any("unknown component" in error for error in errors):
            failures.append(f"unknown component not rejected: {errors}")
        _write(product, VALID_PRODUCT)
        _write(product, VALID_PRODUCT.replace('tier = "L1"', 'tier = "L9"'))
        expect_error("invalid safety tier", lambda: product_manifest.load_product(product),
                     "safety.tier")
        _write(product, VALID_PRODUCT)
        _write(product, VALID_PRODUCT.replace(
            'full_policy = "coalesce"', 'full_policy = "magic"'))
        expect_error("invalid queue policy", lambda: product_manifest.load_product(product),
                     "full_policy")
        _write(product, VALID_PRODUCT)

        # 4. Storage wear life shorter than design life must be rejected.
        _write(product, VALID_PRODUCT.replace(
            "endurance_cycles = 100000\nsectors = 100\ndesign_life_years = 10",
            "endurance_cycles = 1000\nsectors = 1\ndesign_life_years = 10"))
        expect_error("storage wear over budget",
                     lambda: product_manifest.load_product(product),
                     "design_life_years")
        _write(product, VALID_PRODUCT)

        # 5. A dependency cycle outside component_cycles.txt must be rejected.
        _write(product, VALID_PRODUCT.replace(
            'domains = ["domain.base"]\nprofiles = []\n'
            'components = ["core.types", "protocol.frame", "services.use"]',
            'domains = []\nprofiles = []\ncomponents = ["cyc.a"]'))
        _, errors = product_manifest.closure(product, index)
        if not any("cycle" in error for error in errors):
            failures.append(f"unlisted cycle not rejected: {errors}")
        _write(product, VALID_PRODUCT)

        # 5b. Allowed cycle + independent illegal cycle coexist must reject.
        cycle_index = {
            "protocol.a": {"name": "protocol.a", "layer": "protocol",
                           "dependencies": ["protocol.b"]},
            "protocol.b": {"name": "protocol.b", "layer": "protocol",
                           "dependencies": ["protocol.a"]},
            "protocol.m": {"name": "protocol.m", "layer": "protocol",
                           "dependencies": ["protocol.n"]},
            "protocol.n": {"name": "protocol.n", "layer": "protocol",
                           "dependencies": ["protocol.m"]},
        }
        allow = {tuple(sorted(("protocol.a", "protocol.b")))}
        _, errors = config_solver.solve(
            ["protocol.a", "protocol.m"], cycle_index, allow)
        if not errors:
            failures.append("allowed cycle + independent illegal cycle was accepted")
        # 5c. Allowed cycle sharing a vertex with an illegal cycle must reject.
        shared_index = {
            "protocol.a": {"name": "protocol.a", "layer": "protocol",
                           "dependencies": ["protocol.b"]},
            "protocol.b": {"name": "protocol.b", "layer": "protocol",
                           "dependencies": ["protocol.a", "protocol.c"]},
            "protocol.c": {"name": "protocol.c", "layer": "protocol",
                           "dependencies": ["protocol.b"]},
        }
        _, errors = config_solver.solve(["protocol.a"], shared_index, allow)
        if not errors:
            failures.append("allowed cycle sharing a vertex with illegal cycle "
                            "was accepted")
        ordered_allowed, errors = config_solver.solve(
            ["protocol.a"], {key: cycle_index[key] for key in ("protocol.a", "protocol.b")},
            allow)
        if errors or set(ordered_allowed) != {"protocol.a", "protocol.b"}:
            failures.append(f"allowed cycle alone failed: {errors} {ordered_allowed}")

        # 6. nd config explain JSON structure, static_estimate by default and
        #    elf_measured when a measured breakdown is supplied.
        report = config_solver.explain(root, "line/t")
        required = ("schema_version", "soc", "runtimes", "selected",
                    "solved_closure", "added_by_solver", "budgets",
                    "component_attribution", "attribution_mode",
                    "storage_wear_check", "ratchet_status")
        missing = [key for key in required if key not in report]
        if missing:
            failures.append(f"explain JSON missing keys: {missing}")
        if report.get("attribution_mode") != "static_estimate":
            failures.append(f"explain default mode wrong: {report.get('attribution_mode')}")
        if not report.get("component_attribution") or any(
                item.get("source") != "static_estimate"
                for item in report.get("component_attribution", [])):
            failures.append("static attribution not explicitly tagged")
        if not report.get("storage_wear_check") or not report["storage_wear_check"][0]["ok"]:
            failures.append("storage_wear_check fixture failed")
        baseline = report.get("budgets", {}).get("img", {}).get("baseline", {})
        if baseline.get("ram_limit") != 180 or baseline.get("ram_bytes") != 200:
            failures.append(f"baseline ram_limit/ram_bytes wrong: {baseline}")
        measured_json = root / "measured.json"
        measured_json.write_text(json.dumps({
            "targets": {"img": {
                "rom_span": 100, "static_ram": 200,
                "component_attribution": [
                    {"component": "domain.base", "rom_bytes": 60, "ram_bytes": 120},
                    {"component": "protocol.frame", "rom_bytes": 40, "ram_bytes": 80}]}}
        }), encoding="utf-8")
        measured = config_solver.explain(root, "line/t", str(measured_json))
        if measured.get("attribution_mode") != "elf_measured":
            failures.append(f"measured explain mode wrong: {measured.get('attribution_mode')}")
        if not all(item.get("source") == "elf_measured"
                   for item in measured.get("component_attribution", [])):
            failures.append("measured attribution not tagged elf_measured")
        # Real check_elf_budgets.py --json format: multiple products, totals
        # only for this product, no per-component breakdown.
        real_format = root / "real-format.json"
        real_format.write_text(json.dumps({"targets": {
            "other_product_img": {
                "rom_span": 999, "static_ram": 888,
                "component_attribution": [
                    {"component": "other.leak", "rom_bytes": 999,
                     "ram_bytes": 888}]},
            "img": {"rom_span": 100, "static_ram": 200, "worst_stack": 10,
                    "total_ram": 210, "ram_percent": 0.3, "task_stacks": []}
        }}), encoding="utf-8")
        fallback = config_solver.explain(root, "line/t", str(real_format))
        if fallback.get("attribution_mode") != "static_estimate":
            failures.append("totals-only real JSON did not fall back to "
                            f"static_estimate: {fallback.get('attribution_mode')}")
        if set(fallback.get("measured_totals", {})) != {"img"}:
            failures.append("measured_totals cross-contaminated: "
                            f"{fallback.get('measured_totals')}")
        if any(item.get("source") != "static_estimate"
               or item.get("component") == "other.leak"
               for item in fallback.get("component_attribution", [])):
            failures.append("fallback attribution leaked other product or "
                            "misreported source")

        # 7. A declared budget above the ratchet baseline must be rejected.
        baseline = {"img": {"rom_limit": 100, "rom_tolerance": 0,
                            "ram_bytes": 200}}
        over = json.loads(json.dumps(data))
        over["budgets"]["img"]["rom_bytes"] = 101
        if not config_solver.ratchet_errors(over, baseline):
            failures.append("budget over ratchet baseline was accepted")
        if config_solver.ratchet_errors(data, baseline):
            failures.append("valid budget rejected by ratchet")
    return failures


def real_check() -> list[str]:
    errors: list[str] = []
    manifests = product_manifest.product_paths(ROOT)
    if not manifests:
        return ["no product.toml files found"]
    units, unit_errors = modules.load(ROOT)
    errors.extend(unit_errors)
    index = {unit["name"]: unit for unit in units}
    for manifest in manifests:
        relative = manifest.relative_to(ROOT).as_posix()
        try:
            data = product_manifest.load_product(manifest)
        except product_manifest.ProductError as error:
            errors.append(str(error))
            continue
        if relative in V2_TARGETS:
            if data.get("schema_version", 1) != 2:
                errors.append(f"{relative}: non-metering target must be schema_version = 2")
            if "order" in data["selection"]:
                errors.append(f"{relative}: schema_version = 2 must not carry selection.order")
        if relative not in V2_TARGETS:
            # V1 targets keep hand order for the build; solver set equivalence
            # is checked explicitly below.
            pass
        selected = []
        for key in ("domains", "profiles", "components"):
            selected.extend(data["selection"].get(key, []))
        solved, solver_errors = config_solver.solve(
            selected, index, config_solver.load_allowlist(ROOT))
        if solver_errors:
            errors.extend(f"{relative}: {error}" for error in solver_errors)
        hand_closure, closure_errors = product_manifest.closure(manifest, index)
        errors.extend(closure_errors)
        if set(solved) != set(hand_closure):
            errors.append(
                f"{relative}: solver closure {sorted(set(solved) - set(hand_closure))} "
                f"differs from hand order closure")
        target = f"{data['line']}/{data['target']}"
        result = subprocess.run(
            [sys.executable, str(TOOLS / "nd.py"), "config", "explain", target,
             "--json"], cwd=ROOT, capture_output=True, text=True)
        if result.returncode != 0:
            errors.append(f"{target}: nd config explain failed: {result.stderr.strip()}")
            continue
        try:
            report = json.loads(result.stdout)
        except json.JSONDecodeError as error:
            errors.append(f"{target}: explain output is not JSON: {error}")
            continue
        required = ("schema_version", "soc", "runtimes", "selected",
                    "solved_closure", "added_by_solver", "budgets",
                    "component_attribution", "attribution_mode",
                    "storage_wear_check", "ratchet_status")
        for key in required:
            if key not in report:
                errors.append(f"{target}: explain missing key {key}")
        if report.get("schema_version") != data.get("schema_version", 1):
            errors.append(f"{target}: explain schema_version mismatch")
        if set(report.get("budgets", {})) != set(data["budgets"]):
            errors.append(f"{target}: explain budgets images mismatch")
        for image, budget in data["budgets"].items():
            info = report.get("budgets", {}).get(image, {})
            declared = info.get("declared", {})
            for field in ("rom_bytes", "ram_bytes", "stack_bytes", "wcet_us"):
                if declared.get(field) != budget[field]:
                    errors.append(f"{target}: budget {image}.{field} mismatch")
            if info.get("status") in ("over_budget", "missing_baseline"):
                errors.append(f"{target}: budget {image} ratchet status {info.get('status')}")
        if not report.get("ratchet_status", {}).get("ok"):
            errors.append(f"{target}: ratchet_status not ok")
        if report.get("attribution_mode") not in ("elf_measured", "static_estimate"):
            errors.append(f"{target}: invalid attribution_mode")
        if not report.get("component_attribution"):
            errors.append(f"{target}: empty component_attribution")
    return errors


def main() -> int:
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"product-toml-schema self-check: {failure}", file=sys.stderr)
        return 1
    print("product-toml-schema self-check ok: valid v2, order reject, schema "
          "rejects, storage_wear reject, cycle reject, explain JSON modes and "
          "ratchet fixture all behave")
    errors = real_check()
    for error in errors:
        print(f"product-toml-schema: {error}", file=sys.stderr)
    if errors:
        return 1
    count = len(product_manifest.product_paths(ROOT))
    print(f"product toml schema ok ({count} products: 4 v2 without hand order, "
          f"2 v1 compatible; solver closures and explain JSON valid)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
