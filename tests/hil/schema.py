#!/usr/bin/env python3
"""G5 hardware-in-the-loop evidence schema, honesty rules and jitter summary.

The six G5 bench items in ``status.json`` stay ``pending_hil`` until a real
bench produces hardware evidence. This module is the single validator every
bench artefact passes through, so a dry-run simulation can never be mistaken
for a physical measurement:

* a record with ``mode == "dry_run"`` may only carry ``dry_run_ok`` or
  ``pending_hil``, never ``pass``;
* a ``hardware`` record whose measured value violates its limit must be
  ``fail``;
* ``hw_backed`` must be false for dry-run and true for hardware records;
* the evidence must contain all six G5 ids exactly once;
* the mcu_periph_dwt_wcet record must embed a consistent jitter histogram.

``summarize_jitter_histogram`` is the software half of release gate C59: it
computes nearest-rank p50/p95/p99 plus the 8-bucket histogram shared with the
C component ``components/core/rt_timing/nd_jitter_hist.c``.
"""
from __future__ import annotations

import math
import re
from typing import Any, Iterable

SCHEMA_VERSION = "nd-hil-evidence-v1"
EVIDENCE_MODES = ("dry_run", "hardware")
RECORD_VERDICTS = ("pass", "fail", "pending_hil", "dry_run_ok")
COMMIT_SHA = re.compile(r"^[0-9a-f]{7,40}$")

JITTER_BUCKET_EDGES_US = (10, 25, 50, 100, 200, 500, 1000)
JITTER_BUCKET_LABELS = ("<=10", "<=25", "<=50", "<=100", "<=200", "<=500",
                        "<=1000", ">1000")
JITTER_RECORD_ID = "mcu_periph_dwt_wcet"

# status_item is the exact `item` string of the matching status.json G5
# sub_item; check_hil_readiness.py enforces the 1:1 mapping.
G5_ITEMS: dict[str, dict[str, Any]] = {
    "brownout_holdup": {
        "title": "Brownout hold-up window",
        "status_item": "brownout hold-up ms",
        "metrics": {"holdup_ms": "min", "save_ms": "max"},
        "limits": {"holdup_ms": 20, "save_ms": 10},
        "instruments": ("programmable power supply",
                        "oscilloscope on VDD and MCU reset"),
    },
    "sleep_current_ua": {
        "title": "Deep-sleep microamp current",
        "status_item": "sleep µA",
        "metrics": {"sleep_ua": "max", "wake_ms": "max"},
        "limits": {"sleep_ua": 5, "wake_ms": 1},
        "instruments": ("microamp-capable source meter",
                        "wake GPIO probe"),
    },
    "lse_css_failover": {
        "title": "LSE/CSS oscillator failover",
        "status_item": "LSE/CSS clock failover",
        "metrics": {"failover_ms": "max", "clock_fault_events": "min"},
        "limits": {"failover_ms": 1, "clock_fault_events": 1},
        "instruments": ("32.768 kHz crystal shorting jig",
                        "serial or RTT event log"),
    },
    "esam_hw_timing": {
        "title": "ESAM hardware timing",
        "status_item": "ESAM silicon timing",
        "metrics": {"apdu_roundtrip_ms": "max", "timeout_detect_ms": "max"},
        "limits": {"apdu_roundtrip_ms": 200, "timeout_detect_ms": 50},
        "instruments": ("real ESAM part on the bench SPI bus",
                        "logic analyser on SPI CS/SCK"),
    },
    "mcu_periph_dwt_wcet": {
        "title": "STM32U5 / MCXN947 peripherals and DWT/WCET jitter",
        "status_item": "STM32U5/MCXN947 silicon peripherals",
        "metrics": {"wcet_p99_us": "max", "crit_section_max_us": "max"},
        "limits": {"wcet_p99_us": 250, "crit_section_max_us": 40},
        "instruments": ("STM32U5 and MCXN947 boards",
                        "SWD probe with DWT CYCCNT or RV32 mcycle"),
    },
    "metrology_calibration": {
        "title": "Metrology bench calibration",
        "status_item": "metrology bench calibration",
        "metrics": {"max_error_pct": "max", "eeprom_mismatch_bytes": "max"},
        "limits": {"max_error_pct": 0.5, "eeprom_mismatch_bytes": 0},
        "instruments": ("meter test bench", "172 B EEPROM fixture"),
    },
}
G5_IDS = tuple(G5_ITEMS)


class HilSchemaError(ValueError):
    """Raised when evidence cannot be summarized or validated honestly."""


def is_number(value: Any) -> bool:
    return (isinstance(value, (int, float)) and not isinstance(value, bool)
            and math.isfinite(value))


def _percentile(ordered: list[Any], pct: float) -> Any:
    count = len(ordered)
    rank = math.ceil(pct / 100.0 * count)
    index = min(max(rank - 1, 0), count - 1)
    return ordered[index]


def jitter_bucket_label(elapsed_us: int) -> str:
    for edge, label in zip(JITTER_BUCKET_EDGES_US, JITTER_BUCKET_LABELS):
        if elapsed_us <= edge:
            return label
    return JITTER_BUCKET_LABELS[-1]


def summarize_jitter_histogram(samples_us: Iterable[Any],
                               budget_us: Any) -> dict[str, Any]:
    """Summarize microsecond jitter samples against a latency budget.

    Percentiles are nearest-rank over the sorted samples. The verdict is
    ``fail`` when ``max_us`` or ``p99_us`` exceeds ``budget_us`` for any other
    reason than an honest empty sample set, which is rejected outright.
    """
    if not is_number(budget_us) or budget_us <= 0:
        raise HilSchemaError("budget_us must be a positive number")
    samples: list[int] = []
    for raw in samples_us:
        if not is_number(raw) or raw < 0 or int(raw) != raw:
            raise HilSchemaError(
                f"jitter sample must be a non-negative integer microsecond "
                f"value, got {raw!r}")
        samples.append(int(raw))
    if not samples:
        raise HilSchemaError("jitter histogram requires at least one sample")
    ordered = sorted(samples)
    bins = {label: 0 for label in JITTER_BUCKET_LABELS}
    for value in samples:
        bins[jitter_bucket_label(value)] += 1
    budget = int(budget_us) if int(budget_us) == budget_us else budget_us
    p99 = _percentile(ordered, 99.0)
    max_us = ordered[-1]
    exceeded = sum(1 for value in samples if value > budget_us)
    return {
        "count": len(samples),
        "min_us": ordered[0],
        "p50_us": _percentile(ordered, 50.0),
        "p95_us": _percentile(ordered, 95.0),
        "p99_us": p99,
        "max_us": max_us,
        "budget_us": budget,
        "bins": bins,
        "budget_exceeded": exceeded,
        "verdict": "fail" if (max_us > budget_us or p99 > budget_us)
        else "pass",
    }


JITTER_HIST_FIELDS = ("count", "min_us", "p50_us", "p95_us", "p99_us",
                      "max_us", "budget_us", "bins", "budget_exceeded",
                      "verdict")


def validate_jitter_histogram(histogram: Any) -> list[str]:
    errors: list[str] = []
    if not isinstance(histogram, dict):
        return ["jitter_histogram must be an object"]
    for field in JITTER_HIST_FIELDS:
        if field not in histogram:
            errors.append(f"jitter_histogram missing {field}")
    if errors:
        return errors
    for field in ("count", "min_us", "p50_us", "p95_us", "p99_us", "max_us",
                  "budget_us", "budget_exceeded"):
        if not is_number(histogram[field]) or histogram[field] < 0:
            errors.append(f"jitter_histogram.{field} must be non-negative")
    if errors:
        return errors
    if histogram["count"] < 1:
        errors.append("jitter_histogram.count must be at least 1")
    if histogram["budget_us"] <= 0:
        errors.append("jitter_histogram.budget_us must be positive")
    if not isinstance(histogram["count"], int) or isinstance(
            histogram["count"], bool):
        errors.append("jitter_histogram.count must be an integer")
    exceeded = histogram["budget_exceeded"]
    if not isinstance(exceeded, int) or isinstance(exceeded, bool):
        errors.append("jitter_histogram.budget_exceeded must be an integer")
    elif exceeded < 0 or exceeded > histogram["count"]:
        errors.append(
            "jitter_histogram.budget_exceeded must be within 0..count")
    elif (histogram["max_us"] > histogram["budget_us"]) != (exceeded > 0):
        errors.append(
            "jitter_histogram.budget_exceeded contradicts max_us against "
            "budget_us")
    if histogram["min_us"] > histogram["p50_us"] \
            or histogram["p50_us"] > histogram["p95_us"] \
            or histogram["p95_us"] > histogram["p99_us"] \
            or histogram["p99_us"] > histogram["max_us"]:
        errors.append("jitter_histogram percentiles are not ordered")
    bins = histogram["bins"]
    if not isinstance(bins, dict) or tuple(bins) != JITTER_BUCKET_LABELS:
        errors.append("jitter_histogram.bins must carry the 8 bucket labels "
                      + ",".join(JITTER_BUCKET_LABELS))
    else:
        for label, value in bins.items():
            if not isinstance(value, int) or isinstance(value, bool) \
                    or value < 0:
                errors.append(f"jitter_histogram.bins[{label}] must be a "
                              "non-negative integer")
        if not errors and sum(bins.values()) != histogram["count"]:
            errors.append("jitter_histogram.bins do not sum to count")
        if not errors and histogram["count"] > 0:
            bounds = (
                (0, 10), (11, 25), (26, 50), (51, 100),
                (101, 200), (201, 500), (501, 1000), (1001, None),
            )
            nonzero = [
                bounds[idx] for idx, label in enumerate(JITTER_BUCKET_LABELS)
                if bins[label] > 0
            ]
            lo_min, lo_max = nonzero[0]
            hi_min, hi_max = nonzero[-1]
            if histogram["min_us"] < lo_min or (
                    lo_max is not None and histogram["min_us"] > lo_max):
                errors.append("jitter_histogram.min_us disagrees with lowest "
                              "non-empty bin")
            if histogram["max_us"] < hi_min or (
                    hi_max is not None and histogram["max_us"] > hi_max):
                errors.append("jitter_histogram.max_us disagrees with highest "
                              "non-empty bin")
    if not errors:
        expected = "fail" if (
            histogram["max_us"] > histogram["budget_us"]
            or histogram["p99_us"] > histogram["budget_us"]) else "pass"
        if histogram["verdict"] != expected:
            errors.append(
                f"jitter_histogram.verdict {histogram['verdict']!r} "
                f"contradicts max/p99 against budget ({expected!r}); "
                "over-budget jitter must be fail")
    return errors


def compare_metrics(item_id: str, measured: dict[str, Any],
                    limits: dict[str, Any]) -> list[str]:
    """Return the metrics that violate their limit for one G5 item."""
    item = G5_ITEMS[item_id]
    violations = []
    for metric, direction in item["metrics"].items():
        value = measured[metric]
        limit = limits[metric]
        if direction == "min":
            if value < limit:
                violations.append(metric)
        else:
            if value > limit:
                violations.append(metric)
    return violations


def validate_record(record: Any) -> list[str]:
    errors: list[str] = []
    if not isinstance(record, dict):
        return ["record must be an object"]
    item_id = record.get("id")
    if item_id not in G5_ITEMS:
        errors.append(f"unknown or missing G5 id {item_id!r}")
        return errors
    item = G5_ITEMS[item_id]
    label = item_id
    hardware_id = record.get("hardware_id")
    if not isinstance(hardware_id, str) or not hardware_id.strip():
        errors.append(f"{label}: hardware_id must be a non-empty string")
    commit_sha = record.get("commit_sha")
    if not isinstance(commit_sha, str) or not COMMIT_SHA.match(commit_sha):
        errors.append(f"{label}: commit_sha must be 7-40 lowercase hex chars")
    mode = record.get("mode")
    if mode not in EVIDENCE_MODES:
        errors.append(f"{label}: mode must be one of {EVIDENCE_MODES}")
        return errors
    hw_backed = record.get("hw_backed")
    if not isinstance(hw_backed, bool):
        errors.append(f"{label}: hw_backed must be a boolean")
    elif mode == "dry_run" and hw_backed:
        errors.append(f"{label}: dry_run record must have hw_backed false")
    elif mode == "hardware" and not hw_backed:
        errors.append(f"{label}: hardware record must have hw_backed true")
    measured = record.get("measured")
    limits = record.get("limit")
    if not isinstance(measured, dict):
        errors.append(f"{label}: measured must be an object")
        return errors
    if not isinstance(limits, dict):
        errors.append(f"{label}: limit must be an object")
        return errors
    expected_metrics = tuple(item["metrics"])
    key_errors: list[str] = []
    for field, source in (("measured", measured), ("limit", limits)):
        if set(source) != set(expected_metrics):
            key_errors.append(f"{label}: {field} keys must be "
                              f"{list(expected_metrics)}")
        for metric in expected_metrics:
            if metric in source and not is_number(source[metric]):
                key_errors.append(f"{label}: {field}.{metric} must be a "
                                  "number")
    if key_errors:
        return errors + key_errors
    for metric, limit in item["limits"].items():
        if limits[metric] != limit:
            errors.append(f"{label}: limit.{metric} {limits[metric]!r} differs "
                          f"from the fixed gate {limit!r}; the bench threshold "
                          "is not negotiable")
    verdict = record.get("verdict")
    if verdict not in RECORD_VERDICTS:
        errors.append(f"{label}: verdict must be one of {RECORD_VERDICTS}")
        return errors
    violations = compare_metrics(item_id, measured, item["limits"])
    if mode == "dry_run":
        if verdict == "pass":
            errors.append(f"{label}: honesty red line violated, a dry_run "
                          "record can never claim hardware pass")
        elif verdict not in ("dry_run_ok", "pending_hil"):
            errors.append(f"{label}: dry_run verdict must be dry_run_ok or "
                          "pending_hil, got " + repr(verdict))
    else:
        if violations and verdict != "fail":
            errors.append(
                f"{label}: measured exceeds limit on {violations}, hardware "
                f"verdict must be fail not {verdict!r}")
        if verdict == "dry_run_ok":
            errors.append(f"{label}: hardware record cannot use dry_run_ok")
    if item_id == JITTER_RECORD_ID:
        if "jitter_histogram" not in record:
            errors.append(f"{label}: missing jitter_histogram evidence")
        else:
            histogram = record["jitter_histogram"]
            hist_errors = validate_jitter_histogram(histogram)
            errors.extend(f"{label}: {error}" for error in hist_errors)
            if not hist_errors and verdict == "pass":
                if histogram["verdict"] != "pass":
                    errors.append(f"{label}: verdict pass contradicts an "
                                  "over-budget jitter histogram")
            if not hist_errors and histogram["budget_us"] != \
                    item["limits"]["wcet_p99_us"]:
                errors.append(f"{label}: jitter_histogram.budget_us must equal "
                              "the wcet_p99_us gate")
            if not hist_errors and histogram["p99_us"] != \
                    measured["wcet_p99_us"]:
                errors.append(
                    f"{label}: measured.wcet_p99_us "
                    f"{measured['wcet_p99_us']!r} must equal "
                    f"jitter_histogram.p99_us {histogram['p99_us']!r}")
    return errors


def validate_evidence(evidence: Any) -> list[str]:
    errors: list[str] = []
    if not isinstance(evidence, dict):
        return ["evidence must be a JSON object"]
    if evidence.get("schema") != SCHEMA_VERSION:
        errors.append(f"evidence.schema must be {SCHEMA_VERSION!r}")
    mode = evidence.get("mode")
    if mode not in EVIDENCE_MODES:
        errors.append(f"evidence.mode must be one of {EVIDENCE_MODES}")
    hw_backed = evidence.get("hw_backed")
    if not isinstance(hw_backed, bool):
        errors.append("evidence.hw_backed must be a boolean")
    elif mode == "dry_run" and hw_backed:
        errors.append("evidence: dry_run evidence must have hw_backed false")
    elif mode == "hardware" and not hw_backed:
        errors.append("evidence: hardware evidence must have hw_backed true")
    commit_sha = evidence.get("commit_sha")
    if not isinstance(commit_sha, str) or not COMMIT_SHA.match(commit_sha):
        errors.append("evidence.commit_sha must be 7-40 lowercase hex chars")
    records = evidence.get("records")
    if not isinstance(records, list):
        errors.append("evidence.records must be a list")
        return errors
    seen: dict[str, int] = {}
    for record in records:
        record_errors = validate_record(record)
        errors.extend(record_errors)
        if not isinstance(record, dict):
            continue
        item_id = record.get("id")
        if item_id in G5_ITEMS:
            seen[item_id] = seen.get(item_id, 0) + 1
        if record.get("mode") != mode:
            errors.append(f"{item_id}: record mode {record.get('mode')!r} "
                          f"does not match evidence mode {mode!r}")
        if record.get("commit_sha") != commit_sha:
            errors.append(f"{item_id}: record commit_sha differs from "
                          "evidence.commit_sha")
    for item_id in G5_IDS:
        if item_id not in seen:
            errors.append(f"missing required G5 item: {item_id}")
        elif seen[item_id] > 1:
            errors.append(f"duplicate G5 item: {item_id}")
    for item_id in sorted(seen):
        if item_id not in G5_ITEMS:
            errors.append(f"unexpected G5 item: {item_id}")
    return errors


def evidence_summary(evidence: dict[str, Any]) -> dict[str, Any]:
    records = evidence.get("records", [])
    verdicts = {record.get("id"): record.get("verdict")
                for record in records if isinstance(record, dict)}
    mode = evidence.get("mode")
    hardware_pass = (mode == "hardware"
                     and all(verdicts.get(item_id) == "pass"
                             for item_id in G5_IDS))
    return {
        "schema": evidence.get("schema"),
        "mode": mode,
        "hw_backed": evidence.get("hw_backed"),
        "commit_sha": evidence.get("commit_sha"),
        "items": len(records),
        "verdicts": verdicts,
        "hardware_pass": hardware_pass,
    }


if __name__ == "__main__":
    import json
    import sys

    if len(sys.argv) != 2:
        print("usage: schema.py <evidence.json>", file=sys.stderr)
        raise SystemExit(2)
    with open(sys.argv[1], encoding="utf-8") as handle:
        loaded = json.load(handle)
    problems = validate_evidence(loaded)
    for problem in problems:
        print(f"hil-schema: {problem}", file=sys.stderr)
    if problems:
        raise SystemExit(1)
    print(json.dumps(evidence_summary(loaded), indent=1, ensure_ascii=False))
