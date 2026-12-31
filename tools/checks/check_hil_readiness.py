#!/usr/bin/env python3
"""Gate G5 HIL bench readiness: schema, dry-run suite, honesty and alignment.

Every invocation runs the built-in self-check first, so CI cannot pass while
the guardrail is broken:

1. run ``tests/hil/run_hil_suite.py --mode dry-run`` into a temp dir and
   re-verify the evidence;
2. negative: flipping a dry_run record verdict to ``pass`` must be rejected;
3. negative: deleting one of the six G5 records must be rejected;
4. negative: an over-budget jitter record marked ``pass`` must be rejected;
5. the ``status.json`` G5 six sub-items and ``tests/hil/schema.py`` G5 six ids
   must align 1:1 with no orphan or missing entry.

The repo scan then checks the harness assets, the 0-heap/0-global/0-float C
histogram component, the single 100755 suite entry point, the C59 doc row and
that ``status.json`` honestly keeps all six G5 items ``pending_hil``: passing
this gate means the bench harness is ready, not that silicon was measured.
"""
from __future__ import annotations

import argparse
import importlib.util
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import check_mutable_globals as mutable_globals

SUITE = Path("tests/hil/run_hil_suite.py")
SCHEMA = Path("tests/hil/schema.py")
JITTER_H = Path("components/core/rt_timing/nd_jitter_hist.h")
JITTER_C = Path("components/core/rt_timing/nd_jitter_hist.c")
JITTER_TEST = Path("tests/unit/test_jitter_hist.c")
RUNBOOK = Path("docs/guides/hil-bench-runbook.md")
SPEC = Path("docs/ARCHITECTURE-SPEC-v1.1.md")
CMAKELISTS = Path("tests/CMakeLists.txt")
MODULE_CMAKE = Path("modules/nd-core/module.cmake")
OWNERS = Path("tools/module_test_owners.txt")
STATUS = Path("status.json")
SELF_CHECK_SHA = "0123456789abcdef0123456789abcdef01234567"
EXPECTED_IDS = ("brownout_holdup", "sleep_current_ua", "lse_css_failover",
                "esam_hw_timing", "mcu_periph_dwt_wcet",
                "metrology_calibration")
HEAP = re.compile(r"\b(malloc|calloc|realloc|free)\s*\(")
FLOAT = re.compile(r"\b(float|double)\b|%[0-9.]*[fge]\b")
INDIRECT = re.compile(r"\(\s*\*\s*[A-Za-z_]\w*\s*\)")
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)


def load_schema(root: Path):
    path = root / SCHEMA
    spec = importlib.util.spec_from_file_location("nd_hil_schema", path)
    if spec is None or spec.loader is None:
        raise ImportError(f"cannot load {path}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def run_suite(root: Path, args: list[str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(root / SUITE), *args],
        capture_output=True, text=True, cwd=root)


def g5_alignment_errors(status: Any, schema_module) -> list[str]:
    errors: list[str] = []
    if not isinstance(status, dict):
        return ["status.json must be a JSON object"]
    gates = status.get("gates")
    if not isinstance(gates, list):
        return ["status.json: missing gates list"]
    gate = next((entry for entry in gates
                 if isinstance(entry, dict) and entry.get("id") == "G5"), None)
    if gate is None:
        return ["status.json: missing G5 gate"]
    sub_items = gate.get("sub_items")
    if not isinstance(sub_items, list) or not sub_items:
        return ["status.json: G5 gate has no sub_items"]
    if gate.get("status") != "pending_hil":
        errors.append(
            f"status.json: G5 gate status {gate.get('status')!r} must stay "
            "pending_hil until real bench evidence exists")
    schema_items = schema_module.G5_ITEMS
    if set(schema_items) != set(EXPECTED_IDS):
        errors.append(
            "tests/hil/schema.py: G5 ids drifted from the six bench items: "
            f"{sorted(schema_items)}")
    by_status_text = {item["status_item"]: item_id
                      for item_id, item in schema_items.items()}
    seen: dict[str, int] = {}
    for sub_item in sub_items:
        if not isinstance(sub_item, dict):
            errors.append("status.json: G5 sub_item must be an object")
            continue
        text = sub_item.get("item")
        item_id = by_status_text.get(text)
        if item_id is None:
            errors.append(
                f"status.json: orphan G5 sub_item {text!r} has no matching "
                "tests/hil/schema.py id")
            continue
        seen[item_id] = seen.get(item_id, 0) + 1
        if sub_item.get("status") != "pending_hil":
            errors.append(
                f"status.json: G5 sub_item {item_id} status "
                f"{sub_item.get('status')!r} must stay pending_hil without "
                "hardware bench evidence")
    for item_id in EXPECTED_IDS:
        if item_id not in seen:
            errors.append(
                f"status.json: G5 missing sub_item for schema id {item_id} "
                f"({schema_items.get(item_id, {}).get('status_item')!r})")
        elif seen[item_id] > 1:
            errors.append(f"status.json: duplicate G5 sub_item for {item_id}")
    return errors


def self_check(root: Path) -> list[str]:
    failures: list[str] = []
    schema_module = load_schema(root)
    with tempfile.TemporaryDirectory(prefix="hil-readiness-") as tmp_name:
        tmp = Path(tmp_name)
        evidence_path = tmp / "dry.json"
        result = run_suite(root, ["--mode", "dry-run", "--commit",
                                  SELF_CHECK_SHA, "--output",
                                  str(evidence_path)])
        if result.returncode != 0:
            return [f"dry-run suite rejected valid run: {result.stderr.strip()}"]
        verify = run_suite(root, ["--verify-evidence", str(evidence_path)])
        if verify.returncode != 0:
            failures.append(
                f"verify-evidence rejected valid dry-run evidence: "
                f"{verify.stderr.strip()}")
        evidence = json.loads(evidence_path.read_text(encoding="utf-8"))
        if schema_module.validate_evidence(evidence):
            failures.append("schema rejected valid dry-run evidence: "
                            f"{schema_module.validate_evidence(evidence)}")

        # Negative 1: dry_run record claiming hardware pass.
        forged = json.loads(json.dumps(evidence))
        forged["records"][0]["verdict"] = "pass"
        forged_path = tmp / "forged.json"
        forged_path.write_text(json.dumps(forged), encoding="utf-8")
        if not schema_module.validate_evidence(forged):
            failures.append("negative 1 accepted: dry_run record marked pass")
        if run_suite(root, ["--verify-evidence", str(forged_path)]).returncode == 0:
            failures.append("negative 1 accepted by --verify-evidence")

        # Negative 2: one of the six G5 records missing.
        short = json.loads(json.dumps(evidence))
        short["records"] = short["records"][:-1]
        if not any("missing required G5 item" in error
                   for error in schema_module.validate_evidence(short)):
            failures.append("negative 2 accepted: evidence with 5 of 6 items")

        # Positive hardware fixture: an all-pass bench run validates.
        good = json.loads(json.dumps(evidence))
        good["mode"] = "hardware"
        good["hw_backed"] = True
        for record in good["records"]:
            record["mode"] = "hardware"
            record["hw_backed"] = True
            record["verdict"] = "pass"
        jitter = next(record for record in good["records"]
                      if record["id"] == "mcu_periph_dwt_wcet")
        jitter["measured"]["wcet_p99_us"] = 150
        jitter["jitter_histogram"].update({
            "min_us": 50, "p50_us": 100, "p95_us": 140, "p99_us": 150,
            "max_us": 200, "verdict": "pass",
            "bins": {
                "<=10": 0, "<=25": 0, "<=50": 1, "<=100": 4,
                "<=200": 5, "<=500": 0, "<=1000": 0, ">1000": 0,
            },
            "count": 10,
        })
        good_errors = schema_module.validate_evidence(good)
        if good_errors:
            failures.append(
                f"valid hardware pass evidence rejected: {good_errors}")

        # Negative 3: over-budget jitter marked pass (hardware record).
        over = json.loads(json.dumps(good))
        over_jitter = next(record for record in over["records"]
                           if record["id"] == "mcu_periph_dwt_wcet")
        over_jitter["measured"]["wcet_p99_us"] = 999
        over_jitter["jitter_histogram"].update({
            "p99_us": 999, "max_us": 999, "verdict": "pass",
        })
        over_errors = schema_module.validate_evidence(over)
        if not any("must be fail" in error or "contradicts" in error
                   for error in over_errors):
            failures.append("negative 3 accepted: over-budget jitter marked "
                            f"pass ({over_errors})")

        # Negative 4: measured wcet_p99_us differs from histogram p99_us.
        mismatch = json.loads(json.dumps(good))
        mismatch_jitter = next(record for record in mismatch["records"]
                               if record["id"] == "mcu_periph_dwt_wcet")
        mismatch_jitter["measured"]["wcet_p99_us"] = 120
        mismatch_errors = schema_module.validate_evidence(mismatch)
        if not any("must equal jitter_histogram.p99_us" in error
                   for error in mismatch_errors):
            failures.append("measured wcet_p99_us / histogram p99 mismatch "
                            f"accepted ({mismatch_errors})")

        # Negative 5: budget_exceeded contradicts max_us > budget_us.
        contradicted = json.loads(json.dumps(good))
        contradicted_jitter = next(
            record for record in contradicted["records"]
            if record["id"] == "mcu_periph_dwt_wcet")
        contradicted_jitter["verdict"] = "fail"
        contradicted_jitter["measured"]["wcet_p99_us"] = 150
        contradicted_jitter["jitter_histogram"].update({
            "p99_us": 150, "max_us": 300, "budget_exceeded": 0,
            "verdict": "fail",
        })
        contradicted_errors = schema_module.validate_evidence(contradicted)
        if not any("budget_exceeded" in error
                   for error in contradicted_errors):
            failures.append("budget_exceeded contradiction accepted "
                            f"({contradicted_errors})")

        # Hardwired pass evidence with a dry_run mode mismatch also rejects.
        mixed = json.loads(json.dumps(good))
        mixed["records"][0]["mode"] = "dry_run"
        mixed["records"][0]["hw_backed"] = False
        if not any("does not match evidence mode" in error
                   for error in schema_module.validate_evidence(mixed)):
            failures.append("mixed dry_run hardware evidence accepted")

        # End-to-end hardware mode: 99 samples <= 200 us plus one 300 us spike
        # keeps p99 under 250 but max_us over budget, so the mcu record must be
        # fail, the evidence must still be written and verify must pass it.
        def hook_cmd(payload: dict[str, Any]) -> str:
            script = "import json; print(json.dumps(" + repr(payload) + "))"
            parts = [sys.executable, "-c", script]
            return "[" + ", ".join(json.dumps(part) for part in parts) + "]"

        pass_measured = {
            "brownout_holdup": {"holdup_ms": 25, "save_ms": 8},
            "sleep_current_ua": {"sleep_ua": 4, "wake_ms": 0.5},
            "lse_css_failover": {"failover_ms": 0.5,
                                 "clock_fault_events": 2},
            "esam_hw_timing": {"apdu_roundtrip_ms": 20,
                               "timeout_detect_ms": 10},
            "mcu_periph_dwt_wcet": {"wcet_p99_us": 200,
                                    "crit_section_max_us": 10},
            "metrology_calibration": {"max_error_pct": 0.25,
                                      "eeprom_mismatch_bytes": 0},
        }
        spike_samples = [200] * 99 + [300]
        hook_lines = []
        for item_id, measured in pass_measured.items():
            payload: dict[str, Any] = {"measured": measured}
            if item_id == "mcu_periph_dwt_wcet":
                payload["samples_us"] = spike_samples
            hook_lines.append(f"{item_id} = {hook_cmd(payload)}")
        bench_path = tmp / "bench.toml"
        bench_path.write_text(
            "[bench]\n"
            "hardware_id = \"self-check-bench\"\n"
            "transport = \"serial\"\n"
            "instruments = [\"fixture\"]\n\n"
            "[hooks]\n" + "\n".join(hook_lines) + "\n",
            encoding="utf-8")
        hardware_path = tmp / "hardware-spike.json"
        spike = run_suite(root, ["--mode", "hardware", "--commit",
                                 SELF_CHECK_SHA, "--config", str(bench_path),
                                 "--output", str(hardware_path)])
        if spike.returncode != 1:
            failures.append(
                f"hardware spike scenario expected exit 1, got "
                f"{spike.returncode}: {spike.stderr.strip()}")
        if not hardware_path.is_file():
            failures.append("hardware spike scenario wrote no evidence file")
        else:
            spike_evidence = json.loads(
                hardware_path.read_text(encoding="utf-8"))
            spike_record = next(
                (record for record in spike_evidence["records"]
                 if record["id"] == "mcu_periph_dwt_wcet"), None)
            if spike_record is None or spike_record["verdict"] != "fail":
                failures.append(
                    "hardware spike scenario: mcu_periph_dwt_wcet record must "
                    "be fail when max_us exceeds the budget")
            spike_verify = run_suite(
                root, ["--verify-evidence", str(hardware_path)])
            if spike_verify.returncode != 0:
                failures.append("hardware spike evidence failed "
                                "--verify-evidence: "
                                f"{spike_verify.stderr.strip()}")
            if "hardware_pass=False" not in spike_verify.stdout:
                failures.append("hardware spike verify output did not report "
                                "hardware_pass=False")

        # Hardware mode without a config or with a missing hook must exit 2
        # and write no evidence file.
        no_config_path = tmp / "no-config.json"
        no_config = run_suite(root, ["--mode", "hardware", "--commit",
                                     SELF_CHECK_SHA, "--output",
                                     str(no_config_path)])
        if no_config.returncode != 2 or no_config_path.exists():
            failures.append("hardware without config must exit 2 and write "
                            f"nothing, got rc={no_config.returncode} "
                            f"exists={no_config_path.exists()}")
        partial_path = tmp / "partial-bench.toml"
        partial_path.write_text(
            "[bench]\n"
            "hardware_id = \"fixture\"\n"
            "transport = \"serial\"\n"
            "instruments = [\"fixture\"]\n\n"
            "[hooks]\n"
            "brownout_holdup = [\"true\"]\n",
            encoding="utf-8")
        partial_output = tmp / "partial.json"
        partial = run_suite(root, ["--mode", "hardware", "--commit",
                                   SELF_CHECK_SHA, "--config",
                                   str(partial_path), "--output",
                                   str(partial_output)])
        if partial.returncode != 2 or partial_output.exists():
            failures.append("hardware with missing hooks must exit 2 and "
                            f"write nothing, got rc={partial.returncode} "
                            f"exists={partial_output.exists()}")

        # Alignment fixture: one-to-one passes, orphan/missing/drift reject.
        def status_fixture(ids, status="pending_hil"):
            sub_items = []
            for item_id in ids:
                sub_items.append({
                    "item": schema_module.G5_ITEMS[item_id]["status_item"],
                    "reason": "fixture",
                    "status": status,
                })
            return {"gates": [{"id": "G5", "status": "pending_hil",
                               "sub_items": sub_items}]}

        aligned = status_fixture(EXPECTED_IDS)
        if g5_alignment_errors(aligned, schema_module):
            failures.append("alignment fixture rejected: "
                            f"{g5_alignment_errors(aligned, schema_module)}")
        orphan = status_fixture(EXPECTED_IDS)
        orphan["gates"][0]["sub_items"].append(
            {"item": "bench fixture extra", "status": "pending_hil"})
        if not any("orphan" in error for error in g5_alignment_errors(
                orphan, schema_module)):
            failures.append("orphan G5 sub_item accepted")
        missing = status_fixture(EXPECTED_IDS[:-1])
        if not any("missing sub_item" in error for error in g5_alignment_errors(
                missing, schema_module)):
            failures.append("missing G5 sub_item accepted")
        claimed = status_fixture(EXPECTED_IDS, status="pass")
        if not any("must stay pending_hil" in error
                   for error in g5_alignment_errors(claimed, schema_module)):
            failures.append("status.json G5 pass without hardware evidence "
                            "accepted")
        drift = status_fixture(EXPECTED_IDS)
        drift["gates"][0]["sub_items"][0]["item"] = "renamed bench item"
        if not g5_alignment_errors(drift, schema_module):
            failures.append("renamed G5 sub_item accepted")
        empty = schema_module.summarize_jitter_histogram([5, 10], 250)
        if empty["count"] != 2 or empty["verdict"] != "pass":
            failures.append(f"jitter summary fixture wrong: {empty}")
        try:
            schema_module.summarize_jitter_histogram([], 250)
        except schema_module.HilSchemaError:
            pass
        else:
            failures.append("empty jitter sample set accepted")
    return failures


def component_errors(root: Path) -> list[str]:
    errors: list[str] = []
    for relative in (JITTER_H, JITTER_C, JITTER_TEST, RUNBOOK, SCHEMA, SUITE):
        if not (root / relative).is_file():
            errors.append(f"{relative}: missing required HIL asset")
    if errors:
        return errors
    header = (root / JITTER_H).read_text(encoding="utf-8")
    source = (root / JITTER_C).read_text(encoding="utf-8")
    header_code = COMMENTS.sub(" ", header)
    source_code = COMMENTS.sub(" ", source)
    for token in ("ND_JITTER_HIST_BUCKETS 8u", "_Static_assert",
                  "nd_jitter_hist_init", "nd_jitter_hist_record",
                  "nd_jitter_hist_dump"):
        if token not in header:
            errors.append(f"{JITTER_H}: missing {token}")
    if HEAP.search(source_code):
        errors.append(f"{JITTER_C}: forbidden heap allocation")
    if FLOAT.search(header_code) or FLOAT.search(source_code):
        errors.append(f"{JITTER_C}: forbidden floating point in jitter histogram")
    if INDIRECT.search(header_code) or INDIRECT.search(source_code):
        errors.append(f"{JITTER_C}: forbidden indirect call or callback")
    for relative, text in ((JITTER_H, header), (JITTER_C, source)):
        if mutable_globals.mutable(text):
            errors.append(f"{relative}: mutable global(s) present")
    if "snprintf" in source_code:
        errors.append(f"{JITTER_C}: dump must use integer formatting, not "
                      "snprintf")
    module_cmake = (root / MODULE_CMAKE).read_text(encoding="utf-8")
    for name in ("nd_jitter_hist.h", "nd_jitter_hist.c"):
        if f"core.rt_timing components/core/rt_timing/{name}" not in module_cmake:
            errors.append(f"{MODULE_CMAKE}: core.rt_timing missing {name}")
    cmake = (root / CMAKELISTS).read_text(encoding="utf-8")
    if "test_jitter_hist" not in cmake or "nd_jitter_hist.c" not in cmake:
        errors.append(f"{CMAKELISTS}: test_jitter_hist not wired to "
                      "nd_jitter_hist.c")
    owners = (root / OWNERS).read_text(encoding="utf-8")
    if "nd-core|tests/unit/test_jitter_hist.c" not in owners:
        errors.append(f"{OWNERS}: missing nd-core|tests/unit/test_jitter_hist.c")
    runbook = (root / RUNBOOK).read_text(encoding="utf-8")
    for item_id in EXPECTED_IDS:
        if item_id not in runbook:
            errors.append(f"{RUNBOOK}: missing bench procedure for {item_id}")
    if "run_hil_suite.py" not in runbook or "--verify-evidence" not in runbook:
        errors.append(f"{RUNBOOK}: missing one-shot command and verify step")
    spec = (root / SPEC).read_text(encoding="utf-8")
    c59 = next((line for line in spec.splitlines()
                if line.startswith("| C59 |")), None)
    if c59 is None:
        errors.append(f"{SPEC}: missing C59 row")
    else:
        if "HIL-PENDING" not in c59:
            errors.append(f"{SPEC}: C59 must stay HIL-PENDING for real bench")
        if "抖动直方图" not in c59 or "nd_jitter_hist" not in c59:
            errors.append(f"{SPEC}: C59 missing the jitter histogram component")
    return errors


def suite_mode_errors(root: Path) -> list[str]:
    if not (root / ".git").exists():
        return []
    result = subprocess.run(
        ["git", "-C", str(root), "ls-files", "--stage", "--", SUITE.as_posix()],
        capture_output=True, text=True)
    if result.returncode != 0:
        return [f"git ls-files for {SUITE} failed: {result.stderr.strip()}"]
    if not result.stdout.strip():
        return [f"{SUITE}: not tracked in git; index mode must be 100755"]
    mode = result.stdout.split()[0]
    if mode != "100755":
        return [f"{SUITE}: git index mode {mode}, expected 100755 (+x)"]
    return []


def repo_errors(root: Path) -> list[str]:
    errors = component_errors(root)
    errors.extend(suite_mode_errors(root))
    status_path = root / STATUS
    if not status_path.is_file():
        errors.append(f"{STATUS}: missing status manifest")
    else:
        try:
            status = json.loads(status_path.read_text(encoding="utf-8"))
        except json.JSONDecodeError as error:
            errors.append(f"{STATUS}: cannot parse: {error}")
            status = None
        if status is not None:
            errors.extend(g5_alignment_errors(status, load_schema(root)))
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    root = args.root.resolve()
    failures = self_check(root)
    if failures:
        for failure in failures:
            print(f"hil-readiness self-check: {failure}", file=sys.stderr)
        return 1
    print("hil-readiness self-check ok: dry-run suite + verify pass; dry_run "
          "pass, missing G5 item, over-budget pass rejected; G5 alignment "
          "1:1 with status.json")
    errors = repo_errors(root)
    for error in errors:
        print(f"hil-readiness: {error}", file=sys.stderr)
    if errors:
        return 1
    status = json.loads((root / STATUS).read_text(encoding="utf-8"))
    gate = next(entry for entry in status["gates"] if entry["id"] == "G5")
    print(f"hil-readiness ok: 6 G5 bench items aligned 1:1 with "
          f"tests/hil/schema.py and status.json keeps G5 {gate['status']} "
          "(no hardware measurement claimed)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
