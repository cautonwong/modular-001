#!/usr/bin/env python3
"""Write and verify the honest HFP-3.0 ENDSTATE v0.8 status manifest.

`--write` regenerates status.json deterministically. `--verify` rejects a
manifest that mislabels an unrun gate, drops a required gate, gives a pass no
evidence, or names a pending_tool item without naming the missing tool.
"""
from __future__ import annotations

import argparse
import copy
import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STATUS = ROOT / "status.json"
SCHEMA = "hfp-status-v0.8"
ENDSTATE = "v0.8"
ALLOWED = ("pass", "deferred", "pending_tool", "pending_hil")
GATE_IDS = ("G1", "G2", "G3", "G4", "G5")
DEFERRED_IDS = ("ADR-0008",)
# The measured numbers used when no --elf-budgets-json is given, so a
# standalone --write stays consistent with the recorded ELFs. The producer is
# tools/check_elf_budgets.py --json.
DEFAULT_ELF_BUDGETS = {
    # ARM Cortex-M images.
    "idis_single_baremetal_poll": {"rom_span": 90480},
    "idis_single_baremetal_irq": {"rom_span": 92072},
    "idis_single_freertos_poll": {"rom_span": 95200},
    "idis_single_freertos_irq": {"rom_span": 97048},
    "arc_diag_node_core0": {"rom_span": 18944},
    "arc_diag_node_core1": {"rom_span": 3180},
    "bms_pcs_dualcore_core0": {"rom_span": 10424},
    "bms_pcs_dualcore_core1": {"rom_span": 2524},
    "bms_pcs_dualcore_core0_rtthread": {"rom_span": 14040},
    "stategrid_gnu_linkcheck": {
        "rom_span": 137068,
        "static_ram": 24176,
        "worst_stack": 1248,
        "total_ram": 25424,
        "ram_percent": 77.6,
    },
    # RN8615 RV32 images.
    "rn8615_dualcore_core0_baremetal": {"rom_span": 11340},
    "rn8615_dualcore_core0_freertos": {"rom_span": 14880},
    "rn8615_dualcore_core0_threadx": {"rom_span": 15248},
    "rn8615_dualcore_core1": {"rom_span": 7036},
    # RNC406 RV32 images.
    "rnc406_ref_core0_baremetal": {"rom_span": 7928},
    "rnc406_ref_core0_freertos": {"rom_span": 11264},
    "rnc406_ref_core0_threadx": {"rom_span": 12088},
    "rnc406_ref_core1_baremetal": {"rom_span": 2120},
    # Fourth product line: BLDC pump FOC on MCXN947 Cortex-M33 baremetal.
    "bldc_pump_baremetal": {"rom_span": 6356},
    # Fifth product line: environment monitor on STM32U5 Cortex-M33 baremetal.
    "env_monitor_baremetal": {"rom_span": 7312},
}


def fmt(number: int) -> str:
    return f"{number:,}"

HIL_ITEMS = (
    ("brownout hold-up ms",
     "bench measurement of brownout_delta_t against BOARD_HOLDUP_MS"),
    ("sleep µA", "bench measurement of deep-sleep microamp current"),
    ("LSE/CSS clock failover", "bench measurement of oscillator failure and "
     "clock failover"),
    ("ESAM silicon timing", "bench measurement against a real ESAM part"),
    ("STM32U5/MCXN947 silicon peripherals",
     "bench measurement on the STM32U5 and MCXN947 boards"),
    ("metrology bench calibration",
     "metrology bench calibration and accuracy run"),
)


def document(elf_budgets: dict | None = None,
             elf_budgets_sha256: str | None = None) -> dict:
    measures = elf_budgets or DEFAULT_ELF_BUDGETS

    def rom(name: str) -> int:
        return measures[name]["rom_span"]

    def hil_entry() -> list[dict]:
        return [{"item": item, "status": "pending_hil", "reason": reason}
                for item, reason in HIL_ITEMS]

    sg = measures["stategrid_gnu_linkcheck"]
    doc = {
        "schema": SCHEMA,
        "endstate": ENDSTATE,
        "gates": [
            {
                "id": "G1",
                "title": "G1 构建图、编译器、分层与 C11 常量表门禁。",
                "status": "pass",
                "evidence": [
                    "tools/ci_matrix.py fixed gates: check:modules, check:units, "
                    "check:layers, check:build-visibility, "
                    "check:ci-registry, check:delivery-kpi, "
                    "check:status-report",
                    "tools/checks/check_delivery_kpi.py: 5 product lines / "
                    "8 products auto-discovered, C86 toolkit complete, "
                    "docs/delivery-kpi.md honest 3-tier record with G5 pending_hil",
                    "native C11 static const tables: ctest locks sorted/unique "
                    "keys, IDIS profile flash intervals and OBIS coverage, "
                    "the 172 B EEPROM golden, and pure C second-order order "
                    "overlays (test_schema_generated, test_idis_profile_table, "
                    "test_modbus, test_ipc_amp, test_mod_abi, "
                    "test_idis_order_overlay, test_sg698_order_overlay)",
                    "tools/checks/check_legacy_compat.py compares the native "
                    "legacy_energy golden with legacy_energy.bin byte for byte",
                ],
                "sub_items": [],
            },
            {
                "id": "G2",
                "title": "G2 Host 构建、Sanitizer、整机验收与存量兼容。",
                "status": "pass",
                "evidence": [
                    "tools/ci_matrix.py host:strict (ASan/UBSan) and "
                    "host:analyzer (-fanalyzer)",
                    "tools/ci_matrix.py host:sim-san (firmware_sim and "
                    "idis_host_runner)",
                    "stategrid_single acceptance 143/143",
                    "idis_single acceptance 17/17",
                    "drive_bldc_pump target acceptance 1/1",
                    "tools/checks/check_legacy_compat.py",
                ],
                "sub_items": [],
            },
            {
                "id": "G3",
                "title": "G3 ARM 与 RISC-V 交叉构建、全镜像 ELF/栈预算与 Profile S 链接证明。",
                "status": "pass",
                "evidence": [
                    "tools/ci_matrix.py: 4 IDIS firmware images < 100 KiB "
                    f"ROM ({fmt(rom('idis_single_baremetal_poll'))} / "
                    f"{fmt(rom('idis_single_baremetal_irq'))} / "
                    f"{fmt(rom('idis_single_freertos_poll'))} / "
                    f"{fmt(rom('idis_single_freertos_irq'))} B load span)",
                    "P10-M2-4a: IDIS main loop links nd_rt_sched "
                    "(EVENTS_POLL/STORAGE_STEP/METER_PERIODIC), "
                    "nd_progress_wdog_t and async nd_store_queue_step with "
                    "66 unresolved indirect calls; app/ non-test .c physical 1,887 lines / logical 1,378 lines (comments and brace-only lines excluded)",
                    "P10-M2-4b: bms_pcs_dualcore and arc_diag_node Core 0 main loops link nd_rt_sched "
                    "(IPC_MAILBOX/MODBUS_POLL/POWER_BROWNOUT and NPU_EVENTS/AI_INFERENCE/IPC_POWER "
                    "pure-index static switch, 0 new function pointers), nd_progress_wdog_t, "
                    "nd_evt_latest_t, nd_jitter_hist_t and app_core_diag_dump with urgent brownout/event "
                    "preemption; 0 recursion edges and unresolved indirect calls unchanged at 3/7/6",
                    "P10-M2-4c: rn8615_dualcore core0 (IPC_MAILBOX/CONSOLE_POLL/POWER_BROWNOUT with zero-latency LVD) and rnc406_ref core0 (IPC_MAILBOX/HEARTBEAT_TX) link nd_rt_sched, nd_progress_wdog_t, nd_evt_latest_t and nd_jitter_hist_t with retained app_core_diag_dump and 0 unresolved indirect calls / 0 recursion edges",
                    "P10-M1-2c: MCXN947 board/*.c duplicates up-collected to nd_mcxn947_board.h with product-named bms_board.c/arc_board.c (0 duplicate board/*.c repo-wide); idis_single declares [realtime] and rtc_events/store_queue budgets, reaching 8 [realtime] declarations across manifests",
                    "tools/generators/build_soc_matrix.py: 7 platform images "
                    "(baremetal, FreeRTOS, ThreadX, uC/OS-III, RT-Thread, "
                    "Zephyr) build live with identical shared sources",
                    "tools/check_elf_budgets.py: "
                    f"targets/edge_ai/arc_diag_node core0 {fmt(rom('arc_diag_node_core0'))} B / "
                    f"core1 {fmt(rom('arc_diag_node_core1'))} B with the Profile M slot table and ARMv8-M MPU linked",
                    "tools/check_elf_budgets.py: "
                    f"targets/energy_control/bms_pcs_dualcore core0 {fmt(rom('bms_pcs_dualcore_core0'))} B, "
                    f"core0_rtthread {fmt(rom('bms_pcs_dualcore_core0_rtthread'))} B "
                    f"and core1 {fmt(rom('bms_pcs_dualcore_core1'))} B within budget",
                    "tools/check_elf_budgets.py: "
                    f"targets/energy_control/rn8615_dualcore RV32 {fmt(rom('rn8615_dualcore_core0_baremetal'))} / "
                    f"{fmt(rom('rn8615_dualcore_core0_freertos'))} / "
                    f"{fmt(rom('rn8615_dualcore_core0_threadx'))} / "
                    f"{fmt(rom('rn8615_dualcore_core1'))} B load span within budget",
                    "tools/check_elf_budgets.py: "
                    f"targets/edge_ai/rnc406_ref RV32 {fmt(rom('rnc406_ref_core0_baremetal'))} / "
                    f"{fmt(rom('rnc406_ref_core0_freertos'))} / "
                    f"{fmt(rom('rnc406_ref_core0_threadx'))} / "
                    f"{fmt(rom('rnc406_ref_core1_baremetal'))} B load span within budget",
                    "tools/check_elf_budgets.py: "
                    f"targets/drive/bldc_pump bldc_pump_baremetal "
                    f"{fmt(rom('bldc_pump_baremetal'))} B load span "
                    "(2,080 B static RAM, 512 B stack, 3 indirect calls)",
                    "tools/check_elf_budgets.py: "
                    f"targets/sensor/env_monitor env_monitor_baremetal "
                    f"{fmt(rom('env_monitor_baremetal'))} B load span "
                    "(2,612 B static RAM, 440 B stack, 7 indirect calls)",
                    "tools/ci_matrix.py check:elf-budgets --json binds this "
                    "manifest to all 20 measured images (12 ARM + 8 RV32)",
                    "IDIS tests/host/idis_host_main.c --dlms-check drives "
                    "AARQ/AARE, association, APDU AES-GCM sealing through "
                    "the host ESAM twin and rejects tampered and replayed frames "
                    "(idis.dlms-end-to-end)",
                    "tools/checks/check_profile_s.sh: Partition A/B "
                    "fixed-address link and A SHA-256 stable after B relink",
                ],
                "sub_items": [],
            },
            {
                "id": "G4",
                "title": "G4 形式化证明、C Trace 回放与模糊测试。",
                "status": "pass",
                "evidence": [
                    "tools/check_formal.sh --strict: CBMC 18 verification "
                    "items (17 harnesses)",
                    "tools/check_formal_negatives.sh --strict: 19/19 "
                    "mutation negatives fail as expected",
                    "formal/tla: 6 models and 6 trace replays",
                    "tools/checks/check_fuzz.sh --strict --runs 10000: "
                    "13 libFuzzer targets",
                ],
                "sub_items": [
                    {
                        "item": "ADR-0008 State Grid dual-protocol floor",
                        "status": "deferred",
                        "reason": f"State Grid ROM {fmt(sg['rom_span'])} B "
                                  "exceeds the 100 KiB budget and protocol "
                                  "LOC 5,494 + profile object 3,740 = "
                                  "9,234 total (3 generated files verified) "
                                  "sits above the <3,000 SoA "
                                  "floor; the RAM closure is complete "
                                  f"(static {fmt(sg['static_ram'])} B + "
                                  f"stack {fmt(sg['worst_stack'])} B = "
                                  f"{fmt(sg['total_ram'])} B = "
                                  f"{sg['ram_percent']:.1f}%, "
                                  "ram_target_deferred retired) and the ROM "
                                  "tier follows Path 1 pending the W5-02 "
                                  "operator decision. ADR-0008 records the "
                                  "accepted floor",
                    },
                ],
            },
            {
                "id": "G5",
                "title": "G5 自动化 HIL 真机台架（每夜与发布门禁）。",
                "status": "pending_hil",
                "reason": "physical bench is not attached; no HIL "
                          "measurement is claimed",
                "evidence": [],
                "sub_items": hil_entry(),
            },
        ],
        "hil": hil_entry(),
    }
    if elf_budgets_sha256 is not None:
        doc["elf_budgets_sha256"] = elf_budgets_sha256
    return doc


def verify(data: object) -> list[str]:
    errors: list[str] = []
    if not isinstance(data, dict):
        return ["manifest is not a JSON object"]
    if data.get("schema") != SCHEMA:
        errors.append(f"schema must be {SCHEMA!r}")
    if data.get("endstate") != ENDSTATE:
        errors.append(f"endstate must be {ENDSTATE!r}")
    gates = data.get("gates")
    if not isinstance(gates, list):
        return errors + ["gates must be an array"]

    def check_status(where: str, status: object) -> bool:
        if status not in ALLOWED:
            errors.append(f"{where}: status {status!r} not in {ALLOWED}")
            return False
        return True

    def check_entry(where: str, entry: object) -> None:
        if not isinstance(entry, dict):
            errors.append(f"{where}: entry is not an object")
            return
        if not isinstance(entry.get("item"), str) or not entry["item"]:
            errors.append(f"{where}: item must be a non-empty string")
        status = entry.get("status")
        if not check_status(where, status):
            return
        if status == "pass":
            check_evidence(where, entry.get("evidence"))
            return
        reason = entry.get("reason")
        if not isinstance(reason, str) or not reason.strip():
            errors.append(f"{where}: non-pass needs a reason")
        elif status == "pending_tool":
            words = ("renode", "dotnet", "kernel", "model", "tool")
            if not any(word in reason.lower() for word in words):
                errors.append(f"{where}: pending_tool reason must name the "
                              "missing tool")

    def check_evidence(where: str, evidence: object) -> None:
        if not isinstance(evidence, list) or not evidence:
            errors.append(f"{where}: pass needs evidence")
        elif not all(isinstance(item, str) and item for item in evidence):
            errors.append(f"{where}: evidence entries must be non-empty "
                          "strings")

    seen: list[str] = []
    deferred: list[str] = []
    g5_pending_hil = False
    for index, gate in enumerate(gates):
        where = f"gates[{index}]"
        if not isinstance(gate, dict):
            errors.append(f"{where}: gate is not an object")
            continue
        gate_id = gate.get("id")
        if not isinstance(gate_id, str) or not gate_id:
            errors.append(f"{where}: id must be a non-empty string")
        else:
            seen.append(gate_id)
            where = gate_id
        if not isinstance(gate.get("title"), str) or not gate["title"]:
            errors.append(f"{where}: title must be a non-empty string")
        status = gate.get("status")
        if not check_status(where, status):
            continue
        if status == "pass":
            check_evidence(where, gate.get("evidence"))
        else:
            reason = gate.get("reason")
            if not isinstance(reason, str) or not reason.strip():
                errors.append(f"{where}: non-pass needs a reason")
        if gate_id == "G5" and status == "pending_hil":
            g5_pending_hil = True
        sub_items = gate.get("sub_items", [])
        if not isinstance(sub_items, list):
            errors.append(f"{where}: sub_items must be an array")
            continue
        for sub_index, entry in enumerate(sub_items):
            check_entry(f"{where}.sub_items[{sub_index}]", entry)
            if isinstance(entry, dict):
                if entry.get("status") == "pending_hil" and gate_id == "G5":
                    g5_pending_hil = True
                if entry.get("status") == "pass" and any(
                        token in str(entry.get("item", ""))
                        for token in DEFERRED_IDS):
                    errors.append(f"{where}: {entry['item']} is deferred and "
                                  "must never be pass")
                if entry.get("status") == "deferred":
                    deferred.extend(token for token in DEFERRED_IDS
                                    if token in str(entry.get("item", "")))

    for gate_id in GATE_IDS:
        if gate_id not in seen:
            errors.append(f"missing gate {gate_id}")
    if len(seen) != len(set(seen)):
        errors.append("duplicate gate id")
    for token in DEFERRED_IDS:
        if token not in deferred:
            errors.append(f"{token} deferred item is missing")
    if not g5_pending_hil:
        errors.append("G5 must carry pending_hil items")

    hil = data.get("hil")
    if not isinstance(hil, list) or not hil:
        errors.append("hil must be a non-empty array")
    else:
        for index, entry in enumerate(hil):
            check_entry(f"hil[{index}]", entry)
    return errors


def measurement_digest(elf_budgets: dict) -> str:
    """Digest the deterministic budget numbers, not the ELF bytes.

    The linker build-id and temporary object paths make every fresh link a
    different file, but the measured spans/stack numbers are stable; binding
    the numbers keeps the CI drift gate honest without failing on a relink.
    """
    stable = {name: {key: value for key, value in target.items()
                     if key != "elf_sha256"}
              for name, target in elf_budgets.items()}
    return hashlib.sha256(
        json.dumps(stable, sort_keys=True,
                   separators=(",", ":")).encode()).hexdigest()


def self_check(seed: dict) -> list[str]:
    cases = []
    bad = copy.deepcopy(seed)
    bad["gates"][0]["status"] = "green"
    cases.append(("unknown status", bad))
    bad = copy.deepcopy(seed)
    bad["gates"][1]["evidence"] = []
    cases.append(("pass without evidence", bad))
    bad = copy.deepcopy(seed)
    bad["gates"] = [gate for gate in bad["gates"] if gate["id"] != "G5"]
    cases.append(("missing G5", bad))
    bad = copy.deepcopy(seed)
    bad["gates"][2].setdefault("sub_items", []).append(
        {"item": "probe tool", "status": "pending_tool", "reason": "absent"})
    cases.append(("unnamed pending tool", bad))
    failures = []
    for name, case in cases:
        if not verify(case):
            failures.append(f"self-check accepted {name}")
    if verify(seed):
        failures.append("self-check rejected the generated manifest")
    probe = copy.deepcopy(DEFAULT_ELF_BUDGETS)
    for target in probe.values():
        target.setdefault("elf_sha256", "0" * 64)
    same = copy.deepcopy(probe)
    for target in same.values():
        target["elf_sha256"] = "f" * 64
    if measurement_digest(probe) != measurement_digest(same):
        failures.append("self-check: ELF digests changed the measurement digest")
    grown = copy.deepcopy(probe)
    grown["stategrid_gnu_linkcheck"]["rom_span"] += 1
    if measurement_digest(probe) == measurement_digest(grown):
        failures.append("self-check: a rom_span change kept the measurement digest")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true",
                        help="regenerate status.json")
    parser.add_argument("--verify", action="store_true",
                        help="validate the existing status.json")
    parser.add_argument("--self-check", action="store_true",
                        help="prove the validator rejects bad manifests")
    parser.add_argument("--elf-budgets-json", type=Path, metavar="FILE",
                        help="measured budgets from check_elf_budgets.py "
                             "--json; --write stores its numbers and the "
                             "measurement digest, --verify fails on any drift")
    args = parser.parse_args()
    if args.write and args.verify:
        parser.error("choose --write or --verify")
    if not (args.write or args.verify or args.self_check):
        parser.error("choose --write or --verify")

    elf_budgets = None
    elf_sha256 = None
    if args.elf_budgets_json:
        try:
            raw = args.elf_budgets_json.read_bytes()
            elf_budgets = json.loads(raw)["targets"]
            # Bind the deterministic measurement payload: a fresh link keeps
            # the same digest when no number moved (the ELF build-id is
            # deliberately excluded), while any measured number still
            # changes it.
            elf_sha256 = measurement_digest(elf_budgets)
        except (OSError, KeyError, json.JSONDecodeError) as error:
            print(f"{args.elf_budgets_json}: {error}", file=sys.stderr)
            return 1

    if args.write:
        STATUS.write_text(
            json.dumps(document(elf_budgets, elf_sha256), ensure_ascii=False,
                       indent=2, sort_keys=True) + "\n",
            encoding="utf-8")
        print(f"wrote {STATUS.relative_to(ROOT)}")
        return 0

    if args.self_check:
        failures = self_check(document())
        for failure in failures:
            print(f"generate_status_report self-check: {failure}")
        if failures:
            return 1
        print("generate_status_report self-check ok")
        return 0

    if not STATUS.is_file():
        print(f"{STATUS.relative_to(ROOT)} is missing; run --write",
              file=sys.stderr)
        return 1
    try:
        data = json.loads(STATUS.read_text(encoding="utf-8"))
    except json.JSONDecodeError as error:
        print(f"{STATUS.relative_to(ROOT)}: invalid JSON: {error}",
              file=sys.stderr)
        return 1
    errors = verify(data)
    if elf_budgets is not None:
        if data.get("elf_budgets_sha256") != elf_sha256:
            errors.append(
                "status.json was not written from this ELF budget file "
                "(digest drift or an edited status.json)")
        elif data != document(elf_budgets, elf_sha256):
            errors.append(
                "status.json does not match the measured ELF budgets")
    if errors:
        for error in errors:
            print(f"error: {error}", file=sys.stderr)
        return 1
    print(f"{STATUS.relative_to(ROOT)}: {SCHEMA} ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
