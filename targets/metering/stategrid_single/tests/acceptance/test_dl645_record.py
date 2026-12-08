"""645 record/load read acceptance: event, freeze, settlement and load classes.

Every expected byte is derived from the scenario and the DL/T 645 record wire
format, never from the implementation: the event time is the simulator cycle
time encoded as BCD ss-mm-hh-DD-MM-YY, the freeze time is BCD
mm-hh-DD-MM-YY, and the record fill bytes are the legacy constants
(0xFF "not in the capture list", 0x00 "no record").

The record DIs are refused by the prepayment filter on a blank static block,
so seeded cases set factory_mode (byte 82 of the control-block static
section). The capture-list entries are seeded at their parameter_item[]
offsets so the freeze/load engines store real capture values, and the log
managers are decoded with tests/acceptance/storage.py to prove the record
exists before its wire image is asserted.
"""
from __future__ import annotations

from datetime import datetime, timedelta

from cases import case

import parameters
import protocol
import storage

BLANK_ADDRESS = b"\xff" * 6
PARAMETER_BASE = storage.EEPROM_PARAMETER_BLOCK_OFFSET
STATIC_BASE = storage.EEPROM_STATIC_BLOCK_OFFSET
BLANK_IMAGE = b"\xff" * storage.EEPROM_SIZE
START = "2024-01-02 23:59:50"
START_DT = datetime(2024, 1, 2, 23, 59, 50)

# parameter_item[] offsets (nd698_core.c walk). The entries are seeded with
# the same data-plus-checksum shape update_verify writes.
HOUR_FREEZE_OAD_OFFSET = 2316
MINUTE_FREEZE_OAD_OFFSET = 2253
BILL_FREEZE_OAD_OFFSET = 2442
HOUR_FREEZE_PERIOD_OFFSET = 3413
HOUR_FREEZE_START_OFFSET = 3418
MINUTE_SCHEME_OFFSET = 3387
MINUTE_PERIOD_OFFSET = 3463
MINUTE_MODE_OFFSET = 5111
BILL_SCHEDULE_OFFSET = 3423
BALANCE_TIME_OFFSET = 6728
LAST_BILL_TIME_OFFSET = 3917
FACTOR_MODE_OFFSET = 82

# Legacy record fill bytes (ctl_11_record.h and _record_data_package_01_645).
FILL_NO_RECORD = 0x00
FILL_NO_OBJECT = 0xFF
AA_SEPARATOR = 0xAA

TIME6 = 6
TIME5 = 5


def _frame(address: bytes, control: int, data: bytes) -> bytes:
    body = bytes([0x68]) + address + bytes([0x68, control, len(data)])
    body += bytes((byte + protocol.DATA_OFFSET) & 0xFF for byte in data)
    return body + bytes([protocol.checksum(body), 0x16])


def _read(address: bytes, data_id: str, tail: bytes = b"") -> bytes:
    return _frame(address, 0x11, protocol.data_id_bytes(data_id) + tail)


def _decode(frame: bytes) -> tuple[str, int, bytes]:
    address, control, raw = protocol.parse_frame_645(frame)
    return address, control, bytes((byte - protocol.DATA_OFFSET) & 0xFF for byte in raw)


def _run(ctx, requests: list[bytes], *, cycles: int, seed_eeprom=None,
         seed_flash=None, tail: str = ""):
    lines = [f"at {index} uart 0 {request.hex()}"
             for index, request in enumerate(requests, 1)]
    return ctx.run(
        cycles=cycles,
        scenario="\n".join(lines) + "\n" + tail,
        seed_eeprom=seed_eeprom,
        seed_flash=seed_flash,
        start_time=START,
    )


def _scenario_run(ctx, lines: list[str], *, cycles: int, seed_eeprom=None,
                  start: str = START):
    return ctx.run(
        cycles=cycles,
        scenario="\n".join(lines) + "\n",
        seed_eeprom=seed_eeprom,
        start_time=start,
    )


def _bcd(value: int) -> int:
    return (value // 10) * 16 + value % 10


def _time_at(cycle: int) -> bytes:
    """Record time at a simulator cycle: BCD ss mm hh DD MM YY."""
    when = START_DT + timedelta(seconds=cycle)
    return bytes([_bcd(when.second), _bcd(when.minute), _bcd(when.hour),
                  _bcd(when.day), _bcd(when.month), _bcd(when.year - 2000)])


def _freeze_time_at(cycle: int) -> bytes:
    """Freeze time at a simulator cycle: BCD mm hh DD MM YY."""
    when = START_DT + timedelta(seconds=cycle)
    return bytes([_bcd(when.minute), _bcd(when.hour), _bcd(when.day),
                  _bcd(when.month), _bcd(when.year - 2000)])


def _entry(image: bytearray, offset: int, data: bytes) -> None:
    """Write a variable-size parameter entry with its update_verify checksum."""
    image[PARAMETER_BASE + offset:PARAMETER_BASE + offset + len(data)] = data
    checksum = storage.checksum16(bytes(data))
    trailer = PARAMETER_BASE + offset + len(data)
    image[trailer:trailer + 2] = checksum.to_bytes(2, "big")


def _entry61(image: bytearray, offset: int, data: bytes) -> None:
    body = bytes(data) + b"\xff" * (61 - len(data))
    _entry(image, offset, body)


def _factory_mode(image: bytearray) -> None:
    image[STATIC_BASE + FACTOR_MODE_OFFSET] = 0x01
    data = bytes(image[STATIC_BASE + 1:STATIC_BASE + 128])
    checksum = storage.checksum16(data)
    image[STATIC_BASE + 128:STATIC_BASE + 132] = checksum.to_bytes(4, "little")


def _base_image() -> bytearray:
    return bytearray(parameters.set_parameters(BLANK_IMAGE, {"meter_const": 3200}))


def _capture_list(*oads: int) -> bytes:
    return bytes([len(oads)]) + b"".join(oad.to_bytes(4, "big") for oad in oads)


def _hour_image() -> bytes:
    image = _base_image()
    _entry61(image, HOUR_FREEZE_OAD_OFFSET, _capture_list(0x00100401, 0x00200401))
    _entry(image, HOUR_FREEZE_PERIOD_OFFSET, bytes([1, 0, 1]))
    _entry(image, HOUR_FREEZE_START_OFFSET, bytes([0, 0, 0]))
    _factory_mode(image)
    return bytes(image)


def _minute_image() -> bytes:
    image = _base_image()
    _entry61(image, MINUTE_FREEZE_OAD_OFFSET,
             _capture_list(0x00100401, 0x00200401, 0x20000200, 0x20010200,
                           0x20010400, 0x20040200, 0x200A0200))
    _entry(image, MINUTE_SCHEME_OFFSET, bytes([1, 0, 1] + [0, 0, 0] * 7))
    _entry(image, MINUTE_PERIOD_OFFSET, bytes([0, 1] + [0, 0] * 14))
    _entry(image, MINUTE_MODE_OFFSET, bytes([0, 1, 1, 1, 1, 1, 1, 1, 1]))
    _factory_mode(image)
    return bytes(image)


def _bill_image() -> bytes:
    image = _base_image()
    _entry61(image, BILL_FREEZE_OAD_OFFSET,
             _capture_list(0x00000400, 0x00100400, 0x00200400, 0x20310200))
    _entry(image, BILL_SCHEDULE_OFFSET, bytes([1, 0, 1]))
    _entry(image, BALANCE_TIME_OFFSET, bytes([1, 0, 0x63, 0, 0x63, 0]))
    _entry(image, LAST_BILL_TIME_OFFSET, bytes([24, 1, 1, 0, 0, 0]))
    _factory_mode(image)
    return bytes(image)


def _assert_response(run, index: int, data_id: str, length: int) -> bytes:
    frames = protocol.iter_645_frames(run.uart_tx)
    assert index < len(frames), run.uart_tx.hex()
    address, control, data = _decode(frames[index])
    assert address == "ffffffffffff", address
    assert control == 0x91, hex(control)
    assert data[:4] == protocol.data_id_bytes(data_id), data.hex()
    assert len(data) == 4 + length, data.hex()
    return data[4:]


@case(
    "ACC-645-017",
    "a power-off event read (DI 03110001) packs the start record: the cycle-2 "
    "BCD start time and the not-yet-generated end time fill; the event count "
    "DI 03110000 returns three BCD bytes of the stored sequence",
    ("645", "record", "event"),
)
def power_off_event_record(ctx):
    run = _scenario_run(
        ctx,
        [
            "at 2 power off",
            "at 5 power on",
            f"at 8 uart 0 {_read(BLANK_ADDRESS, '03110001').hex()}",
            f"at 9 uart 0 {_read(BLANK_ADDRESS, '03110000').hex()}",
        ],
        cycles=11,
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    block = _assert_response(run, 0, "03110001", 12)
    assert block == _time_at(2) + b"\xff" * TIME6, block.hex()
    count = _assert_response(run, 1, "03110000", 3)
    assert count == b"\x00\x00\x00", count.hex()


@case(
    "ACC-645-018",
    "a week-table programming event read (DI 03300701) packs the cycle-1 "
    "start time, the four-byte programming-source fill and the one-byte "
    "week-table fill; DI 03300700 returns the event total count",
    ("645", "record", "event"),
)
def programming_event_record(ctx):
    set_frame = protocol.build_frame(
        protocol.set_request(1, 0x40130200, b"\x11\x01"),
        sa=BLANK_ADDRESS, ca=0x10, ctrl=0x43)
    run = _scenario_run(
        ctx,
        [
            f"at 1 uart 0 {set_frame.hex()}",
            f"at 4 uart 0 {_read(BLANK_ADDRESS, '03300701').hex()}",
            f"at 5 uart 0 {_read(BLANK_ADDRESS, '03300700').hex()}",
        ],
        cycles=8,
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    block = _assert_response(run, 0, "03300701", 11)
    assert block == _time_at(1) + b"\xff" * (4 + 1), block.hex()
    count = _assert_response(run, 1, "03300700", 3)
    assert count == b"\x00\x00\x00", count.hex()


@case(
    "ACC-645-019",
    "an hour-freeze read packs the stored record: DI 05040001 returns the "
    "BCD freeze time, DI 05040101/05040201 the rate-1/2 energy values, and "
    "DI 0504FF01 the whole record with 0xAA item separators",
    ("645", "record", "freeze"),
)
def hour_freeze_record_read(ctx):
    run = _scenario_run(
        ctx,
        [
            f"at 17 uart 0 {_read(BLANK_ADDRESS, '05040001').hex()}",
            f"at 18 uart 0 {_read(BLANK_ADDRESS, '05040101').hex()}",
            f"at 19 uart 0 {_read(BLANK_ADDRESS, '05040201').hex()}",
            f"at 20 uart 0 {_read(BLANK_ADDRESS, '0504FF01').hex()}",
        ],
        cycles=22,
        seed_eeprom=_hour_image(),
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    hour = storage.freeze_records(run.eeprom, run.flash)["hour"]
    assert hour.manager.checksum_ok, hour.manager
    assert hour.manager.count == 1, hour.manager
    assert hour.manager.unit_size == 20, hour.manager
    record = hour.records[0]
    assert record.timestamp.strftime("%Y-%m-%d %H:%M:%S") == "2024-01-03 00:00:00"
    assert record.raw[5] == 0x1C, record.raw.hex()
    time_bytes = _assert_response(run, 0, "05040001", TIME5)
    assert time_bytes == _freeze_time_at(10), time_bytes.hex()
    rate1 = _assert_response(run, 1, "05040101", 4)
    assert rate1 == b"\x00\x00\x00\x00", rate1.hex()
    rate2 = _assert_response(run, 2, "05040201", 4)
    assert rate2 == b"\x00\x00\x00\x00", rate2.hex()
    block = _assert_response(run, 3, "0504FF01", 16)
    expected = (time_bytes + bytes([AA_SEPARATOR]) + rate1 +
                bytes([AA_SEPARATOR]) + rate2 + bytes([AA_SEPARATOR]))
    assert block == expected, block.hex()


@case(
    "ACC-645-020",
    "a load-profile read (DI 0610xx01) packs the first-record BCD time and "
    "the voltage, current and energy columns at their wire widths",
    ("645", "record", "load"),
)
def load_profile_record_read(ctx):
    tail = bytes.fromhex("010000030124")  # one record from 2024-01-03 00:00
    run = _scenario_run(
        ctx,
        [
            f"at 17 uart 0 {_read(BLANK_ADDRESS, '06100101', tail).hex()}",
            f"at 18 uart 0 {_read(BLANK_ADDRESS, '06100201', tail).hex()}",
            f"at 19 uart 0 {_read(BLANK_ADDRESS, '06100601', tail).hex()}",
        ],
        cycles=21,
        seed_eeprom=_minute_image(),
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    manager = storage._read_manager(run.eeprom, PARAMETER_BASE)
    assert manager.checksum_ok, manager
    assert manager.count == 1, manager
    assert manager.unit_size == 37, manager
    record = storage.log_block(manager, run.flash[0:4096], name="minute1").records[0]
    assert record.timestamp.strftime("%Y-%m-%d %H:%M:%S") == "2024-01-03 00:00:00"
    header = _freeze_time_at(10)
    voltage = _assert_response(run, 0, "06100101", TIME5 + 2)
    assert voltage == header + b"\x00\x00", voltage.hex()
    current = _assert_response(run, 1, "06100201", TIME5 + 3)
    assert current == header + b"\x00\x00\x00", current.hex()
    energy = _assert_response(run, 2, "06100601", TIME5 + 4)
    assert energy == header + b"\x00\x00\x00\x00", energy.hex()


@case(
    "ACC-645-021",
    "a settlement read packs the bill-freeze record: DI 00010001 returns the "
    "rate-1 energy and DI 000100FF the current plus twelve historical slots",
    ("645", "record", "settlement"),
)
def settlement_record_read(ctx):
    run = _scenario_run(
        ctx,
        [
            f"at 17 uart 0 {_read(BLANK_ADDRESS, '00010001').hex()}",
            f"at 18 uart 0 {_read(BLANK_ADDRESS, '000100FF').hex()}",
        ],
        cycles=20,
        seed_eeprom=_bill_image(),
        start="2024-01-31 23:59:50",
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    manager = storage._read_manager(run.eeprom, PARAMETER_BASE + 120)
    assert manager.checksum_ok, manager
    assert manager.count == 1, manager
    rate = _assert_response(run, 0, "00010001", 4)
    assert rate == b"\x00\x00\x00\x00", rate.hex()
    history = _assert_response(run, 1, "000100FF", 13 * 4)
    assert history == b"\x00" * (13 * 4), history.hex()


@case(
    "ACC-645-022",
    "switch-off and switch-on event block reads (DI 1D00FF01 / 1E00FF01) "
    "pack the trip and close BCD times followed by the capture fills",
    ("645", "record", "event"),
)
def switch_event_record_read(ctx):
    relay_oi = 0x8000
    trip = bytes.fromhex("0205110005f205020111001200001100")
    close = bytes.fromhex("0205110005f205020111011200001100")

    def action(piid: int, method: int, data: bytes) -> bytes:
        return protocol.build_frame(
            protocol.action_request(piid, relay_oi, method, param=data),
            sa=BLANK_ADDRESS, ca=0x10, ctrl=0x43)

    run = _scenario_run(
        ctx,
        [
            f"at 2 uart 0 {action(1, 0x81, trip).hex()}",
            f"at 8 uart 0 {action(2, 0x82, close).hex()}",
            f"at 12 uart 0 {_read(BLANK_ADDRESS, '1D00FF01').hex()}",
            f"at 13 uart 0 {_read(BLANK_ADDRESS, '1E00FF01').hex()}",
        ],
        cycles=16,
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    off = _assert_response(run, 0, "1D00FF01", 34)
    assert off[:TIME6] == _time_at(3), off.hex()
    assert off[TIME6:] == b"\xff" * 28, off.hex()
    on = _assert_response(run, 1, "1E00FF01", 34)
    assert on[:TIME6] == _time_at(9), on.hex()
    assert on[TIME6:] == b"\xff" * 28, on.hex()


@case(
    "ACC-645-023",
    "an over-current event block read (DI 1901FF01) packs the cycle-9 start "
    "time and the cycle-15 end time, each followed by capture fills",
    ("645", "record", "event"),
)
def over_current_record_read(ctx):
    threshold = 10000
    set_threshold = protocol.build_frame(
        protocol.set_request(1, 0x30050501,
                             b"\x05" + threshold.to_bytes(4, "big")),
        sa=BLANK_ADDRESS, ca=0x10, ctrl=0x43)
    set_duration = protocol.build_frame(
        protocol.set_request(2, 0x30050502, b"\x11\x03"),
        sa=BLANK_ADDRESS, ca=0x10, ctrl=0x43)
    lines = [
        f"at 1 uart 0 {set_threshold.hex()}",
        f"at 2 uart 0 {set_duration.hex()}",
    ]
    lines += [f"at {cycle} meter current 2" for cycle in range(5, 11)]
    lines += [f"at {cycle} meter current 0" for cycle in range(11, 17)]
    lines.append(f"at 18 uart 0 {_read(BLANK_ADDRESS, '1901FF01').hex()}")
    run = _scenario_run(ctx, lines, cycles=24)
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    block = _assert_response(run, 0, "1901FF01", 179)
    assert block[:TIME6] == _time_at(9), block[:TIME6].hex()
    assert block[109:109 + TIME6] == _time_at(15), block[109:115].hex()
