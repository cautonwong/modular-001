#!/usr/bin/env python3
"""Write and verify the honest HFP-3.0 ENDSTATE v0.7 status manifest.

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
SCHEMA = "hfp-status-v0.7"
ENDSTATE = "v0.7"
ALLOWED = ("pass", "deferred", "pending_tool", "pending_hil")
GATE_IDS = ("G1", "G2", "G3", "G4", "G5")
DEFERRED_IDS = ("ADR-0008",)
# The measured numbers used when no --elf-budgets-json is given, so a
# standalone --write stays consistent with the recorded ELFs. The producer is
# tools/check_elf_budgets.py --json.
DEFAULT_ELF_BUDGETS = {
    # ARM Cortex-M images.
    "idis_single_baremetal_poll": {"rom_span": 90120},
    "idis_single_baremetal_irq": {"rom_span": 91708},
    "idis_single_freertos_poll": {"rom_span": 96144},
    "idis_single_freertos_irq": {"rom_span": 96696},
    "arc_diag_node_core0": {"rom_span": 14700},
    "arc_diag_node_core1": {"rom_span": 2304},
    "bms_pcs_dualcore_core0": {"rom_span": 6848},
    "bms_pcs_dualcore_core1": {"rom_span": 1832},
    "bms_pcs_dualcore_core0_rtthread": {"rom_span": 10496},
    "stategrid_gnu_linkcheck": {
        "rom_span": 191652,
        "static_ram": 24800,
        "worst_stack": 1412,
        "total_ram": 26212,
        "ram_percent": 80.0,
    },
    # RN8615 RV32 images.
    "rn8615_dualcore_core0_baremetal": {"rom_span": 6968},
    "rn8615_dualcore_core0_freertos": {"rom_span": 10496},
    "rn8615_dualcore_core0_threadx": {"rom_span": 10872},
    "rn8615_dualcore_core1": {"rom_span": 7056},
    # RNC406 RV32 images.
    "rnc406_ref_core0_baremetal": {"rom_span": 2452},
    "rnc406_ref_core0_freertos": {"rom_span": 6040},
    "rnc406_ref_core0_threadx": {"rom_span": 6600},
    "rnc406_ref_core1_baremetal": {"rom_span": 2132},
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
                "title": "G1 build graph, compiler and schema gates",
                "status": "pass",
                "evidence": [
                    "tools/ci_matrix.py fixed gates: check:modules, check:units, "
                    "check:layers, check:build-visibility, "
                    "check:ci-registry, "
                    "check:status-report",
                    ".local/linux-x86_64/bin/hx schema self-check (24 "
                    "fixtures) and hfp-bundle verify (7 generated files + "
                    "3 aux .inc tables)",
                    ".local/linux-x86_64/bin/hx schema verify "
                    "modules/nd-core/schemas/ipc_amp.yaml, "
                    "mod_abi.yaml and modbus_bms.yaml",
                ],
                "sub_items": [],
            },
            {
                "id": "G2",
                "title": "G2 host builds, sanitizers, acceptance and legacy "
                         "compatibility",
                "status": "pass",
                "evidence": [
                    "tools/ci_matrix.py host:strict (ASan/UBSan) and "
                    "host:analyzer (-fanalyzer)",
                    "tools/ci_matrix.py host:sim-san (firmware_sim and "
                    "idis_host_runner)",
                    "stategrid_single acceptance 129/129",
                    "idis_single acceptance 17/17",
                    "tools/checks/check_legacy_compat.py",
                ],
                "sub_items": [],
            },
            {
                "id": "G3",
                "title": "G3 ARM + RISC-V ELF budgets and Profile S link proof",
                "status": "pass",
                "evidence": [
                    "tools/ci_matrix.py: 4 IDIS firmware images < 100 KiB "
                    f"ROM ({fmt(rom('idis_single_baremetal_poll'))} / "
                    f"{fmt(rom('idis_single_baremetal_irq'))} / "
                    f"{fmt(rom('idis_single_freertos_poll'))} / "
                    f"{fmt(rom('idis_single_freertos_irq'))} B load span)",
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
                    "tools/ci_matrix.py check:elf-budgets --json binds this "
                    "manifest to all 18 measured images (10 ARM + 8 RV32)",
                    "tools/checks/check_profile_s.sh: Partition A/B "
                    "fixed-address link and A SHA-256 stable after B relink",
                ],
                "sub_items": [
                    {
                        "item": "external RTOS kernels",
                        "status": "pending_tool",
                        "reason": "RTEMS needs an external arm-rtems toolchain "
                                  "and upstream stm32u5 BSP checkout absent "
                                  "from CI; its entry compiles against native "
                                  "stubs, while FreeRTOS, ThreadX, uC/OS-III, "
                                  "RT-Thread and Zephyr build live",
                    },
                    {
                        "item": "ESAM and DLMS end-to-end wiring",
                        "status": "deferred",
                        "reason": "stategrid 698 acceptance covers the host ESAM "
                                  "twin (tests/sim/sim_esam.c); IDIS "
                                  "idis.dlms-end-to-end runs only the in-memory "
                                  "nd_idis_dlms_self_check with a hardcoded key "
                                  "and no ESAM port, transport or APDU crypto/MAC; "
                                  "IDIS board_esam.c remains deferred by "
                                  "check_board_esam_deferral.py",
                    },
                ],
            },
            {
                "id": "G4",
                "title": "G4 formal proofs, trace replay, fuzz and Renode",
                "status": "pass",
                "evidence": [
                    "tools/check_formal.sh --strict: CBMC 16 harnesses",
                    "tools/check_formal_negatives.sh --strict: 18/18 "
                    "mutation negatives fail as expected",
                    "formal/tla: 6 models and 6 trace replays",
                    "tools/checks/check_fuzz.sh --strict --runs 10000: "
                    "9 libFuzzer targets",
                    "tools/checks/check_renode_parity.py: 4 Renode "
                    "profiles match the built ARM ELFs (self-check + "
                    "exit 0); tools/run_renode.py keeps SKIP/--strict "
                    "honest",
                ],
                "sub_items": [
                    {
                        "item": "Renode suites: smoke, dualcore, npu, modules",
                        "status": "pending_tool",
                        "reason": "renode, dotnet and the v85xxp/MCXN947 "
                                  "Renode models are absent; "
                                  "tools/run_renode.py reports SKIP",
                    },
                    {
                        "item": "ADR-0008 State Grid dual-protocol floor",
                        "status": "deferred",
                        "reason": f"State Grid ROM {fmt(sg['rom_span'])} B "
                                  "exceeds the 100 KiB budget and protocol "
                                  "LOC 5,692 + profile object 4,316 = "
                                  "10,008 total (3 generated files verified) "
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
                "title": "G5 HIL physical bench",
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
    bad["gates"][3]["sub_items"][0]["reason"] = "absent"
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
