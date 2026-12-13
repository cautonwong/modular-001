#!/usr/bin/env python3
"""Ratchet the deterministic firmware_sim performance counters.

The host firmware simulation runs a fixed workload and emits exact integer
counters: EEPROM bus reads, main-loop passes and the parameter-table probe
iterations over every id in the table. A CRC-16 wall-clock median rides along
with a conservative noise ceiling. The checker runs the simulation five times,
requires the deterministic counters to be identical across runs, and fails
when any of them grows by even one or the CRC median exceeds its ceiling.

--update rewrites tools/perf_baseline.toml; a value that grows over the
previous baseline needs --allow-raise "<reason>", which lands in the file
header. self_check() runs on every invocation and proves a +1 regression, a
missing simulation binary and an over-noise CRC all fail closed.
"""
from __future__ import annotations

import argparse
import json
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

try:
    import tomllib
except ModuleNotFoundError:  # Python 3.10
    import tomli as tomllib

ROOT = Path(__file__).resolve().parents[2]
BASELINE = ROOT / "tools" / "perf_baseline.toml"
DEFAULT_SIM = ROOT / "build" / "ci-host" / "firmware_sim"
RUNS = 5
CYCLES = 600
START_TIME = "2026-01-01 00:00:00"
DETERMINISTIC = ("eeprom_reads", "passes", "param_probes_total", "param_ids",
                 "firmware_sim_pass_count")


def measure(sim: Path) -> dict:
    rows = []
    with tempfile.TemporaryDirectory(prefix="perf-baseline-") as workdir:
        for run in range(RUNS):
            work = Path(workdir) / str(run)
            work.mkdir()
            perf = work / "perf.json"
            command = [str(sim), "--cycles", str(CYCLES),
                       "--eeprom", str(work / "eeprom.bin"),
                       "--flash", str(work / "flash.bin"),
                       "--start-time", START_TIME,
                       "--perf-json", str(perf)]
            start = time.monotonic()
            subprocess.run(command, check=True, capture_output=True,
                           timeout=600)
            wall_ms = (time.monotonic() - start) * 1000.0
            row = json.loads(perf.read_text(encoding="utf-8"))
            row["sim_wall_ms"] = wall_ms
            rows.append(row)
    for key in DETERMINISTIC:
        values = {row.get(key) for row in rows}
        if len(values) != 1:
            raise SystemExit(f"perf baseline: {key} is not deterministic "
                             f"across runs: {sorted(values)}")
    measured = {key: rows[0][key] for key in DETERMINISTIC}
    measured["sg_report_eeprom_reads_per_pass"] = round(
        measured["eeprom_reads"] / measured["passes"], 6)
    measured["sg_param_lookup_probes_avg"] = round(
        measured["param_probes_total"] / measured["param_ids"], 6)
    measured["dl698_crc16_ns_per_128b"] = round(
        statistics.median(row["dl698_crc16_ns_per_128b"] for row in rows), 3)
    measured["sim_wall_ms"] = round(
        statistics.median(row["sim_wall_ms"] for row in rows), 3)
    return measured


def compare(measured: dict, baseline: dict) -> list[str]:
    errors = []
    expected = baseline.get("deterministic", {})
    for key in DETERMINISTIC:
        ceiling = expected.get(key)
        if ceiling is None:
            errors.append(f"baseline has no deterministic {key}; run --update")
        elif key == "passes" or key == "param_ids" or key == "firmware_sim_pass_count":
            if measured[key] != ceiling:
                errors.append(f"{key}: {measured[key]}, baseline {ceiling}")
        elif measured[key] > ceiling:
            errors.append(f"{key}: {measured[key]}, baseline {ceiling} "
                          "(a regression of even one fails)")
    crc = baseline.get("crc", {})
    crc_base = crc.get("dl698_crc16_ns_per_128b")
    noise = crc.get("noise_percent")
    if crc_base is None or noise is None:
        errors.append("baseline has no CRC guardrail; run --update")
    else:
        ceiling = crc_base * (1.0 + noise / 100.0)
        if measured["dl698_crc16_ns_per_128b"] > ceiling:
            errors.append(
                f"dl698_crc16_ns_per_128b: "
                f"{measured['dl698_crc16_ns_per_128b']} ns exceeds "
                f"{crc_base} + {noise:.0f}% ({ceiling:.1f} ns)")
    return errors


def load(path: Path = BASELINE) -> dict:
    if not path.is_file():
        return {}
    return tomllib.loads(path.read_text(encoding="utf-8"))


def render(measured: dict, reason: str | None, noise: float) -> str:
    lines = [
        "# firmware_sim deterministic performance baseline.",
        "# Deterministic counters are exact: any growth fails. The CRC median is",
        "# a wall-clock guardrail with a conservative noise ceiling.",
        "# Refresh with tools/checks/check_perf_baseline.py --update.",
    ]
    if reason:
        lines.append(f"# --allow-raise: {reason}")
    lines.append("[deterministic]")
    for key in DETERMINISTIC:
        lines.append(f"{key} = {measured[key]}")
    lines.append(f"sg_report_eeprom_reads_per_pass = "
                 f"{measured['sg_report_eeprom_reads_per_pass']}")
    lines.append(f"sg_param_lookup_probes_avg = "
                 f"{measured['sg_param_lookup_probes_avg']}")
    lines.append("[crc]")
    lines.append(f"noise_percent = {noise:g}")
    lines.append(f"dl698_crc16_ns_per_128b = "
                 f"{measured['dl698_crc16_ns_per_128b']}")
    lines.append("[visibility]")
    lines.append(f"sim_wall_ms = {measured['sim_wall_ms']}")
    return "\n".join(lines) + "\n"


def raised(measured: dict, baseline: dict) -> bool:
    expected = baseline.get("deterministic", {})
    for key in DETERMINISTIC:
        if key in ("passes", "param_ids", "firmware_sim_pass_count"):
            if expected.get(key) is not None \
                    and measured[key] != expected[key]:
                return True
        elif measured[key] > expected.get(key, -1):
            return True
    crc = baseline.get("crc", {}).get("dl698_crc16_ns_per_128b")
    return crc is not None \
        and measured["dl698_crc16_ns_per_128b"] > crc


def self_check() -> list[str]:
    failures = []
    baseline = {
        "deterministic": {"eeprom_reads": 21, "passes": 600,
                          "param_probes_total": 115215, "param_ids": 586,
                          "firmware_sim_pass_count": 600},
        "crc": {"noise_percent": 35.0, "dl698_crc16_ns_per_128b": 1000.0},
    }
    clean = {"eeprom_reads": 21, "passes": 600, "param_probes_total": 115215,
             "param_ids": 586, "firmware_sim_pass_count": 600,
             "dl698_crc16_ns_per_128b": 1200.0}
    if compare(clean, baseline):
        failures.append("self-check rejected a clean measurement")
    for key, bumped in (("eeprom_reads", 22), ("param_probes_total", 115216)):
        bad = dict(clean)
        bad[key] = bumped
        if not any(key in error for error in compare(bad, baseline)):
            failures.append(f"self-check accepted a {key} +1 regression")
    slow = dict(clean)
    slow["dl698_crc16_ns_per_128b"] = 1400.0
    if not any("dl698_crc16" in error for error in compare(slow, baseline)):
        failures.append("self-check accepted an over-noise CRC")
    fast = dict(clean)
    fast["dl698_crc16_ns_per_128b"] = 1300.0
    if compare(fast, baseline):
        failures.append("self-check rejected a CRC inside the noise ceiling")
    small = dict(clean)
    small["dl698_crc16_ns_per_128b"] = 1050.0
    if not raised(small, baseline):
        failures.append("self-check did not require --allow-raise on a +5% update")
    if compare(small, baseline):
        failures.append("self-check rejected a +5% CRC inside the check-mode noise")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sim", type=Path, default=DEFAULT_SIM)
    parser.add_argument("--update", action="store_true")
    parser.add_argument("--allow-raise", metavar="REASON")
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.allow_raise is not None and not args.update:
        parser.error("--allow-raise requires --update")

    failures = self_check()
    for failure in failures:
        print(f"perf baseline self-check: {failure}", file=sys.stderr)
    if failures:
        return 1
    if args.self_check:
        return 0
    if not args.sim.is_file():
        print(f"perf baseline: simulation binary missing: {args.sim}\n"
              "build tests/ (ci-host) or pass --sim", file=sys.stderr)
        return 1

    measured = measure(args.sim)
    print(f"sg_report_eeprom_reads_per_pass = "
          f"{measured['sg_report_eeprom_reads_per_pass']} "
          f"({measured['eeprom_reads']} reads / {measured['passes']} passes)")
    print(f"sg_param_lookup_probes_avg = "
          f"{measured['sg_param_lookup_probes_avg']} "
          f"({measured['param_probes_total']} probes / "
          f"{measured['param_ids']} ids)")
    print(f"dl698_crc16_ns_per_128b = {measured['dl698_crc16_ns_per_128b']}")
    print(f"firmware_sim_pass_count = {measured['firmware_sim_pass_count']}")
    print(f"sim_wall_ms = {measured['sim_wall_ms']}")

    baseline = load()
    if args.update:
        reason = args.allow_raise.strip() if args.allow_raise is not None else None
        if baseline and raised(measured, baseline) and not reason:
            print("perf baseline: the new measurement raises the baseline; "
                  "rerun with --update --allow-raise \"<reason>\"",
                  file=sys.stderr)
            return 1
        noise = baseline.get("crc", {}).get("noise_percent", 35.0)
        BASELINE.write_text(render(measured, reason, noise), encoding="utf-8")
        print(f"perf baseline updated: {BASELINE.relative_to(ROOT)}")
        return 0

    errors = compare(measured, baseline)
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    print("perf baseline ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
