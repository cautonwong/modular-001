#!/usr/bin/env python3
"""Validate cycle/critical-section measurement assets and [realtime] evidence."""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

try:
    import tomllib
except ModuleNotFoundError:  # Python 3.10
    import tomli as tomllib

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import check_mutable_globals as mutable_globals

FILES = {
    "cycle_h": "components/core/rt_timing/nd_cycle_counter.h",
    "timing_h": "components/core/rt_timing/nd_rt_timing.h",
    "timing_c": "components/core/rt_timing/nd_rt_timing.c",
    "unit": "tests/unit/test_sample_block_dwt.c",
}
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)
HEAP = re.compile(r"\b(malloc|calloc|realloc|free)\s*\(")
REQUIRED_REALTIME = ("hard_loop_us", "critical_section_max_us")
BYPASS_REGISTRY = "docs/direct-bypass-registry.md"
BYPASS_HEADER = ["Product", "Bypass ID", "Entry Function", "Max Budget (us)",
                 "Measurement Status", "Rationale"]


def analyze_assets(files: dict[str, str]) -> list[str]:
    errors = []
    for key, relative in FILES.items():
        if key not in files or not files[key].strip():
            errors.append(f"{relative}: missing required timing asset")
    if errors:
        return errors
    cycle = files["cycle_h"]
    timing_h = files["timing_h"]
    timing_c = files["timing_c"]
    for token in ("ND_CYCLE_COUNTER_HW_SUPPORTED", "__ARM_ARCH_8M_MAIN__",
                  "__ARM_ARCH_7M__", "__riscv", "mcycle", "0xE0001004",
                  "DEMCR", "DWT_CTRL", "csrr"):
        if token not in cycle:
            errors.append(f"nd_cycle_counter.h: missing {token}")
    if "#else" in cycle:
        host_branch = cycle.rsplit("#else", 1)[1]
        if "ND_CYCLE_COUNTER_HW_SUPPORTED 0" not in host_branch:
            errors.append("nd_cycle_counter.h: host/M0 branch must define "
                          "ND_CYCLE_COUNTER_HW_SUPPORTED 0")
        if "ND_CYCLE_COUNTER_HW_SUPPORTED 1" in host_branch:
            errors.append("nd_cycle_counter.h: host/M0 branch must never claim "
                          "hardware DWT/mcycle support")
    else:
        errors.append("nd_cycle_counter.h: missing host/M0 fallback branch")
    if cycle.count("ND_CYCLE_COUNTER_HW_SUPPORTED 1") < 2:
        errors.append("nd_cycle_counter.h: ARM and RISC-V hardware branches must "
                      "define ND_CYCLE_COUNTER_HW_SUPPORTED 1")
    for field in ("invocations", "max_cycles", "max_us", "total_cycles",
                  "budget_violations", "last_cycles", "hw_backed"):
        if not re.search(rf"\b{field}\b", timing_h):
            errors.append(f"nd_rt_timing.h: missing stats field {field}")
    for api in ("nd_rt_cycle_stats_init", "nd_rt_cycle_record",
                "nd_rt_crit_enter", "nd_rt_crit_exit", "nd_rt_crit_stats_init"):
        if api not in timing_h:
            errors.append(f"nd_rt_timing.h: missing API {api}")
    if timing_c.count("hw_backed = (uint8_t)ND_CYCLE_COUNTER_HW_SUPPORTED") < 2:
        errors.append("nd_rt_timing.c: hw_backed must mirror "
                      "ND_CYCLE_COUNTER_HW_SUPPORTED, never hardcode 1")
    if re.search(r"hw_backed\s*=\s*(?:1u?|true)\b", timing_c):
        errors.append("nd_rt_timing.c: hardcoded hw_backed=1 fabricates hardware evidence")
    for token in ("0x100000000ULL", "0xFFFFFFFFULL", "budget_violations",
                  "unbalanced"):
        if token not in timing_c:
            errors.append(f"nd_rt_timing.c: missing {token}")
    if HEAP.search(COMMENTS.sub(" ", timing_c)):
        errors.append("nd_rt_timing.c: forbidden heap allocation")
    for key in ("timing_h", "timing_c"):
        if mutable_globals.mutable(files[key]):
            errors.append(f"{FILES[key]}: mutable global(s) present")
    return errors


def _parse_registry(root: Path) -> tuple[list[dict], list[str]]:
    path = root / BYPASS_REGISTRY
    if not path.is_file():
        return [], [f"{BYPASS_REGISTRY}: missing direct-bypass registry"]
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    header_at = None
    for index, line in enumerate(lines):
        if line.strip().startswith("|"):
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if cells == BYPASS_HEADER:
                header_at = index
                break
    if header_at is None:
        return [], [f"{BYPASS_REGISTRY}: missing C66 table header"]
    rows = []
    errors = []
    for number, line in enumerate(lines[header_at + 1:], header_at + 2):
        if not line.strip().startswith("|"):
            break
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if all(re.fullmatch(r":?-{2,}:?", cell) for cell in cells if cell):
            continue
        if len(cells) != len(BYPASS_HEADER):
            errors.append(f"{BYPASS_REGISTRY}:{number}: expected "
                          f"{len(BYPASS_HEADER)} cells")
            continue
        row = dict(zip(("product", "bypass_id", "entry_function",
                        "max_budget_us", "status", "rationale"), cells))
        for field, value in row.items():
            if not value:
                errors.append(f"{BYPASS_REGISTRY}:{number}: empty {field}")
        try:
            budget = int(row["max_budget_us"])
            if budget <= 0:
                raise ValueError
        except ValueError:
            errors.append(f"{BYPASS_REGISTRY}:{number}: Max Budget (us) must "
                          "be a positive integer")
        row["line"] = number
        rows.append(row)
    return rows, errors


def _entry_function_exists(root: Path, name: str) -> bool:
    pattern = re.compile(rf"\b{re.escape(name)}\s*\([^;{{}}]*\)\s*\{{")
    for path in sorted(root.rglob("*.c")):
        rel = path.relative_to(root)
        if any(part in (".git", "build", "third_party") for part in rel.parts):
            continue
        if pattern.search(path.read_text(encoding="utf-8", errors="replace")):
            return True
    return False


def product_errors(root: Path) -> tuple[list[str], int, int]:
    errors = []
    manifests = 0
    declared = 0
    bypass_map: dict[str, list[str]] = {}
    manifests_paths = sorted(root.glob("targets/*/*/product.toml"))
    manifests_paths += sorted(root.glob("examples/*/product.toml"))
    for path in manifests_paths:
        manifests += 1
        try:
            data = tomllib.loads(path.read_text(encoding="utf-8"))
        except (tomllib.TOMLDecodeError, OSError) as error:
            errors.append(f"{path}: cannot parse product.toml: {error}")
            continue
        if "realtime" not in data:
            continue
        declared += 1
        realtime = data["realtime"]
        rel = path.relative_to(root).as_posix()
        product = path.parent.relative_to(root).as_posix()
        if not isinstance(realtime, dict):
            errors.append(f"{rel}: [realtime] must be a table")
            continue
        for field in REQUIRED_REALTIME:
            if field not in realtime:
                errors.append(f"{rel}: realtime.{field} is required when "
                              "[realtime] is declared")
                continue
            value = realtime[field]
            if isinstance(value, bool) or not isinstance(value, int) or value <= 0:
                errors.append(f"{rel}: realtime.{field} must be a positive int")
        if "direct_bypass" in realtime:
            bypasses = realtime["direct_bypass"]
            if (not isinstance(bypasses, list)
                    or any(not isinstance(item, str) or not item
                           for item in bypasses)):
                errors.append(f"{rel}: realtime.direct_bypass must be a string list")
            else:
                bypass_map[product] = list(bypasses)

    rows, reg_errors = _parse_registry(root)
    errors.extend(reg_errors)
    seen: set[tuple[str, str]] = set()
    registered: dict[str, set[str]] = {}
    for row in rows:
        key = (row["product"], row["bypass_id"])
        if key in seen:
            errors.append(f"{BYPASS_REGISTRY}:{row['line']}: duplicate bypass "
                          f"{key[0]}/{key[1]}")
        seen.add(key)
        registered.setdefault(row["product"], set()).add(row["bypass_id"])
        if not _entry_function_exists(root, row["entry_function"]):
            errors.append(f"{BYPASS_REGISTRY}:{row['line']}: Entry Function "
                          f"{row['entry_function']} not found in C source")
    for product, bypasses in sorted(bypass_map.items()):
        for bypass in bypasses:
            if bypass not in registered.get(product, set()):
                errors.append(f"{product}: direct_bypass {bypass!r} is not "
                              "registered in docs/direct-bypass-registry.md")
    for product, bypasses in sorted(registered.items()):
        for bypass in sorted(bypasses):
            if product not in bypass_map or bypass not in bypass_map[product]:
                errors.append(f"{BYPASS_REGISTRY}: phantom bypass entry "
                              f"{product}/{bypass} not declared by product.toml")
    return errors, manifests, declared


def fixture() -> dict[str, str]:
    cycle = """#if defined(__ARM_ARCH_8M_MAIN__) || defined(__ARM_ARCH_7M__)
#define ND_CYCLE_COUNTER_HW_SUPPORTED 1
#define DEMCR 1u
#define DWT_CTRL 1u
#define CCYNT 0xE0001004u
#elif defined(__riscv)
#define ND_CYCLE_COUNTER_HW_SUPPORTED 1
static inline uint32_t read(void){ __asm__("csrr %0, mcycle"); }
#else
#define ND_CYCLE_COUNTER_HW_SUPPORTED 0
#endif
"""
    timing_h = """typedef struct { uint32_t invocations, max_cycles, max_us,
total_cycles, budget_violations, last_cycles; uint8_t hw_backed; } s;
void nd_rt_cycle_stats_init(void); void nd_rt_cycle_record(void);
void nd_rt_crit_stats_init(void); void nd_rt_crit_enter(void);
void nd_rt_crit_exit(void);
"""
    timing_c = """void init(void){ s.hw_backed = (uint8_t)ND_CYCLE_COUNTER_HW_SUPPORTED; }
void init2(void){ c.hw_backed = (uint8_t)ND_CYCLE_COUNTER_HW_SUPPORTED; }
uint32_t f(uint32_t a, uint32_t b){ uint64_t d=(uint64_t)a+0x100000000ULL-(uint64_t)b;
return (uint32_t)(d & 0xFFFFFFFFULL); }
/* budget_violations unbalanced */
"""
    return {"cycle_h": cycle, "timing_h": timing_h, "timing_c": timing_c,
            "unit": "int x;\n"}


def self_check() -> list[str]:
    failures = []
    good = fixture()
    if analyze_assets(good):
        failures.append(f"valid timing fixture rejected: {analyze_assets(good)}")
    with __import__("tempfile").TemporaryDirectory(prefix="wcet-self-") as tmp:
        root = Path(tmp)
        product = root / "targets/line/t/product.toml"
        product.parent.mkdir(parents=True)
        (root / "components/demo").mkdir(parents=True)
        (root / "components/demo/demo.c").write_text(
            "void demo_bypass(void) {}\n", encoding="utf-8")
        registry = root / BYPASS_REGISTRY
        registry.parent.mkdir(parents=True)
        def write_registry(rows):
            text = ("| " + " | ".join(BYPASS_HEADER) + " |\n"
                    "| --- | --- | --- | --- | --- | --- |\n")
            for row in rows:
                text += "| " + " | ".join(row) + " |\n"
            registry.write_text(text, encoding="utf-8")
        write_registry([])
        product.write_text("[realtime]\n\nhard_loop_us = 250\n"
                           "critical_section_max_us = 40\n", encoding="utf-8")
        errors, manifests, declared = product_errors(root)
        if errors or manifests != 1 or declared != 1:
            failures.append(f"valid [realtime] product rejected: {errors}")
        product.write_text("[realtime]\n\nhard_loop_us = 250\n"
                           "critical_section_max_us = 40\n"
                           "direct_bypass = [\"demo_trip\"]\n", encoding="utf-8")
        good_row = ["targets/line/t", "demo_trip", "demo_bypass", "5",
                    "HOST-TWIN / HIL-PENDING", "test"]
        write_registry([good_row])
        errors, _, _ = product_errors(root)
        if errors:
            failures.append(f"valid registered bypass rejected: {errors}")
        product.write_text("[realtime]\n\nhard_loop_us = 250\n"
                           "critical_section_max_us = 40\n"
                           "direct_bypass = [\"ghost_trip\"]\n", encoding="utf-8")
        errors, _, _ = product_errors(root)
        if not any("not registered in docs/direct-bypass-registry.md" in error
                   for error in errors):
            failures.append("unregistered direct_bypass accepted")
        product.write_text("[realtime]\n\nhard_loop_us = 250\n"
                           "critical_section_max_us = 40\n"
                           "direct_bypass = [\"demo_trip\"]\n", encoding="utf-8")
        write_registry([good_row, ["targets/line/t", "phantom_trip",
                                   "demo_bypass", "5", "HOST", "test"]])
        errors, _, _ = product_errors(root)
        if not any("phantom bypass entry" in error for error in errors):
            failures.append("phantom bypass registry entry accepted")
        write_registry([])
        mutations = [
            ("host-hw", good.copy(), lambda f: f.update(cycle_h=f["cycle_h"].replace(
                "#else\n#define ND_CYCLE_COUNTER_HW_SUPPORTED 0",
                "#else\n#define ND_CYCLE_COUNTER_HW_SUPPORTED 1"))),
            ("hardcoded-hw", good.copy(), lambda f: f.update(
                timing_c=f["timing_c"] + "void bad(void){s.hw_backed = 1u;}\\n")),
        ]
        for name, files, mutate in mutations:
            mutate(files)
            if not analyze_assets(files):
                failures.append(f"timing negative {name} accepted")
        product.write_text("[realtime]\n\nhard_loop_us = 250\n", encoding="utf-8")
        errors, _, _ = product_errors(root)
        if not any("critical_section_max_us" in error for error in errors):
            failures.append("missing critical_section_max_us accepted")
        product.write_text("[realtime]\n\nhard_loop_us = 0\n"
                           "critical_section_max_us = 40\n", encoding="utf-8")
        errors, _, _ = product_errors(root)
        if not any("hard_loop_us must be a positive int" in error for error in errors):
            failures.append("non-positive hard_loop_us accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"wcet-evidence self-check: {failure}", file=sys.stderr)
        return 1
    print("wcet-evidence self-check ok: valid assets/[realtime] pass; host "
          "fake hw_backed, missing/zero realtime fields reject")
    root = args.root.resolve()
    files = {key: (root / rel).read_text(encoding="utf-8", errors="replace")
             for key, rel in FILES.items() if (root / rel).is_file()}
    errors = analyze_assets(files)
    product_errors_found, manifests, declared = product_errors(root)
    errors.extend(product_errors_found)
    for error in errors:
        print(f"wcet-evidence: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"wcet evidence ok (DWT/mcycle stub + hw_backed honesty; "
          f"{manifests} product manifests checked, {declared} [realtime] declared)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
