#!/usr/bin/env python3
"""Validate the 20-byte sample block POD ring, port and proof contracts."""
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
    "header": "components/core/sample_block/nd_sample_block.h",
    "source": "components/core/sample_block/nd_sample_block.c",
    "formal": "formal/cbmc/sample_block.c",
    "unit": "tests/unit/test_sample_block_dwt.c",
    "tests_cmake": "tests/CMakeLists.txt",
    "owners": "tools/module_test_owners.txt",
    "port_registry": "docs/port-registry.md",
}
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)
HEAP = re.compile(r"\b(malloc|calloc|realloc|free)\s*\(")
FIELDS = ("seq", "timestamp_us", "buffer_addr", "sample_count",
          "sample_rate_hz", "channel_id", "flags", "reserved")
DESC_BYTES = 20


def _strip(text: str) -> str:
    return COMMENTS.sub(" ", text)


def _struct_body(header: str, name: str) -> str | None:
    clean = _strip(header)
    match = re.search(
        rf"typedef\s+struct\s*\{{([^}}]*)\}}\s*{re.escape(name)}\s*;",
        clean, re.S)
    return match.group(1) if match else None


def analyze(files: dict[str, str]) -> list[str]:
    errors = []
    for key, relative in FILES.items():
        if key not in files or not files[key].strip():
            errors.append(f"{relative}: missing required file/content")
    if errors:
        return errors
    header = files["header"]
    source = files["source"]
    formal = files["formal"]
    cleaned_header = _strip(header)
    cleaned_source = _strip(source)
    desc = _struct_body(header, "nd_sample_block_desc_t")
    if desc is None:
        errors.append("nd_sample_block.h: sample block descriptor missing")
    else:
        for field in FIELDS:
            if not re.search(rf"\b{field}\b", desc):
                errors.append(f"nd_sample_block.h: descriptor field {field} missing")
        if "*" in desc or "(*" in desc:
            errors.append("nd_sample_block.h: descriptor must stay POD without pointers")
    if not re.search(r"sizeof\s*\(\s*nd_sample_block_desc_t\s*\)\s*==\s*20u", cleaned_header):
        errors.append("nd_sample_block.h: missing _Static_assert sizeof == 20u")
    for token in ("ND_SAMPLE_BLOCK_RING_MAX 16u", "_Alignof",
                  "nd_sample_block_storage_t", "_Static_assert",
                  "ND_SAMPLE_BLOCK_DROP_NEW", "ND_SAMPLE_BLOCK_DROP_OLD",
                  "nd_sample_block_isr_submit", "nd_sample_block_consumer_take",
                  "nd_sample_block_stats", "nd_sample_block_encode_pod",
                  "nd_sample_block_decode_pod"):
        if token not in header:
            errors.append(f"nd_sample_block.h: missing {token}")
    if not re.search(r"sizeof\s*\(\s*struct\s+nd_sample_block_ring\s*\)\s*<=", cleaned_source):
        errors.append("nd_sample_block.c: missing ring storage sizeof assertion")
    if "_Alignof" not in cleaned_source:
        errors.append("nd_sample_block.c: missing _Alignof storage assertion")
    ring_match = re.search(r"struct\s+nd_sample_block_ring\s*\{([^}]*)\}", cleaned_source, re.S)
    if ring_match is None:
        errors.append("nd_sample_block.c: ring struct definition missing")
    else:
        ring_body = ring_match.group(1)
        if re.search(r"\bcurrent\b", ring_body):
            errors.append("nd_sample_block.c: shared current field forbidden in "
                          "lock-free SPSC ring; derive used from write_idx/read_idx")
        for field in ("write_idx", "read_idx"):
            if not re.search(rf"\b{field}\b", ring_body):
                errors.append(f"nd_sample_block.c: ring missing {field}")
    for token in ("write_idx", "read_idx", "sample_load_acquire",
                  "sample_store_release", "sample_wrap_sub_u32"):
        if token not in cleaned_source:
            errors.append(f"nd_sample_block.c: missing SPSC token {token}")
    heap = HEAP.search(cleaned_source)
    if heap:
        errors.append(f"nd_sample_block.c: forbidden heap call {heap.group(1)}")
    for key in ("header", "source"):
        found = mutable_globals.mutable(files[key])
        if found:
            errors.append(f"{FILES[key]}: mutable global(s) present")
    for token in ("deadline_miss_count", "dropped", "high_watermark",
                  "ND_SAMPLE_BLOCK_DROP_NEW", "ND_SAMPLE_BLOCK_DROP_OLD",
                  "nd_sample_block_isr_submit", "nd_sample_block_consumer_take",
                  "nd_sample_block_encode_pod", "nd_sample_block_decode_pod"):
        if token not in cleaned_source:
            errors.append(f"nd_sample_block.c: missing {token}")

    port = _struct_body(header, "nd_sample_block_port_t")
    if port is None:
        errors.append("nd_sample_block.h: nd_sample_block_port_t missing")
    else:
        methods = len(re.findall(r"\(\s*\*", port))
        if methods == 0 or methods > 2:
            errors.append(f"nd_sample_block_port_t: method count {methods} not in 1..2")
    registry = files["port_registry"]
    row = None
    for line in registry.splitlines():
        if line.startswith("| `nd_sample_block_port_t`"):
            row = [cell.strip() for cell in line.strip().strip("|").split("|")]
            break
    if row is None:
        errors.append("docs/port-registry.md: nd_sample_block_port_t not registered")
    else:
        if len(row) < 4 or not row[3].isdigit() or int(row[3]) > 2:
            errors.append("docs/port-registry.md: sample block port method count > 2")
        if row[1].strip("`") != FILES["header"]:
            errors.append("docs/port-registry.md: sample block port header mismatch")

    for token in ("__CPROVER_assert", "deadline_miss_count", "high_watermark",
                  "current <= stats.capacity", "0xFFFFFF00u", "last_cycles == 512u"):
        if token not in formal:
            errors.append(f"formal/cbmc/sample_block.c: missing {token}")
    owners = files["owners"]
    if "tests/unit/test_sample_block_dwt.c" not in owners:
        errors.append("tools/module_test_owners.txt: test_sample_block_dwt.c not owned")
    if "formal/cbmc/sample_block.c" not in owners:
        errors.append("tools/module_test_owners.txt: formal sample_block.c not owned")
    cmake = files["tests_cmake"]
    if "test_sample_block_dwt" not in cmake or "nd_sample_block.c" not in cmake:
        errors.append("tests/CMakeLists.txt: test_sample_block_dwt not registered")
    return errors


def load_repository(root: Path) -> dict[str, str]:
    return {key: (root / rel).read_text(encoding="utf-8", errors="replace")
            for key, rel in FILES.items() if (root / rel).is_file()}


def fixture() -> dict[str, str]:
    header = """#define ND_SAMPLE_BLOCK_RING_MAX 16u
typedef struct { uint32_t seq; uint32_t timestamp_us; uint32_t buffer_addr;
uint16_t sample_count; uint16_t sample_rate_hz; uint8_t channel_id;
uint8_t flags; uint16_t reserved; } nd_sample_block_desc_t;
_Static_assert(sizeof(nd_sample_block_desc_t) == 20u, "20");
typedef struct { void *ctx; int (*submit)(void *, const nd_sample_block_desc_t *);
int (*take)(void *, nd_sample_block_desc_t *); } nd_sample_block_port_t;
typedef union { uint64_t align; uint8_t bytes[512]; } nd_sample_block_storage_t;
_Static_assert(_Alignof(nd_sample_block_storage_t) >= _Alignof(uint64_t), "a");
#define ND_SAMPLE_BLOCK_DROP_NEW 0u
#define ND_SAMPLE_BLOCK_DROP_OLD 1u
void nd_sample_block_isr_submit(void); void nd_sample_block_consumer_take(void);
void nd_sample_block_stats(void); void nd_sample_block_encode_pod(void);
void nd_sample_block_decode_pod(void);
"""
    source = """struct nd_sample_block_ring {
    volatile uint32_t write_idx; volatile uint32_t read_idx; int x; };
_Static_assert(sizeof(struct nd_sample_block_ring) <= 512u, "size");
_Static_assert(_Alignof(struct nd_sample_block_ring) <= 8u, "align");
#define ND_SAMPLE_BLOCK_DROP_NEW 0u
#define ND_SAMPLE_BLOCK_DROP_OLD 1u
uint32_t sample_wrap_sub_u32(uint32_t a, uint32_t b) { return a - b; }
uint32_t sample_load_acquire(const volatile uint32_t *p) { return *p; }
void sample_store_release(volatile uint32_t *p, uint32_t v) { *p = v; }
int nd_sample_block_isr_submit(void) { return dropped + deadline_miss_count + high_watermark + write_idx; }
int nd_sample_block_consumer_take(void) { return read_idx; }
int nd_sample_block_stats(void) { return 0; }
int nd_sample_block_encode_pod(void) { return 0; }
int nd_sample_block_decode_pod(void) { return 0; }
"""
    formal = """__CPROVER_assert(current <= stats.capacity, "b");
/* deadline_miss_count high_watermark 0xFFFFFF00u last_cycles == 512u */
"""
    registry = ("| 端口类型 | 定义头文件 | 消费者 | 函数指针数 | 形态 | 时限 |\n"
                "| --- | --- | --- | --- | --- | --- |\n"
                "| `nd_sample_block_port_t` | `components/core/sample_block/nd_sample_block.h` | `x` | 2 | >=2表 | isr |\n")
    return {"header": header, "source": source, "formal": formal,
            "unit": "int x;\n",
            "tests_cmake": "test_sample_block_dwt nd_sample_block.c\n",
            "owners": "nd-core|tests/unit/test_sample_block_dwt.c\n"
                      "nd-core|formal/cbmc/sample_block.c\n",
            "port_registry": registry}


def self_check() -> list[str]:
    failures = []
    good = fixture()
    if analyze(good):
        failures.append(f"valid sample-block fixture rejected: {analyze(good)}")
    mutations = [
        ("size", lambda f: f.update(header=f["header"].replace("== 20u", "== 24u"))),
        ("pointer", lambda f: f.update(header=f["header"].replace(
            "uint32_t buffer_addr;", "void *buffer_addr;"))),
        ("heap", lambda f: f.update(source=f["source"] + "void f(void){malloc(1);}\\n")),
        ("methods", lambda f: f.update(header=f["header"].replace(
            "int (*take)(void *, nd_sample_block_desc_t *);",
            "int (*take)(void *, nd_sample_block_desc_t *); int (*third)(void);"))),
        ("deadline", lambda f: f.update(source=f["source"].replace(
            "deadline_miss_count", "other_counter"))),
        ("shared-current", lambda f: f.update(source=f["source"].replace(
            "volatile uint32_t read_idx;", "volatile uint32_t read_idx; uint32_t current;"))),
    ]
    for name, mutate in mutations:
        bad = fixture()
        mutate(bad)
        if not analyze(bad):
            failures.append(f"sample-block negative {name} accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"sample-block self-check: {failure}", file=sys.stderr)
        return 1
    print("sample-block self-check ok: 20B POD contract passes; bad size, "
          "pointer field, heap, >2 port methods and missing deadline counter reject")
    errors = analyze(load_repository(args.root.resolve()))
    for error in errors:
        print(f"sample-block: {error}", file=sys.stderr)
    if errors:
        return 1
    print("sample block ok (20B POD, lock-free ring, drop/deadline counters, "
          "2-method port registered, CBMC and unit test owned)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
