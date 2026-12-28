#!/usr/bin/env python3
"""Validate the static store commit queue contract and its proof hooks.

The check runs an embedded positive/negative self-check first, then scans the
real repository: POD descriptor has no callback, no heap, no mutable globals,
single step kernel, tiers/policies/full backpressure, pre-erased pool,
product.toml queues/storage_wear, CBMC harness, host test registration and the
5 ms/3 ms/200 ms sim timing model.
"""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import check_mutable_globals as mutable_globals

FILES = {
    "queue_h": "components/storage/queue/nd_store_queue.h",
    "queue_c": "components/storage/queue/nd_store_queue.c",
    "formal": "formal/cbmc/store_queue.c",
    "unit": "tests/unit/test_store_queue.c",
    "sim_h": "tests/sim/store_timing_model.h",
    "sim_c": "tests/sim/store_timing_model.c",
    "owners": "tools/module_test_owners.txt",
    "tests_cmake": "tests/CMakeLists.txt",
    "product": "targets/metering/idis_single/product.toml",
}
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
STRINGS = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'')
HEAP = re.compile(r"\b(malloc|calloc|realloc|free)\s*\(")
FUNC_PTR = re.compile(r"\b[A-Za-z_]\w*\s*\(\s*\*")
REQUEST_FIELDS = ("device_id", "op", "tier", "full_policy", "key_hash",
                  "offset", "len", "caller_buf", "generation",
                  "done_event_id")
STATS_FIELDS = ("depth", "current", "high_watermark", "rx_total",
                "completed", "dropped", "coalesced", "skipped_unchanged",
                "preerased_ready", "busy_rejects")


def strip_comments(text: str) -> str:
    return COMMENTS.sub(" ", text)


def strip_strings(text: str) -> str:
    return STRINGS.sub('""', text)


def struct_body(text: str, name: str) -> str | None:
    match = re.search(
        rf"typedef\s+struct\s*\{{([^}}]*)\}}\s*{re.escape(name)}\s*;",
        strip_comments(text), re.DOTALL)
    if match is None:
        match = re.search(
            rf"struct\s+{re.escape(name)}\s*\{{([^}}]*)\}}",
            strip_comments(text), re.DOTALL)
    return match.group(1) if match else None


def analyze(files: dict[str, str]) -> list[str]:
    errors: list[str] = []
    for key, relative in FILES.items():
        if key not in files:
            errors.append(f"{relative}: missing required file")
    if errors:
        return errors
    header = strip_comments(files["queue_h"])
    source = strip_comments(files["queue_c"])
    request = struct_body(files["queue_h"], "nd_store_queue_request_t")
    if request is None:
        errors.append("nd_store_queue.h: request descriptor missing")
    else:
        for field in REQUEST_FIELDS:
            if not re.search(rf"\b{field}\b", request):
                errors.append(f"nd_store_queue.h: request field {field} missing")
        if "(*" in request or FUNC_PTR.search(request):
            errors.append("nd_store_queue.h: request descriptor must not carry "
                          "a function pointer callback")
    stats = struct_body(files["queue_h"], "nd_store_queue_stats_t")
    if stats is None:
        errors.append("nd_store_queue.h: stats snapshot missing")
    else:
        for field in STATS_FIELDS:
            if not re.search(rf"\b{field}\b", stats):
                errors.append(f"nd_store_queue.h: stats field {field} missing")
    for token in ("nd_store_queue_storage_t", "_Static_assert",
                  "ND_STORE_QUEUE_STORAGE_BYTES", "nd_store_queue_step",
                  "ND_STORE_TIER_S0", "ND_STORE_TIER_S4",
                  "ND_STORE_POLICY_COALESCE", "ND_STORE_POLICY_DROP_NEW",
                  "ND_STORE_POLICY_DROP_OLD",
                  "ND_STORE_POLICY_BLOCK_TIMEOUT", "ND_STORE_POLICY_FAULT",
                  "write_start", "write_step", "erase_start", "erase_step"):
        if token not in header:
            errors.append(f"nd_store_queue.h: missing {token}")
    if "_Alignof" not in header and "_Alignof" not in source:
        errors.append("store queue: missing _Alignof static assertion")
    for token in ("sizeof(nd_store_queue_storage_t)",
                  "_Alignof(nd_store_queue_storage_t)"):
        if token not in header and token not in source:
            errors.append(f"store queue: missing {token} assertion")
    if header_align_missing(header, source):
        errors.append("store queue: missing storage alignment assertion")

    cleaned_source = strip_strings(source)
    heap = HEAP.search(cleaned_source)
    if heap is not None:
        errors.append(f"nd_store_queue.c: forbidden heap call {heap.group(1)}")
    for key in ("queue_h", "queue_c"):
        found = mutable_globals.mutable(files[key])
        if found:
            names = ", ".join(sorted({name for _kind, name, _line in found}))
            errors.append(f"{FILES[key]}: mutable global(s) {names}")
    for token in ("int nd_store_queue_step(", "ND_STORE_TIER_S0",
                  "ND_ERR_BUSY", "preerased_ready", "erase_start",
                  "sector_ready", "coalesced"):
        if token not in source:
            errors.append(f"nd_store_queue.c: missing {token}")
    if not re.search(r"if\s*\([^)]*ND_STORE_TIER_S0[^)]*\)\s*\{[^}]*"
                     r"return\s+ND_ERR_BUSY", source, re.DOTALL):
        errors.append("nd_store_queue.c: S0 full queue must return ND_ERR_BUSY")
    if "2000000" in source:
        errors.append("nd_store_queue.c: unbounded 2000000 guard is forbidden")

    formal = files["formal"]
    for token in ("__CPROVER_assert", "ND_ERR_BUSY", "high_watermark",
                  "coalesced", "generation"):
        if token not in formal:
            errors.append(f"formal/cbmc/store_queue.c: missing {token}")

    owners = files["owners"]
    if "tests/unit/test_store_queue.c" not in owners:
        errors.append("tools/module_test_owners.txt: test_store_queue.c not owned")
    if "tests/sim/store_timing_model.c" not in owners:
        errors.append("tools/module_test_owners.txt: store_timing_model.c not owned")
    if "formal/cbmc/store_queue.c" not in owners:
        errors.append("tools/module_test_owners.txt: formal store_queue.c not owned")
    cmake = files["tests_cmake"]
    if "test_store_queue" not in cmake or "store_timing_model.c" not in cmake:
        errors.append("tests/CMakeLists.txt: test_store_queue not registered")

    sim = files["sim_h"] + "\n" + files["sim_c"]
    for token in ("SIM_STORE_EEPROM_PAGE_WRITE_MS 5u",
                  "SIM_STORE_NOR_PAGE_PROGRAM_MS 3u",
                  "SIM_STORE_NOR_SECTOR_ERASE_MS 200u"):
        if token not in sim:
            errors.append(f"tests/sim/store_timing_model: missing {token}")
    if "nd_store_queue_step" not in files["unit"] or "200000" not in files["unit"]:
        errors.append("test_store_queue.c: missing 200 us step timing assertion")

    product = files["product"]
    for token in ("storage.queue", "[[queues]]", "[[storage_wear]]",
                  "step_budget_us", "full_policy", "endurance_cycles",
                  "design_life_years"):
        if token not in product:
            errors.append(f"idis product.toml: missing {token}")
    return errors


def header_align_missing(header: str, source: str) -> bool:
    if "struct nd_store_queue" not in source:
        return True
    return not re.search(r"_Alignof\s*\(\s*struct\s+nd_store_queue\s*\)",
                         source)


def load_repository(root: Path) -> dict[str, str]:
    files = {}
    for key, relative in FILES.items():
        files[key] = (root / relative).read_text(encoding="utf-8",
                                                 errors="replace")
    return files


def fixture() -> dict[str, str]:
    return {
        "queue_h": """#define ND_STORE_QUEUE_STORAGE_BYTES 512u
typedef enum { ND_STORE_TIER_S0 = 0, ND_STORE_TIER_S1, ND_STORE_TIER_S2,
    ND_STORE_TIER_S3, ND_STORE_TIER_S4 } nd_store_tier_t;
typedef enum { ND_STORE_POLICY_COALESCE = 0, ND_STORE_POLICY_DROP_NEW,
    ND_STORE_POLICY_DROP_OLD, ND_STORE_POLICY_BLOCK_TIMEOUT,
    ND_STORE_POLICY_FAULT } nd_store_full_policy_t;
typedef struct {
    uint8_t device_id;
    uint8_t op;
    uint8_t tier;
    uint8_t full_policy;
    uint32_t key_hash;
    uint32_t offset;
    uint16_t len;
    uint8_t *caller_buf;
    uint16_t generation;
    uint8_t done_event_id;
} nd_store_queue_request_t;
typedef struct {
    uint32_t depth;
    uint32_t current;
    uint32_t high_watermark;
    uint32_t rx_total;
    uint32_t completed;
    uint32_t dropped;
    uint32_t coalesced;
    uint32_t skipped_unchanged;
    uint32_t preerased_ready;
    uint32_t busy_rejects;
} nd_store_queue_stats_t;
typedef struct {
    void *ctx;
    int (*write_start)(void *ctx);
    int (*write_step)(void *ctx);
    int (*erase_start)(void *ctx);
    int (*erase_step)(void *ctx);
} nd_store_queue_port_t;
typedef union { uint64_t align; uint8_t bytes[ND_STORE_QUEUE_STORAGE_BYTES];
} nd_store_queue_storage_t;
_Static_assert(sizeof(nd_store_queue_storage_t) >= ND_STORE_QUEUE_STORAGE_BYTES, "size");
_Static_assert(_Alignof(nd_store_queue_storage_t) >= 8u, "align");
int nd_store_queue_step(void *q, uint32_t now, uint32_t budget);
""",
        "queue_c": """#include <string.h>
struct nd_store_queue { int count; };
_Static_assert(sizeof(struct nd_store_queue) <= 512u, "fit");
_Static_assert(_Alignof(struct nd_store_queue) <= 8u, "align");
int nd_store_queue_step(void *q, uint32_t now, uint32_t budget)
{
    (void)now; (void)budget;
    if (q == 0) { return -1; }
    coalesced++; preerased_ready++; sector_ready[0] = 1;
    (void)erase_start;
    return 0;
}
int nd_store_queue_submit(void *q, void *request)
{
    if (request->tier == ND_STORE_TIER_S0) {
        return ND_ERR_BUSY;
    }
    return 0;
}
""",
        "formal": "__CPROVER_assert(high_watermark <= depth, \"x\");\n"
                  "/* ND_ERR_BUSY coalesced generation */\n",
        "unit": "nd_store_queue_step(q, now, 200u);\n"
                "/* max step <= 200000 ns */\n",
        "sim_h": "#define SIM_STORE_EEPROM_PAGE_WRITE_MS 5u\n"
                 "#define SIM_STORE_NOR_PAGE_PROGRAM_MS 3u\n"
                 "#define SIM_STORE_NOR_SECTOR_ERASE_MS 200u\n",
        "sim_c": "int fake(void) { return 0; }\n",
        "owners": "nd-core|tests/unit/test_store_queue.c\n"
                  "nd-core|tests/sim/store_timing_model.c\n"
                  "nd-core|formal/cbmc/store_queue.c\n",
        "tests_cmake": "target_sources(test_store_queue PRIVATE "
                       "tests/sim/store_timing_model.c)\n",
        "product": 'components = ["storage.queue"]\n[[queues]]\n'
                   'name = "event_log"\nfull_policy = "coalesce"\n'
                   'step_budget_us = 200\n[[storage_wear]]\n'
                   'region = "event_log"\nendurance_cycles = 1000\n'
                   'design_life_years = 10\n',
    }


def self_check() -> list[str]:
    failures: list[str] = []
    clean = fixture()
    if analyze(clean):
        failures.append("self-check: valid fixture rejected: "
                        + "; ".join(analyze(clean)))
    cases = []
    bad = dict(clean)
    bad["queue_h"] = clean["queue_h"].replace(
        "    uint8_t done_event_id;\n", "    uint8_t done_event_id;\n"
        "    void (*done)(void *ctx);\n")
    cases.append(("descriptor callback", bad, "function pointer"))
    bad = dict(clean)
    bad["queue_c"] = clean["queue_c"].replace(
        "int nd_store_queue_step", "static int leak;\n"
        "int nd_store_queue_step")
    cases.append(("mutable global", bad, "mutable global"))
    bad = dict(clean)
    bad["queue_c"] = clean["queue_c"].replace(
        "int nd_store_queue_submit", "void bad(void) { (void)malloc(4); }\n"
        "int nd_store_queue_submit")
    cases.append(("heap call", bad, "heap call"))
    bad = dict(clean)
    del bad["formal"]
    cases.append(("missing formal", bad, "missing required file"))
    bad = dict(clean)
    bad["owners"] = clean["owners"].replace(
        "nd-core|tests/unit/test_store_queue.c\n", "")
    cases.append(("missing test owner", bad, "not owned"))
    bad = dict(clean)
    bad["product"] = "components = []\n"
    cases.append(("missing queue config", bad, "queues"))
    for name, files, expected in cases:
        errors = analyze(files)
        if not any(expected in error for error in errors):
            failures.append(f"self-check: {name} was not rejected ({errors})")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1
    print("store queue self-check ok (descriptor callback, mutable global, "
          "heap, missing formal/test/product fixtures rejected)")
    if args.self_check:
        return 0
    root = args.root.resolve()
    try:
        files = load_repository(root)
    except OSError as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    errors = analyze(files)
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    print("store queue ok (POD callback-free descriptor, zero heap/global, "
          "bounded step kernel, preerase pool, CBMC harness, IDIS pilot, "
          "5/3/200 ms sim timing)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
