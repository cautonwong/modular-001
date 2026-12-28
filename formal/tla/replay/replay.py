#!/usr/bin/env python3
"""Replay TLA+ boundary traces against the real production C implementation.

For every trace module under formal/tla/replay/, TLC exports the state
sequence (``-dumpTrace json``) of the module's deterministic boundary
scenario. A small C adapter then drives the production implementation through
the same actions and prints the consumer-visible observation after each step.
This script compares every observation with the projection of the TLA+ state.
It then rebuilds one adapter with a concrete C bug and requires the replay to
fail, so a drift between the model and the implementation cannot pass.

The trace is the source of truth: keeping the model check and this replay in
the same gate means a changed scenario is regenerated, not pinned by a copy.
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
TLA_DIR = ROOT / "formal" / "tla"
REPLAY_DIR = ROOT / "formal" / "tla" / "replay"

POWER_STATE = {
    "RUN_FULL": 0,
    "RUN_LOW_POWER": 1,
    "BROWNOUT_SAVING": 2,
    "DEEP_SLEEP": 3,
}
POWER_BIT = {"storage": 1, "esam": 2}
EFFECT_GATE = 1
EFFECT_COMMIT_DELTA = 2
EFFECT_ENTER_DEEP_SLEEP = 4
EFFECT_WAKE_FAST = 8
EFFECT_REJECT_SLEEP = 32
WAKE_BROWNOUT = 1 << 6
WAKE_AC_RESTORE = 1 << 8

MODELS = {
    "power_sleep": {
        "module": "PowerSleepTrace",
        "base": ["PowerSleep.tla"],
        "sources": ["domains/common/power_fsm.c"],
    },
    "snapshot": {
        "module": "SnapshotTrace",
        "base": ["Snapshot.tla"],
        "sources": ["components/storage/engine/pulse_snapshot.c",
                    "components/storage/engine/pulse_store.c"],
    },
    "energy_pulse": {
        "module": "EnergyPulseTrace",
        "base": ["EnergyPulse.tla"],
        "sources": ["components/storage/engine/pulse_snapshot.c",
                    "components/storage/engine/pulse_store.c"],
    },
    "dual_core_ipc": {
        "module": "DualCoreIpcTrace",
        "base": ["DualCoreIpc.tla"],
        "sources": ["components/ipc/amp/dualcore.c"],
    },
    "block_transfer": {
        "module": "BlockTransferTrace",
        "base": ["BlockTransfer.tla"],
        "sources": ["components/services/block_transfer/block_transfer.c"],
    },
    "profile_get": {
        "module": "ProfileGetTrace",
        "base": ["ProfileGet.tla"],
        "sources": [
            "domains/common/store.c",
            "components/storage/memory/blobstore.c",
            "components/profiles/idis_pack3/cosem/nd_profile_store.c",
            "components/profiles/idis_pack3/cosem/classes/nd_ic_profile_generic.c",
        ],
    },
}

# Injected production bugs per model. Every listed mutant must be rejected.
MUTANTS = {
    "power_sleep": [
        ("domains/common/power_fsm.c",
         "fsm->state = ND_POWER_DEEP_SLEEP;",
         "fsm->state = ND_POWER_RUN_LOW_POWER;"),
        # Deleting the LVD-cleared drain branch must fail the trace tail.
        ("domains/common/power_fsm.c",
         "            } else if (fsm->lvd_active == 0u) {\n"
         "                fsm->state = ND_POWER_RUN_LOW_POWER;\n"
         "            }",
         "            } else if (fsm->lvd_active == 0u) {\n"
         "                fsm->state = ND_POWER_BROWNOUT_SAVING;\n"
         "            }"),
    ],
    "snapshot": [(
        "components/storage/engine/pulse_snapshot.c",
        "if (nd_crc32_finish(crc) != load_u32(tail)) {",
        "if (0) {")],
    "energy_pulse": [(
        "components/storage/engine/pulse_store.c",
        "            journal->shadow[direction] = value;\n"
        "            journal->pending[direction] = count;",
        "            journal->shadow[direction] = 0xFFu;\n"
        "            journal->pending[direction] = count;")],
    "dual_core_ipc": [(
        "components/ipc/amp/dualcore.c",
        "store_release(&ring->head, head + 1u);",
        "store_release(&ring->head, head + 2u);")],
    "block_transfer": [(
        "components/services/block_transfer/block_transfer.c",
        "effects->machine.state = event->value < machine->total_blocks",
        "effects->machine.state = 1u < machine->total_blocks")],
    "profile_get": [(
        "components/profiles/idis_pack3/cosem/classes/nd_ic_profile_generic.c",
        "    if (cursor->cursor == cursor->snap.entries) {\n"
        "        cursor->mode = ND_PG_IDLE;",
        "    if (cursor->cursor == nd_profile_store_entries(store)) {\n"
        "        cursor->mode = ND_PG_IDLE;")],
}


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tla-jar", default=os.environ.get("TLA2TOOLS", ""))
    parser.add_argument("--build-dir", type=Path,
                        default=Path(tempfile.gettempdir()) / "hfp-tla-replay")
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    parser.add_argument("--strict", action="store_true")
    parser.add_argument("--keep", action="store_true",
                        help="keep the build directory")
    return parser.parse_args()


def find_tla_jar(explicit: str) -> Path | None:
    candidates = [explicit, str(ROOT / "formal/tla/tla2tools.jar"),
                  "/tmp/tla2tools.jar", "/opt/formal/tla2tools.jar"]
    for candidate in candidates:
        if candidate and Path(candidate).is_file():
            return Path(candidate)
    return None


def export_trace(module: str, base: list[str], jar: Path, work: Path) -> list:
    boundary = work / f"tlc-{module}"
    boundary.mkdir(parents=True, exist_ok=True)
    for name in base:
        shutil.copyfile(TLA_DIR / name, boundary / name)
    shutil.copyfile(REPLAY_DIR / f"{module}.tla", boundary / f"{module}.tla")
    shutil.copyfile(REPLAY_DIR / f"{module}.cfg", boundary / f"{module}.cfg")
    command = ["java", "-XX:+UseParallelGC", "-cp", str(jar), "tlc2.TLC",
               "-cleanup", "-config", f"{module}.cfg", "-dumpTrace", "json",
               f"{module}.json", f"{module}.tla"]
    result = subprocess.run(command, cwd=boundary, capture_output=True,
                            text=True)
    trace = boundary / f"{module}.json"
    if not trace.is_file():
        print(f"replay: {module}: TLC produced no trace "
              f"(exit {result.returncode})")
        print(result.stdout[-2000:])
        print(result.stderr[-2000:])
        return []
    data = json.loads(trace.read_text(encoding="utf-8"))
    counterexample = data.get("counterexample", {})
    return [state for _, state in counterexample.get("state", [])]


def compile_adapter(model: str, build: Path, cc: str,
                    mutant: int | None) -> Path | None:
    info = MODELS[model]
    sources = [ROOT / name for name in info["sources"]]
    suffix = ""
    if mutant is not None:
        relative, old, new = MUTANTS[model][mutant]
        text = (ROOT / relative).read_text(encoding="utf-8")
        if text.count(old) != 1:
            print(f"replay: mutant {model}[{mutant}]: pattern occurs "
                  f"{text.count(old)} times in {relative}")
            return None
        mutated = build / f"mutant{mutant}" / model / relative
        mutated.parent.mkdir(parents=True, exist_ok=True)
        mutated.write_text(text.replace(old, new), encoding="utf-8")
        sources = [mutated if (ROOT / name) == ROOT / relative else ROOT / name
                   for name in info["sources"]]
        suffix = f"-mutant{mutant}"
    output = build / f"replay-{model}{suffix}"
    # Function sections let a source keep unrelated entry points (the profile
    # class also carries the A-XDR object model) without linking them here.
    command = [cc, "-std=c11", "-O1", "-ffunction-sections",
               "-fdata-sections", "-I", str(ROOT),
               str(REPLAY_DIR / f"{model}_replay.c")]
    command += [str(source) for source in sources]
    command += ["-Wl,--gc-sections", "-o", str(output)]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode != 0:
        print(f"replay: {model}: adapter build failed")
        print(result.stderr[-2000:])
        return None
    return output


def parse_observation(line: str) -> dict[str, str]:
    fields = line.split()
    return {fields[index]: fields[index + 1]
            for index in range(0, len(fields) - 1, 2)}


def run_adapter(binary: Path, commands: list[str]) -> tuple[list[str], str]:
    payload = "\n".join(commands) + "\n"
    result = subprocess.run([str(binary)], input=payload, capture_output=True,
                            text=True)
    if result.returncode != 0:
        return [], result.stderr
    return [line for line in result.stdout.splitlines() if line.strip()], ""


def prefix_len(bits: list[int]) -> int:
    positions = set(bits)
    count = 0
    while count in positions:
        count += 1
    return count


def replay_count(markers: list, direction: int, prefix: int) -> int:
    total = 0
    position = 0
    for marker in markers:
        if marker["kind"] == "blank":
            return total + prefix - position
        if marker["kind"] == "corrupt":
            continue
        nxt = marker["cursors"][str(direction)]
        if nxt < position or nxt > prefix:
            continue
        total += nxt - position
        position = nxt
    return total + prefix - position


def power_steps(states: list) -> list[tuple[str, dict]]:
    steps = [("INIT", {})]
    wake = 0
    for index in range(1, len(states)):
        state = states[index]
        previous = states[index - 1]
        action = state["action"]
        effects = 0
        if action == "PostEvent":
            command = "POST_EVENT"
        elif action == "PollEvent":
            command = "POLL_EVENT"
        elif action == "SleepRequest":
            command = "SLEEP_REQUEST %d" % (1 if state["ringEmpty"] else 0)
            if (state["state"] == "DEEP_SLEEP"
                    and previous["state"] != "DEEP_SLEEP"):
                effects = EFFECT_ENTER_DEEP_SLEEP
            else:
                effects = EFFECT_REJECT_SLEEP
        elif action == "JobStart":
            started = set(state["active"]) - set(previous["active"])
            bit = POWER_BIT[started.pop()]
            command = f"JOB_START {bit}"
            if previous["state"] == "DEEP_SLEEP":
                effects = EFFECT_WAKE_FAST
        elif action == "JobEnd":
            ended = set(previous["active"]) - set(state["active"])
            command = f"JOB_END {POWER_BIT[ended.pop()]}"
        elif action == "Brownout":
            command = "BROWNOUT"
            effects = EFFECT_GATE | EFFECT_WAKE_FAST
            if not previous["deltaPending"]:
                effects |= EFFECT_COMMIT_DELTA
            wake |= WAKE_BROWNOUT
        elif action == "DeltaCommitted":
            command = "DELTA_COMMITTED"
        elif action == "LvdCleared":
            command = "LVD_CLEARED"
        elif action == "AcRestore":
            command = "AC_RESTORE"
            wake |= WAKE_AC_RESTORE
        else:
            raise SystemExit(f"replay: unknown power action {action}")
        mask = sum(POWER_BIT[name] for name in state["active"])
        expected = {
            "STATE": POWER_STATE[state["state"]],
            "MASK": mask,
            "RING": 1 if state["ringEmpty"] else 0,
            "EFFECTS": effects,
            "WAKE": wake,
        }
        steps.append((command, expected))
    return steps


def snapshot_scan(state: dict) -> dict:
    slots = [state["slot"][str(slot)] for slot in (0, 1)]
    valid = [(slot["gen"], slot["value"]) for slot in slots
             if slot["gen"] > 0 and slot["blob"] and slot["crc"]]
    if valid:
        generation, value = max(valid)
        return {"SCAN": "OK", "GEN": generation, "VALUE": value}
    if any(slot["gen"] > 0 for slot in slots):
        return {"SCAN": "ERROR", "GEN": 0, "VALUE": 0}
    return {"SCAN": "EMPTY", "GEN": 0, "VALUE": 0}


def snapshot_steps(states: list) -> list[tuple[str, dict]]:
    steps = []
    for index, state in enumerate(states):
        action = state["action"]
        commit = "NONE"
        if index == 0:
            command = "INIT"
        elif action == "Start":
            command = "START"
        elif action == "Resume":
            command = "RESUME"
        elif action == "Finish":
            command = "FINISH"
        elif action == "Crash":
            command = "CRASH"
        elif action in ("WriteHeader", "WriteBlob", "WriteCrc"):
            generation = state["pending"]
            target = state["slot"][str(generation % 2)]
            if action == "WriteHeader":
                writes = 1 if target["gen"] == generation else 0
            elif action == "WriteBlob":
                writes = 2 if target["blob"] else 1
            else:
                writes = 3 if target["crc"] else 2
            command = f"ATTEMPT {generation} {writes}"
            commit = "OK" if writes == 3 else "ERROR"
        else:
            raise SystemExit(f"replay: unknown snapshot action {action}")
        expected = snapshot_scan(state)
        expected["COMMIT"] = commit
        if action == "Crash":
            recovered = state["recovered"]
            if recovered > 0:
                if expected["SCAN"] != "OK" or expected["GEN"] != recovered:
                    raise SystemExit(
                        "replay: snapshot: TLA crash recovery disagrees "
                        "with the slot projection")
                expected["VALUE"] = state["recoveredValue"]
        steps.append((command, expected))
    return steps


def energy_projection(state: dict) -> dict:
    phase = state["phase"]
    if phase == "DETACHED":
        return {"PHASE": "DETACHED", "GEN": 0, "C0": 0, "C1": 0,
                "R0": 0, "R1": 0}
    slots = state["base"]
    valid = [slot for slot in slots if slot["kind"] == "valid"]
    best_generation = max((slot["generation"] for slot in valid), default=0)
    best = [slot for slot in valid
            if slot["generation"] == best_generation]
    if best_generation > 0 and best:
        counts = best[0]["counts"]
        gen = best_generation
        c0 = counts["0"]
        c1 = counts["1"]
        base_phase = "ACTIVE"
    elif all(slot["kind"] == "blank" for slot in slots):
        gen = c0 = c1 = 0
        base_phase = "NO_BASE"
    else:
        gen = c0 = c1 = 0
        base_phase = "FAULT"
    headers = state["hdr"]
    journal_ok = (best_generation > 0 and headers[0] == best_generation
                  and headers[1] == best_generation)
    bits = state["bits"]
    r0 = replay_count(state["markers"], 0, prefix_len(bits["0"])) \
        if journal_ok else 0
    r1 = replay_count(state["markers"], 1, prefix_len(bits["1"])) \
        if journal_ok else 0
    return {"PHASE": base_phase, "GEN": gen, "C0": c0, "C1": c1,
            "R0": r0, "R1": r1}


def energy_steps(states: list) -> list[tuple[str, dict]]:
    steps = []
    for index, state in enumerate(states):
        action = state["action"]
        append = "NONE"
        if index == 0:
            command = "INIT"
        elif action == "Attach":
            command = "ATTACH"
        elif action == "Crash":
            command = "CRASH"
        elif action == "Commit":
            command = ("COMMIT %d %d %d" % (state["gen"],
                                            state["accepted"]["0"],
                                            state["accepted"]["1"]))
            append = "OK"
        elif action == "AppendAcross":
            direction = 0 if (state["pending"]["0"] == 1
                              and states[index - 1]["pending"]["0"] == 0) else 1
            command = f"APPEND {(state['tariff'] - 1) * 2 + direction}"
            append = "OK"
        elif action == "AppendSame":
            previous = states[index - 1]
            if state["cursor"]["0"] > previous["cursor"]["0"]:
                direction = 0
            elif state["cursor"]["1"] > previous["cursor"]["1"]:
                direction = 1
            elif state["pending"]["0"] > previous["pending"]["0"]:
                direction = 0
            else:
                direction = 1
            command = f"APPEND {(previous['tariff'] - 1) * 2 + direction}"
            append = "OK"
        elif action == "AppendError":
            # The failed append leaves every counter unchanged; the buffered
            # bit identifies the lane it would have programmed.
            direction = 0 if state["pending"]["0"] else 1
            command = f"APPEND_FAIL {(state['tariff'] - 1) * 2 + direction}"
            append = "ERROR"
        else:
            raise SystemExit(f"replay: unknown energy action {action}")
        expected = energy_projection(state)
        expected["APPEND"] = append
        steps.append((command, expected))
    return steps


def dual_core_ipc_steps(states: list) -> list[tuple[str, dict]]:
    steps = []
    for index, state in enumerate(states):
        action = state["action"]
        if index == 0:
            command = "INIT"
        elif action == "Release":
            command = "RELEASE"
        elif action == "Ready":
            command = "READY"
        elif action == "Send01":
            command = f"SEND01 {state['sent01'][-1]}"
        elif action == "Recv01":
            command = "RECV01"
        elif action == "Send10":
            command = f"SEND10 {state['sent10'][-1]}"
        elif action == "Recv10":
            command = "RECV10"
        elif action == "Idle":
            command = "IDLE"
        elif action == "RequestGate":
            command = "REQUEST_GATE"
        elif action == "AckGate":
            command = "ACK_GATE"
        elif action == "Gate":
            command = "GATE"
        elif action == "Wake":
            command = "WAKE"
        elif action == "Brownout":
            command = "BROWNOUT"
        elif action == "Restore":
            command = "RESTORE"
        else:
            raise SystemExit(f"replay: unknown dual-core IPC action {action}")
        expected = {
            "SENT01": len(state["sent01"]),
            "RECV01": len(state["received01"]),
            "RING01": len(state["ring01"]),
            "SENT10": len(state["sent10"]),
            "RECV10": len(state["received10"]),
            "RING10": len(state["ring10"]),
            "IDLE": 1 if state["core1Idle"] else 0,
            "RELEASE": 1 if state["boot"] in ("RELEASED", "READY") else 0,
            "READY": 1 if state["boot"] == "READY" else 0,
            "GATE": 1 if state["gated"] else 0,
            "BROWNOUT": 1 if state["power"] == "BROWNOUT" else 0,
        }
        steps.append((command, expected))
    return steps


PROFILE_GET_MODE = {
    "idle": 0,
    "count": 1,
    "counted": 2,
    "emit": 3,
    "aborted": 4,
}


def block_transfer_steps(states: list) -> list[tuple[str, dict]]:
    steps = [("INIT", {"ACTIVE": 0, "NEXT": 1})]
    for state in states[1:]:
        action = state["action"]
        active = 1 if state["active"] else 0
        expected = {"ACTIVE": active, "TOTAL": state["total"],
                    "NEXT": state["next"]}
        if action == "Start":
            command = f"START {state['total']}"
            expected["RESULT"] = "OK"
            expected["NEXT"] = 1
        elif action == "NextBlock":
            command = f"NEXT {state['arg']}"
            expected["RESULT"] = "OK"
            expected["LAST"] = 0 if active else 1
        elif action == "Invalid":
            command = f"NEXT {state['arg']}"
            expected["RESULT"] = "REJECT"
        else:
            raise SystemExit(f"replay: unknown block transfer action {action}")
        steps.append((command, expected))
    return steps


def profile_get_steps(states: list) -> list[tuple[str, dict]]:
    def projection(state: dict) -> dict:
        return {
            "MODE": PROFILE_GET_MODE[state["mode"]],
            "CURSOR": state["cursor"],
            "COUNT": state["count"],
            "EMITTED": state["emitted"],
        }

    steps = [("INIT", projection(states[0]))]
    for state in states[1:]:
        action = state["action"]
        if action == "AppendRecord":
            command = f"APPEND {state['arg']}"
        elif action == "Start":
            command = "START"
        elif action in ("CountStep", "CountAbort", "CountDone"):
            command = "COUNT_STEP"
        elif action == "EmitStart":
            command = "EMIT_START"
        elif action in ("EmitStep", "EmitAbort", "EmitDone"):
            command = "EMIT_STEP"
        else:
            raise SystemExit(f"replay: unknown profile GET action {action}")
        steps.append((command, projection(state)))
    return steps


STEP_BUILDERS = {
    "power_sleep": power_steps,
    "snapshot": snapshot_steps,
    "energy_pulse": energy_steps,
    "dual_core_ipc": dual_core_ipc_steps,
    "block_transfer": block_transfer_steps,
    "profile_get": profile_get_steps,
}


def replay(model: str, binary: Path, states: list) -> list[str]:
    commands, expectations = [], []
    for command, expected in STEP_BUILDERS[model](states):
        commands.append(command)
        expectations.append(expected)
    lines, error = run_adapter(binary, commands)
    if error:
        return [f"adapter failed: {error.strip()[-500:]}"]
    if len(lines) != len(commands):
        return [f"expected {len(commands)} observations, got {len(lines)}"]
    mismatches = []
    for index, (line, expected) in enumerate(zip(lines, expectations)):
        observed = parse_observation(line)
        for key, want in expected.items():
            if observed.get(key) != str(want):
                mismatches.append(
                    f"step {index} ({commands[index]}): {key} is "
                    f"{observed.get(key)!r}, expected {want!r} [{line}]")
    return mismatches


def main() -> int:
    args = parse_args()
    jar = find_tla_jar(args.tla_jar)
    if shutil.which("java") is None or jar is None:
        if args.strict:
            print("replay: missing java or tla2tools.jar in strict mode")
            return 1
        print("SKIP (tool missing: java/tla2tools.jar)")
        return 0
    args.build_dir.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(dir=args.build_dir, prefix="run-"))
    failed = 0
    try:
        for model, info in MODELS.items():
            states = export_trace(info["module"], info["base"], jar, work)
            if not states:
                failed = 1
                continue
            binary = compile_adapter(model, work, args.cc, mutant=None)
            if binary is None:
                failed = 1
                continue
            mismatches = replay(model, binary, states)
            if mismatches:
                for message in mismatches[:10]:
                    print(f"replay: {model}: {message}")
                print(f"replay: {model}: FAILED")
                failed = 1
                continue
            print(f"replay ok: {model} ({len(states) - 1} steps)")

            for index in range(len(MUTANTS[model])):
                mutant = compile_adapter(model, work, args.cc, mutant=index)
                if mutant is None:
                    failed = 1
                    continue
                injected = replay(model, mutant, states)
                if not injected:
                    print(f"replay: {model}: injected C bug {index} "
                          f"still conforms")
                    failed = 1
                else:
                    print(f"replay ok: {model}: injected C bug {index} "
                          f"rejected")
    finally:
        if args.keep:
            print(f"replay: build kept at {work}")
        else:
            shutil.rmtree(work, ignore_errors=True)
    if failed:
        print("trace replay: FAILED")
        return 1
    print("trace replay: ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
