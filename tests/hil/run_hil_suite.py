#!/usr/bin/env python3
"""G5 HIL bench suite entry point for the six status.json G5 bench items.

Modes:

* ``--mode dry-run --output <json>`` runs the whole capture, parsing and
  evidence pipeline against the deterministic 5/3/200 ms store timing model in
  ``tests/sim/store_timing_model.c``. Every record is tagged
  ``"mode": "dry_run"`` and ``"hw_backed": false`` and can never claim a
  hardware pass.
* ``--mode hardware --config <bench.toml> --output <json>`` drives the real
  bench through per-item hook commands declared in ``bench.toml``. Without a
  complete hardware configuration it fails closed and lists the instruments
  each item needs; it never fabricates hardware results.
* ``--verify-evidence <json>`` independently re-validates a bench evidence
  file: completeness of the six G5 items, limit comparison and the honesty
  red line (no dry_run record may pass, no hardware record may pass while over
  budget).
"""
from __future__ import annotations

import argparse
import json
import re
import shlex
import subprocess
import sys
from pathlib import Path
from typing import Any

try:
    import tomllib
except ModuleNotFoundError:  # Python 3.10
    import tomli as tomllib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
import schema as hil_schema  # noqa: E402

TIMING_HEADER = ROOT / "tests/sim/store_timing_model.h"
HOOK_TIMEOUT_S = 600
DRY_RUN_HARDWARE_ID = "dry-run-sim:stm32u5+mcxn947-store-timing"


class SuiteError(RuntimeError):
    """Fail-closed bench configuration or capture error."""


def resolve_commit(explicit: str | None) -> str:
    if explicit:
        if not hil_schema.COMMIT_SHA.match(explicit):
            raise SuiteError(
                f"--commit {explicit!r} must be 7-40 lowercase hex chars")
        return explicit
    try:
        output = subprocess.run(
            ["git", "-C", str(ROOT), "rev-parse", "HEAD"],
            capture_output=True, text=True, check=True)
    except (OSError, subprocess.CalledProcessError) as error:
        raise SuiteError(
            f"cannot resolve git HEAD for evidence: {error}") from error
    sha = output.stdout.strip()
    if not hil_schema.COMMIT_SHA.match(sha):
        raise SuiteError(f"git HEAD is not a commit sha: {sha!r}")
    return sha


def read_timing_model() -> dict[str, int]:
    """Parse the 5/3/200 ms store timing constants used by the sim model."""
    if not TIMING_HEADER.is_file():
        raise SuiteError(f"missing timing model header: {TIMING_HEADER}")
    text = TIMING_HEADER.read_text(encoding="utf-8")
    names = {
        "eeprom_page_write_ms": "SIM_STORE_EEPROM_PAGE_WRITE_MS",
        "nor_page_program_ms": "SIM_STORE_NOR_PAGE_PROGRAM_MS",
        "nor_sector_erase_ms": "SIM_STORE_NOR_SECTOR_ERASE_MS",
    }
    values: dict[str, int] = {}
    for key, macro in names.items():
        match = re.search(rf"#define\s+{macro}\s+(\d+)u?\b", text)
        if match is None:
            raise SuiteError(
                f"{TIMING_HEADER}: missing {macro}")
        values[key] = int(match.group(1))
    if (values["eeprom_page_write_ms"],
            values["nor_page_program_ms"],
            values["nor_sector_erase_ms"]) != (5, 3, 200):
        raise SuiteError(
            "store timing model drifted from the documented 5/3/200 ms "
            f"budget: {values}")
    return values


def dry_run_jitter_samples(count: int = 256) -> list[int]:
    """Deterministic LCG stimulus in [20, 240] us for the jitter pipeline."""
    samples: list[int] = []
    state = 0x12345678
    for _ in range(count):
        state = (state * 1103515245 + 12345) & 0x7FFFFFFF
        samples.append(20 + (state % 221))
    return samples


def record_skeleton(item_id: str, commit_sha: str, mode: str,
                    hw_backed: bool) -> dict[str, Any]:
    item = hil_schema.G5_ITEMS[item_id]
    return {
        "id": item_id,
        "title": item["title"],
        "hardware_id": "",
        "commit_sha": commit_sha,
        "mode": mode,
        "hw_backed": hw_backed,
        "measured": {},
        "limit": dict(item["limits"]),
        "verdict": "pending_hil",
        "instruments": list(item["instruments"]),
    }


def build_dry_run_evidence(commit: str) -> dict[str, Any]:
    timing = read_timing_model()
    eeprom_ms = timing["eeprom_page_write_ms"]
    nor_ms = timing["nor_page_program_ms"]
    records: list[dict[str, Any]] = []

    def add(item_id: str, measured: dict[str, Any], notes: str,
            extra: dict[str, Any] | None = None) -> None:
        record = record_skeleton(item_id, commit, "dry_run", False)
        record["hardware_id"] = DRY_RUN_HARDWARE_ID
        record["measured"] = measured
        record["verdict"] = "dry_run_ok"
        record["notes"] = notes
        if extra:
            record.update(extra)
        records.append(record)

    add("brownout_holdup",
        {"holdup_ms": 4 * eeprom_ms, "save_ms": 2 * eeprom_ms},
        "simulated hold-up window of 4 EEPROM page writes against a 2 page "
        "emergency save; no capacitor was measured")
    add("sleep_current_ua",
        {"sleep_ua": 4, "wake_ms": 1},
        "deterministic stimulus standing in for a source-meter reading")
    add("lse_css_failover",
        {"failover_ms": 1, "clock_fault_events": 1},
        "deterministic stimulus standing in for a crystal short-circuit run")
    add("esam_hw_timing",
        {"apdu_roundtrip_ms": 6 * nor_ms,
         "timeout_detect_ms": 5 * eeprom_ms},
        "simulated SPI transaction timing derived from the NOR page program "
        "constant; no ESAM part was driven")
    samples = dry_run_jitter_samples()
    histogram = hil_schema.summarize_jitter_histogram(
        samples, hil_schema.G5_ITEMS["mcu_periph_dwt_wcet"]["limits"]
        ["wcet_p99_us"])
    add("mcu_periph_dwt_wcet",
        {"wcet_p99_us": histogram["p99_us"],
         "crit_section_max_us": 8 * eeprom_ms},
        "deterministic 256-sample LCG jitter stimulus summarized through "
        "schema.summarize_jitter_histogram",
        {"jitter_histogram": histogram})
    add("metrology_calibration",
        {"max_error_pct": 0.25, "eeprom_mismatch_bytes": 0},
        "deterministic stimulus standing in for a meter bench calibration")
    return {
        "schema": hil_schema.SCHEMA_VERSION,
        "mode": "dry_run",
        "hw_backed": False,
        "commit_sha": commit,
        "generated_by": "tests/hil/run_hil_suite.py --mode dry-run",
        "bench": {
            "sim_timing_model": "tests/sim/store_timing_model.c",
            "eeprom_page_write_ms": timing["eeprom_page_write_ms"],
            "nor_page_program_ms": timing["nor_page_program_ms"],
            "nor_sector_erase_ms": timing["nor_sector_erase_ms"],
        },
        "records": records,
    }


BENCH_KEYS = {
    "hardware_id": "non-empty bench hardware identifier",
    "transport": "one of serial, rtt, probe",
    "instruments": "list of attached bench instrument descriptions",
    "hook_timeout_s": "optional per-hook timeout in seconds (default 600)",
}


def load_bench_config(path: Path) -> dict[str, Any]:
    if not path.is_file():
        raise SuiteError(f"hardware mode requires a bench config: {path}")
    try:
        data = tomllib.loads(path.read_text(encoding="utf-8"))
    except (tomllib.TOMLDecodeError, OSError) as error:
        raise SuiteError(f"cannot parse {path}: {error}") from error
    bench = data.get("bench")
    if not isinstance(bench, dict):
        raise SuiteError(f"{path}: missing [bench] table")
    hardware_id = bench.get("hardware_id")
    if not isinstance(hardware_id, str) or not hardware_id.strip():
        raise SuiteError(f"{path}: bench.hardware_id must be a non-empty string")
    transport = bench.get("transport")
    if transport not in ("serial", "rtt", "probe"):
        raise SuiteError(f"{path}: bench.transport must be serial, rtt or probe")
    instruments = bench.get("instruments")
    if (not isinstance(instruments, list)
            or any(not isinstance(item, str) or not item.strip()
                   for item in instruments)):
        raise SuiteError(
            f"{path}: bench.instruments must be a list of instrument strings")
    timeout = bench.get("hook_timeout_s", HOOK_TIMEOUT_S)
    if isinstance(timeout, bool) or not isinstance(timeout, int) or timeout <= 0:
        raise SuiteError(f"{path}: bench.hook_timeout_s must be a positive int")
    hooks = data.get("hooks")
    if not isinstance(hooks, dict):
        raise SuiteError(f"{path}: missing [hooks] table")
    missing = []
    for item_id in hil_schema.G5_IDS:
        command = hooks.get(item_id)
        if not isinstance(command, (str, list)) or not command:
            missing.append(item_id)
    if missing:
        details = []
        for item_id in missing:
            instruments_needed = ", ".join(
                hil_schema.G5_ITEMS[item_id]["instruments"])
            details.append(f"  {item_id}: needs {instruments_needed}")
        raise SuiteError(
            f"{path}: missing [hooks] entries for {', '.join(missing)}; "
            "hardware mode fails closed until every G5 item has a real bench "
            "hook:\n" + "\n".join(details))
    return {"bench": bench, "hooks": hooks, "timeout": timeout}


def hook_argv(command: str | list[str]) -> list[str]:
    if isinstance(command, str):
        argv = shlex.split(command)
    else:
        argv = [str(part) for part in command]
    if not argv:
        raise SuiteError("empty bench hook command")
    return argv


def run_hook(item_id: str, command: str | list[str],
             timeout: int) -> dict[str, Any]:
    argv = hook_argv(command)
    try:
        result = subprocess.run(argv, capture_output=True, text=True,
                                timeout=timeout, cwd=ROOT)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise SuiteError(f"{item_id}: bench hook failed to run: {error}") from error
    if result.returncode != 0:
        raise SuiteError(
            f"{item_id}: bench hook exited {result.returncode}: "
            f"{result.stderr.strip()[:400]}")
    try:
        payload = json.loads(result.stdout)
    except json.JSONDecodeError as error:
        raise SuiteError(
            f"{item_id}: bench hook did not print JSON: {error}") from error
    if not isinstance(payload, dict):
        raise SuiteError(f"{item_id}: bench hook JSON must be an object")
    return payload


def build_hardware_evidence(config_path: Path,
                            commit: str) -> dict[str, Any]:
    config = load_bench_config(config_path)
    bench = config["bench"]
    hooks = config["hooks"]
    timeout = config["timeout"]
    hardware_id = bench["hardware_id"]
    records: list[dict[str, Any]] = []
    for item_id in hil_schema.G5_IDS:
        item = hil_schema.G5_ITEMS[item_id]
        payload = run_hook(item_id, hooks[item_id], timeout)
        measured = payload.get("measured")
        if not isinstance(measured, dict) or set(measured) != set(
                item["metrics"]):
            raise SuiteError(
                f"{item_id}: hook measured keys must be "
                f"{list(item['metrics'])}, got "
                f"{list(measured) if isinstance(measured, dict) else measured!r}")
        for metric, value in measured.items():
            if not hil_schema.is_number(value):
                raise SuiteError(
                    f"{item_id}: hook measured.{metric} must be a number")
        record = record_skeleton(item_id, commit, "hardware", True)
        record["hardware_id"] = hardware_id
        record["measured"] = measured
        violations = hil_schema.compare_metrics(item_id, measured,
                                                item["limits"])
        verdict = "fail" if violations else "pass"
        if item_id == hil_schema.JITTER_RECORD_ID:
            samples = payload.get("samples_us")
            if not isinstance(samples, list) or not samples:
                raise SuiteError(
                    f"{item_id}: hook must return samples_us for the jitter "
                    "histogram evidence")
            histogram = hil_schema.summarize_jitter_histogram(
                samples, item["limits"]["wcet_p99_us"])
            if histogram["p99_us"] != measured["wcet_p99_us"]:
                raise SuiteError(
                    f"{item_id}: measured.wcet_p99_us "
                    f"{measured['wcet_p99_us']!r} must equal "
                    f"jitter_histogram.p99_us {histogram['p99_us']!r}")
            record["jitter_histogram"] = histogram
            if histogram["verdict"] != "pass":
                verdict = "fail"
        record["verdict"] = verdict
        records.append(record)
    return {
        "schema": hil_schema.SCHEMA_VERSION,
        "mode": "hardware",
        "hw_backed": True,
        "commit_sha": commit,
        "generated_by": "tests/hil/run_hil_suite.py --mode hardware",
        "bench": {
            "config": str(config_path),
            "hardware_id": hardware_id,
            "transport": bench["transport"],
            "instruments": list(bench["instruments"]),
        },
        "records": records,
    }


def write_evidence(path: Path, evidence: dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(
        json.dumps(evidence, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8")


def verify_evidence(path: Path) -> tuple[int, dict[str, Any] | None]:
    if not path.is_file():
        print(f"hil-suite: evidence file not found: {path}", file=sys.stderr)
        return 2, None
    try:
        evidence = json.loads(path.read_text(encoding="utf-8"))
    except (json.JSONDecodeError, OSError) as error:
        print(f"hil-suite: cannot parse evidence {path}: {error}",
              file=sys.stderr)
        return 1, None
    problems = hil_schema.validate_evidence(evidence)
    for problem in problems:
        print(f"hil-suite: {problem}", file=sys.stderr)
    if problems:
        return 1, None
    summary = hil_schema.evidence_summary(evidence)
    print(f"hil-suite: evidence valid: schema={summary['schema']} "
          f"mode={summary['mode']} hw_backed={summary['hw_backed']} "
          f"items={summary['items']} hardware_pass={summary['hardware_pass']}")
    for item_id in hil_schema.G5_IDS:
        print(f"hil-suite:   {item_id}: {summary['verdicts'][item_id]}")
    if summary["mode"] == "dry_run":
        print("hil-suite: dry-run evidence is pipeline validation only; G5 "
              "stays pending_hil until a hardware run passes")
    return 0, summary


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--mode", choices=("dry-run", "hardware"))
    parser.add_argument("--output", type=Path)
    parser.add_argument("--config", type=Path)
    parser.add_argument("--verify-evidence", type=Path)
    parser.add_argument("--commit")
    args = parser.parse_args(argv)

    if args.verify_evidence is not None:
        code, _ = verify_evidence(args.verify_evidence)
        return code
    if args.mode is None:
        parser.error("either --mode or --verify-evidence is required")
    if args.output is None:
        parser.error("--output is required in suite mode")
    try:
        commit = resolve_commit(args.commit)
        if args.mode == "dry-run":
            if args.config is not None:
                parser.error("--config is only valid with --mode hardware")
            evidence = build_dry_run_evidence(commit)
        else:
            if args.config is None:
                raise SuiteError(
                    "--mode hardware requires --config <bench.toml>; the six "
                    "G5 items need a physical bench and their instruments: "
                    + "; ".join(
                        f"{item_id} ({', '.join(item['instruments'])})"
                        for item_id, item in hil_schema.G5_ITEMS.items()))
            evidence = build_hardware_evidence(args.config, commit)
    except (SuiteError, hil_schema.HilSchemaError) as error:
        print(f"hil-suite: {error}", file=sys.stderr)
        return 2
    problems = hil_schema.validate_evidence(evidence)
    if problems:
        for problem in problems:
            print(f"hil-suite: {problem}", file=sys.stderr)
        print("hil-suite: refusing to write invalid evidence", file=sys.stderr)
        return 1
    write_evidence(args.output, evidence)
    summary = hil_schema.evidence_summary(evidence)
    print(f"hil-suite: wrote {args.output} mode={args.mode} "
          f"hw_backed={evidence['hw_backed']} items={summary['items']} "
          f"hardware_pass={summary['hardware_pass']}")
    if args.mode == "hardware" and not summary["hardware_pass"]:
        failing = [item_id for item_id in hil_schema.G5_IDS
                   if summary["verdicts"][item_id] != "pass"]
        print(f"hil-suite: hardware verdict fail on {', '.join(failing)}",
              file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
