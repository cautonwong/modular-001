"""Acceptance cases for the dual-slot energy snapshot.

Evidence is external only: the EEPROM image decoded by storage.py and 698
energy responses. A run that ends without a power-off save is the power cut
between commits; the next boot must restore the last committed generation and
nothing after it.
"""

from __future__ import annotations

from cases import case

import parameters
import protocol
import storage

BLANK_ADDRESS = b"\xff" * 6
BLANK_IMAGE = b"\xff" * storage.EEPROM_SIZE
METER_CONST = 3200
FACTORY_MODE = b"\xfb"
THRESHOLD_30 = (30).to_bytes(2, "little")
ENERGY_OAD = 0x00000401
PULSES_PER_STEP = METER_CONST // 100


def _get(piid: int, oad: int) -> bytes:
    return protocol.build_frame(
        protocol.get_request(piid, oad), sa=BLANK_ADDRESS, ca=0x10, ctrl=0x43
    )


def _get_value(run) -> int:
    for frame in protocol.iter_698_frames(run.uart_tx):
        apdu = protocol.parse_frame(frame).apdu
        if apdu[0] == 0x85:
            return protocol.parse_get_response(apdu).values()[0].value
    raise AssertionError(f"no 698 GET response: {run.uart_tx.hex()}")


def _write_645(data_id: str, value: bytes) -> bytes:
    data = (
        protocol.data_id_bytes(data_id)
        + b"\x00\x00\x00\x00"
        + b"\x00\x00\x00\x00"
        + value
    )
    body = (
        bytes([0x68])
        + BLANK_ADDRESS
        + bytes([0x68, protocol.WRITE_DATA, len(data)])
        + bytes((byte + protocol.DATA_OFFSET) & 0xFF for byte in data)
    )
    return body + bytes([protocol.checksum(body), 0x16])


def _image() -> bytes:
    return parameters.set_parameters(BLANK_IMAGE, {"meter_const": METER_CONST})


def _threshold_scenario(steps: int, cycle: int = 5) -> tuple[str, int]:
    lines = [
        "at 0 energy clear",
        f"at 2 uart 0 {_write_645('A8000100', FACTORY_MODE).hex()}",
        f"at 4 uart 0 {_write_645('A8F00055', THRESHOLD_30).hex()}",
    ]
    for _ in range(steps):
        lines.append(f"at {cycle} meter const {METER_CONST} cal 128")
        lines.append(f"at {cycle} pulse {PULSES_PER_STEP}")
        cycle += 1
    lines.append(f"at {cycle} uart 0 {_get(1, ENERGY_OAD).hex()}")
    return "\n".join(lines) + "\n", cycle + 2


@case(
    "ACC-STO-007",
    "with EC_SaveDiff at 0.30 kWh, 29 uncommitted pulses are lost on a power "
    "cut while the 30th commits; the restart restores the committed total once "
    "and does not count it twice",
    ("storage", "energy", "power", "snapshot"),
)
def snapshot_loss_window(ctx):
    image = _image()
    scenario, cycles = _threshold_scenario(29)
    early = ctx.run(cycles=cycles, scenario=scenario, seed_eeprom=image)
    assert early.exit_code == 0, f"firmware_sim exited {early.exit_code}"
    assert _get_value(early) == 2900, _get_value(early)
    committed = storage.latest_energy_snapshot(early.eeprom)
    assert committed is not None, "29 steps must leave the clear commit"
    assert committed.record.forward[0].integer == 0, committed.record.forward[0]

    restart = ctx.run(
        cycles=4,
        scenario=(
            f"at 1 meter const {METER_CONST} cal 128\n"
            f"at 2 uart 0 {_get(1, ENERGY_OAD).hex()}\n"
        ),
        seed_eeprom=early.eeprom,
    )
    assert restart.exit_code == 0, f"restart exited {restart.exit_code}"
    assert _get_value(restart) == 0, "the 29 uncommitted steps must be lost"

    scenario, cycles = _threshold_scenario(30)
    saved = ctx.run(cycles=cycles, scenario=scenario, seed_eeprom=image)
    assert saved.exit_code == 0, f"firmware_sim exited {saved.exit_code}"
    assert _get_value(saved) == 3000, _get_value(saved)
    snapshot = storage.latest_energy_snapshot(saved.eeprom)
    assert snapshot is not None, "the 30th step must commit"
    assert snapshot.record.forward[0].integer == 30, snapshot.record.forward[0]

    counted = ctx.run(
        cycles=6,
        scenario=(
            f"at 1 meter const {METER_CONST} cal 128\n"
            f"at 2 uart 0 {_get(1, ENERGY_OAD).hex()}\n"
            f"at 3 meter const {METER_CONST} cal 128\n"
            f"at 3 pulse {PULSES_PER_STEP}\n"
            f"at 5 uart 0 {_get(2, ENERGY_OAD).hex()}\n"
        ),
        seed_eeprom=saved.eeprom,
    )
    assert counted.exit_code == 0, f"counted exited {counted.exit_code}"
    values = [
        protocol.parse_get_response(protocol.parse_frame(frame).apdu)
        .values()[0]
        .value
        for frame in protocol.iter_698_frames(counted.uart_tx)
        if protocol.parse_frame(frame).apdu[0] == 0x85
    ]
    assert values == [3000, 3100], values


def _power_off_run(ctx, seed: bytes, steps: int) -> object:
    scenario = "\n".join(
        [
            "at 1 meter const %d cal 128" % METER_CONST,
            *[f"at 2 pulse {PULSES_PER_STEP}" for _ in range(steps)],
            "at 6 power off",
        ]
    ) + "\n"
    run = ctx.run(cycles=8, scenario=scenario, seed_eeprom=seed)
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    return run


@case(
    "ACC-STO-008",
    "a torn newest snapshot slot falls back to the previous committed "
    "generation, observed through the 698 total after the restart",
    ("storage", "energy", "power", "snapshot", "torn"),
)
def snapshot_torn_slot_fallback(ctx):
    seed = ctx.run(cycles=4)
    assert seed.exit_code == 0, f"seed exited {seed.exit_code}"
    first = _power_off_run(ctx, seed.eeprom, 1)
    snapshot = storage.latest_energy_snapshot(first.eeprom)
    assert snapshot is not None, "the first power-off must commit"
    assert snapshot.record.forward[0].integer == 1, snapshot.record.forward[0]

    second = _power_off_run(ctx, first.eeprom, 1)
    latest = storage.latest_energy_snapshot(second.eeprom)
    assert latest is not None, "the second power-off must commit"
    assert latest.record.forward[0].integer == 2, latest.record.forward[0]
    assert latest.generation > snapshot.generation, (
        latest.generation,
        snapshot.generation,
    )

    torn = bytearray(second.eeprom)
    offset = (
        storage.ENERGY_SNAPSHOT_OFFSET
        + latest.slot * storage.ENERGY_SNAPSHOT_RECORD_SIZE
        + storage.ENERGY_SNAPSHOT_HEADER_SIZE
    )
    torn[offset] ^= 0x01

    restart = ctx.run(
        cycles=4,
        scenario=(
            f"at 1 meter const {METER_CONST} cal 128\n"
            f"at 2 uart 0 {_get(1, ENERGY_OAD).hex()}\n"
        ),
        seed_eeprom=bytes(torn),
    )
    assert restart.exit_code == 0, f"restart exited {restart.exit_code}"
    assert _get_value(restart) == 100, "the previous commit must be recovered"
    recovered = storage.latest_energy_snapshot(restart.eeprom)
    assert recovered is not None and recovered.generation == snapshot.generation


def _sealed_record(steps: int) -> bytes:
    record = bytearray(storage.ENERGY_RECORD_SIZE)
    record[0:4] = steps.to_bytes(4, "little")
    record[156:160] = storage.checksum16(record[0:156]).to_bytes(4, "little")
    record[168:172] = storage.checksum16(record[160:168]).to_bytes(4, "little")
    return bytes(record)


@case(
    "ACC-STO-009",
    "with both snapshot slots torn, the meter reports zero and leaves the "
    "stale legacy energy record untouched instead of adopting it",
    ("storage", "energy", "power", "snapshot", "torn"),
)
def snapshot_torn_region_is_a_fault(ctx):
    seed = ctx.run(cycles=4)
    assert seed.exit_code == 0, f"seed exited {seed.exit_code}"
    committed = _power_off_run(ctx, seed.eeprom, 1)
    assert storage.latest_energy_snapshot(committed.eeprom) is not None

    stale = bytearray(committed.eeprom)
    stale[
        storage.ENERGY_RECORD_OFFSET:
        storage.ENERGY_RECORD_OFFSET + storage.ENERGY_RECORD_SIZE
    ] = _sealed_record(7)
    legacy = bytes(stale[
        storage.ENERGY_RECORD_OFFSET:
        storage.ENERGY_RECORD_OFFSET + storage.ENERGY_RECORD_SIZE
    ])
    for slot in range(storage.ENERGY_SNAPSHOT_SLOTS):
        offset = (
            storage.ENERGY_SNAPSHOT_OFFSET
            + slot * storage.ENERGY_SNAPSHOT_RECORD_SIZE
            + storage.ENERGY_SNAPSHOT_HEADER_SIZE
        )
        stale[offset] ^= 0xFF

    run = ctx.run(
        cycles=4,
        scenario=(
            f"at 1 meter const {METER_CONST} cal 128\n"
            f"at 2 uart 0 {_get(1, ENERGY_OAD).hex()}\n"
        ),
        seed_eeprom=bytes(stale),
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    assert _get_value(run) == 0, "a torn store must not import the legacy value"
    assert run.eeprom[
        storage.ENERGY_RECORD_OFFSET:
        storage.ENERGY_RECORD_OFFSET + storage.ENERGY_RECORD_SIZE
    ] == legacy, "the stale legacy record must not be treated as the base"
    assert storage.latest_energy_snapshot(run.eeprom) is None
