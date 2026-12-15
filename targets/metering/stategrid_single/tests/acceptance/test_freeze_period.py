"""Freeze scheme parameters (ACC-FRZ-009) and minute partition selection
(ACC-FRZ-010).

Real 698 SET 0x50020300 / 0x50030300 / 0x50040300 rewrite the capture/period/
depth table of the minute, hour and day freeze schemes. A fresh para_init meter
runs the cover-open power cycle first; the seeded run then configures the
periods, reads the tables back through GET, rejects out-of-range periods
without touching the stored table, and checks the minute period=2 boundary: no
record at the odd minute 00:01, one record at the even minute 00:02, read
through the 698 record handle 0x50020200 with an explicit RCSD capture list
(the protocol rejects the zero-count RCSD default for 0x50020200).

ACC-FRZ-010 configures two minute schemes in one table and verifies that
MinFrez_Sectors, the two EEPROM log managers and the flash regions decoded from
the sector offsets all agree, and that 698 record readbacks select the
matching scheme through the RCSD capture OAD without clobbering the other
partition.
"""
from __future__ import annotations

from datetime import datetime, timezone

from cases import case
import protocol
import storage

BLANK_SA = b"\xff" * 6
INIT_SCENARIO = "at 0 cover open\nat 1 power off\nat 3 power on\n"
CAPTURE_OAD = 0x00000400
CAPTURE_OAD_1 = 0x00002400
MINUTE_RECORD_OAD = 0x50020200
MINUTE_TABLE_OAD = 0x50020300
HOUR_TABLE_OAD = 0x50030300
DAY_TABLE_OAD = 0x50040300
PARAMETER_BASE = storage.EEPROM_PARAMETER_BLOCK_OFFSET
MINFREZ_SECTORS_OFFSET = 5111  # nd698_core.c parameter_item[] MinFrez_Sectors
# One record of capture 0x00000400 (five LONG64 fields, all zero on a fresh
# meter) plus the GET-Response-Record time-tag tail.
MINUTE_RECORD = b"\x01\x05" + (b"\x14" + b"\x00" * 8) * 5 + b"\x00\x00"


def _frame(apdu: bytes) -> bytes:
    return protocol.build_frame(apdu, sa=BLANK_SA, ca=0x10, ctrl=0x43)


def _get(piid: int, oad: int) -> bytes:
    return _frame(protocol.get_request(piid, oad))


def _set(piid: int, oad: int, data: bytes) -> bytes:
    return _frame(protocol.set_request(piid, oad, data))


def _freeze_table(entries) -> bytes:
    """array(n) of structure(3) {long_unsigned period, OAD capture, depth}."""
    out = bytes([0x01, len(entries)])
    for period, capture, depth in entries:
        out += (
            b"\x02\x03\x12"
            + period.to_bytes(2, "big")
            + b"\x51"
            + capture.to_bytes(4, "big")
            + b"\x12"
            + depth.to_bytes(2, "big")
        )
    return out


def _freeze_write(period: int, capture: int = CAPTURE_OAD, depth: int = 1) -> bytes:
    return _freeze_table([(period, capture, depth)])


def _record_request(piid: int, oad: int, capture: int) -> bytes:
    """GET-Request-Record: RSD LAST_N(1), RCSD count 1 with CSD 0 and capture."""
    apdu = (
        bytes([0x05, 0x03, piid])
        + oad.to_bytes(4, "big")
        + b"\x09\x01"
        + b"\x01\x00"
        + capture.to_bytes(4, "big")
        + b"\x00"
    )
    return _frame(apdu)


def _apdus(run) -> list[bytes]:
    return [protocol.parse_frame(frame).apdu for frame in protocol.iter_698_frames(run.uart_tx)]


def _record(apdu: bytes) -> tuple[int, bytes]:
    """Return (record count, record bytes plus response tail)."""
    assert apdu[0] == 0x85 and apdu[1] == 0x03, apdu.hex()
    position = 8 + apdu[7] * 5
    assert apdu[position] == 0x01, apdu.hex()
    return apdu[position + 1], apdu[position + 2 :]


def _get_raw(apdu: bytes) -> tuple[int, bytes]:
    """Return (OAD, data) from GET-Response-Normal without AXDR decoding.

    The freeze table contains OAD tags (0x51) that protocol.py's decoder does
    not know.
    """
    assert apdu[0] == 0x85 and apdu[1] == 0x01, apdu.hex()
    assert apdu[7] == 0x01, apdu.hex()
    return int.from_bytes(apdu[3:7], "big"), apdu[8:-2]


@case(
    "ACC-FRZ-009",
    "real 698 SETs of the minute/hour/day freeze tables (0x50020300, "
    "0x50030300, 0x50040300) return DAR 0 and read back through GET; "
    "out-of-range periods (61/25/29) return DAR 255 and leave the stored "
    "tables unchanged; a minute period=2 table produces no record at the odd "
    "00:01 boundary and one record at the even 00:02 boundary, and hour/day "
    "period=1 tables produce freeze records at the 01:00 and midnight "
    "boundaries in flash",
    ("freeze", "698", "parameters"),
)
def freeze_scheme_parameters(ctx):
    init = ctx.run(cycles=10, scenario=INIT_SCENARIO)
    assert init.exit_code == 0, f"init run exited {init.exit_code}"

    minute = _freeze_write(2)
    hour = _freeze_write(1)
    day = _freeze_write(1)
    scenario = (
        f"at 2 uart 0 {_set(1, MINUTE_TABLE_OAD, minute).hex()}\n"
        f"at 3 uart 0 {_get(2, MINUTE_TABLE_OAD).hex()}\n"
        f"at 4 uart 0 {_set(3, HOUR_TABLE_OAD, hour).hex()}\n"
        f"at 5 uart 0 {_get(4, HOUR_TABLE_OAD).hex()}\n"
        f"at 6 uart 0 {_set(5, DAY_TABLE_OAD, day).hex()}\n"
        f"at 7 uart 0 {_get(6, DAY_TABLE_OAD).hex()}\n"
        f"at 8 uart 0 {_set(7, MINUTE_TABLE_OAD, _freeze_write(61)).hex()}\n"
        f"at 9 uart 0 {_get(8, MINUTE_TABLE_OAD).hex()}\n"
        f"at 10 uart 0 {_set(9, HOUR_TABLE_OAD, _freeze_write(25)).hex()}\n"
        f"at 11 uart 0 {_get(10, HOUR_TABLE_OAD).hex()}\n"
        f"at 12 uart 0 {_set(11, DAY_TABLE_OAD, _freeze_write(29)).hex()}\n"
        f"at 13 uart 0 {_get(12, DAY_TABLE_OAD).hex()}\n"
        f"at 15 uart 0 {_record_request(13, MINUTE_RECORD_OAD, CAPTURE_OAD).hex()}\n"
        f"at 72 uart 0 {_record_request(14, MINUTE_RECORD_OAD, CAPTURE_OAD).hex()}\n"
    )
    run = ctx.run(
        cycles=80,
        start_time="2026-11-11 00:00:50",
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=scenario,
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    apdus = _apdus(run)
    assert len(apdus) == 14, [apdu.hex() for apdu in apdus]

    tables = (
        (0, 1, MINUTE_TABLE_OAD, minute),
        (2, 3, HOUR_TABLE_OAD, hour),
        (4, 5, DAY_TABLE_OAD, day),
    )
    for set_index, get_index, oad, expected in tables:
        piid, dar = protocol.parse_set_response(apdus[set_index])
        assert (piid, dar) == (set_index + 1, 0), (hex(oad), piid, dar)
        got_oad, data = _get_raw(apdus[get_index])
        assert got_oad == oad, (hex(oad), hex(got_oad), apdus[get_index].hex())
        assert data == expected, (hex(oad), data.hex())

    for set_index, get_index, oad, unchanged in (
        (6, 7, MINUTE_TABLE_OAD, minute),
        (8, 9, HOUR_TABLE_OAD, hour),
        (10, 11, DAY_TABLE_OAD, day),
    ):
        piid, dar = protocol.parse_set_response(apdus[set_index])
        assert piid == set_index + 1 and dar != 0, (hex(oad), piid, dar)
        got_oad, data = _get_raw(apdus[get_index])
        assert got_oad == oad, (hex(oad), hex(got_oad))
        assert data == unchanged, (hex(oad), data.hex())

    odd_count, _ = _record(apdus[12])
    assert odd_count == 0, apdus[12].hex()
    even_count, body = _record(apdus[13])
    assert even_count == 1, apdus[13].hex()
    assert body == MINUTE_RECORD, body.hex()

    hour_run = ctx.run(
        cycles=14,
        start_time="2026-11-11 00:59:50",
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=f"at 2 uart 0 {_set(1, HOUR_TABLE_OAD, hour).hex()}\n",
    )
    assert hour_run.exit_code == 0, f"hour run exited {hour_run.exit_code}"
    hour_apdus = _apdus(hour_run)
    assert len(hour_apdus) == 1, [apdu.hex() for apdu in hour_apdus]
    assert protocol.parse_set_response(hour_apdus[0]) == (1, 0)
    hour_log = storage.freeze_records(hour_run.eeprom, hour_run.flash)["hour"]
    assert hour_log.manager.checksum_ok, hour_log.manager
    assert hour_log.manager.count == 1, hour_log.manager
    assert [record.timestamp for record in hour_log.records] == [
        datetime(2026, 11, 11, 1, 0, tzinfo=timezone.utc)
    ]

    day_run = ctx.run(
        cycles=14,
        start_time="2026-11-11 23:59:50",
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=f"at 2 uart 0 {_set(1, DAY_TABLE_OAD, day).hex()}\n",
    )
    assert day_run.exit_code == 0, f"day run exited {day_run.exit_code}"
    day_apdus = _apdus(day_run)
    assert len(day_apdus) == 1, [apdu.hex() for apdu in day_apdus]
    assert protocol.parse_set_response(day_apdus[0]) == (1, 0)
    day_log = storage.freeze_records(day_run.eeprom, day_run.flash)["day"]
    assert day_log.manager.checksum_ok, day_log.manager
    assert day_log.manager.count == 1, day_log.manager
    assert [record.timestamp for record in day_log.records] == [
        datetime(2026, 11, 12, 0, 0, tzinfo=timezone.utc)
    ]


@case(
    "ACC-FRZ-010",
    "a real 698 SET of 0x50020300 with two minute schemes (scheme 0 period "
    "2 depth 1 capture 0x00000400; scheme 1 period 3 depth 55 capture "
    "0x00002400) is accepted and read back; MinFrez_Sectors records [0, 2, 5] "
    "for the 75-byte record, the two EEPROM managers point at the sector-0 "
    "and sector-2 flash regions holding the 00:02 and 00:03 records without "
    "clobbering each other, and 698 record readbacks select each scheme by "
    "its RCSD capture OAD",
    ("freeze", "698", "minute", "partition"),
)
def freeze_minute_partitions(ctx):
    init = ctx.run(cycles=10, scenario=INIT_SCENARIO)
    assert init.exit_code == 0, f"init run exited {init.exit_code}"

    table = _freeze_table([(2, CAPTURE_OAD, 1), (3, CAPTURE_OAD_1, 55)])
    scenario = (
        f"at 2 uart 0 {_set(1, MINUTE_TABLE_OAD, table).hex()}\n"
        f"at 3 uart 0 {_get(2, MINUTE_TABLE_OAD).hex()}\n"
        f"at 136 uart 0 {_record_request(3, MINUTE_RECORD_OAD, CAPTURE_OAD).hex()}\n"
        f"at 137 uart 0 {_record_request(4, MINUTE_RECORD_OAD, CAPTURE_OAD_1).hex()}\n"
    )
    run = ctx.run(
        cycles=140,
        start_time="2026-11-11 00:00:50",
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=scenario,
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    apdus = _apdus(run)
    assert len(apdus) == 4, [apdu.hex() for apdu in apdus]

    assert protocol.parse_set_response(apdus[0]) == (1, 0)
    got_oad, data = _get_raw(apdus[1])
    assert got_oad == MINUTE_TABLE_OAD, hex(got_oad)
    assert data == table, (data.hex(), table.hex())
    for index in (2, 3):
        count, body = _record(apdus[index])
        assert count == 1, apdus[index].hex()
        assert body == MINUTE_RECORD, body.hex()

    manager0 = storage._read_manager(run.eeprom, PARAMETER_BASE + 0)
    manager1 = storage._read_manager(run.eeprom, PARAMETER_BASE + 12)
    for manager in (manager0, manager1):
        assert manager.checksum_ok, manager
        assert manager.count == 1, manager
    assert (manager0.max_count, manager1.max_count) == (1, 55)
    assert manager0.unit_size == manager1.unit_size == 75
    per_sector = 4096 // manager0.unit_size

    def units(depth: int) -> int:
        return 1 + (depth + per_sector - 1) // per_sector

    expected_sectors = [0, units(1), units(1) + units(55)]
    sectors_raw = run.eeprom[
        PARAMETER_BASE + MINFREZ_SECTORS_OFFSET :
        PARAMETER_BASE + MINFREZ_SECTORS_OFFSET + 18
    ]
    sectors = [
        int.from_bytes(sectors_raw[index : index + 2], "little")
        for index in range(0, 18, 2)
    ]
    assert sectors == expected_sectors + [expected_sectors[2]] * 6, sectors

    expected_times = [
        datetime(2026, 11, 11, 0, 2, tzinfo=timezone.utc),
        datetime(2026, 11, 11, 0, 3, tzinfo=timezone.utc),
    ]
    for manager, low, high, expected_time in (
        (manager0, sectors[0], sectors[1], expected_times[0]),
        (manager1, sectors[1], sectors[2], expected_times[1]),
    ):
        region = run.flash[low * 4096 : high * 4096]
        block = storage.log_block(manager, region, name="minute")
        assert len(block.records) == 1, (low, high, block.records)
        record = block.records[0]
        assert record.timestamp == expected_time, (record.timestamp, expected_time)
        assert len(record.raw) == manager.unit_size, record.raw.hex()
        tail = region[manager.unit_size :]
        assert tail == b"\xff" * len(tail), (low, high, tail[:16].hex())

    overflow_start = sectors[2] * 4096
    assert run.flash[overflow_start : overflow_start + 4096] == b"\xff" * 4096
