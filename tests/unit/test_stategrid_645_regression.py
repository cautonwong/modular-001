#!/usr/bin/env python3
"""DL/T 645 regression: DI families, freeze/event, security and blocked upgrade.

Run against the real host target (firmware_sim). The script locks the existing
645 semantics before backend refactors: reads for the 00/01/02/04/05/06/A6/A8
DI families, factory-mode writes and persistence, freeze/event clear control
paths, password authentication, and the blocked 0xFA/online upgrade flows.
"""
from __future__ import annotations

import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests" / "acceptance"))
sys.path.insert(0, str(ROOT / "targets" / "metering" / "stategrid_single" / "tests" / "acceptance"))

from sim import EEPROM_SIZE, SimHarness  # noqa: E402
import parameters  # noqa: E402
import protocol  # noqa: E402

ADDRESS = b"\xff" * 6
WILDCARD = b"\xaa" * 6
PASSWORD = b"\x02\x00\x00\x00"
OFFSET = protocol.DATA_OFFSET


def frame(control: int, data: bytes, address: bytes = ADDRESS,
          long_length: bool = False) -> bytes:
    length = len(data).to_bytes(2, "little") if long_length else bytes([len(data)])
    body = bytes([0x68]) + address + bytes([0x68, control]) + length
    body += bytes((byte + OFFSET) & 0xFF for byte in data)
    return body + bytes([protocol.checksum(body), 0x16])


def read_di(data_id: str, tail: bytes = b"") -> bytes:
    return frame(0x11, protocol.data_id_bytes(data_id) + tail)


def write_di(data_id: str, payload: bytes) -> bytes:
    return frame(0x14, protocol.data_id_bytes(data_id) + PASSWORD
                 + b"\x00\x00\x00\x00" + payload)


def factory_mode() -> bytes:
    return write_di("A8000100", b"\xfb")


def decode(frame_bytes: bytes) -> tuple[str, int, bytes]:
    address, control, raw = protocol.parse_frame_645(frame_bytes)
    return address, control, bytes((byte - OFFSET) & 0xFF for byte in raw)


def run(ctx, requests: list[bytes], *, cycles: int | None = None,
        seed_eeprom: bytes | None = None, start: str = "2024-01-02 23:59:50",
        tail: str = ""):
    lines = [f"at {index} uart 0 {request.hex()}"
             for index, request in enumerate(requests, 1)]
    return ctx.run(
        cycles=cycles if cycles is not None else len(requests) + 4,
        scenario="\n".join(lines) + "\n" + tail,
        seed_eeprom=seed_eeprom,
        start_time=start,
    )


def responses(run_result):
    return [decode(item) for item in protocol.iter_645_frames(run_result.uart_tx)]


def assert_read(data_id: str, item: tuple[str, int, bytes], length: int):
    address, control, data = item
    assert address == "ffffffffffff", address
    assert control == 0x91, f"{data_id}: {control:#04x}"
    assert data[:4] == protocol.data_id_bytes(data_id), data.hex()
    assert len(data) == 4 + length, f"{data_id}: {data.hex()}"
    return data[4:]


def assert_success(item: tuple[str, int, bytes]):
    address, control, data = item
    assert address == "ffffffffffff", address
    assert control == 0x94, f"write response control {control:#04x}"
    assert data == b"", data.hex()


def test_reads_and_writes(ctx):
    reads = [
        ("00010000", 4),   # 00 energy
        ("01010000", 1),   # 01 family: rejected with ID error
        ("02010100", 2),   # 02 voltage
        ("02020100", 3),   # 02 current
        ("04000101", 4),   # 04 date
        ("04001104", 8),   # 04 report mode
        ("A6000300", 8),   # A6 adjustment block
        ("A6000305", 4),   # A6 ADJ_Other
        ("A8000100", 1),   # A8 factory mode
        ("A8F00002", 4),   # A8 alarm bytes
        ("A8F00052", 1),   # A8 anti-creep
    ]
    requests = [read_di(data_id) for data_id, _ in reads]
    result = run(ctx, requests, cycles=len(requests) + 4)
    assert result.exit_code == 0, result.exit_code
    items = responses(result)
    assert len(items) == len(reads), result.uart_tx.hex()
    cursor = 0
    for data_id, length in reads:
        item = items[cursor]
        cursor += 1
        if data_id == "01010000":
            address, control, data = item
            assert address == "ffffffffffff", address
            assert control == 0xD1, hex(control)
            assert data == b"\x02", data.hex()
        else:
            assert_read(data_id, item, length)

    # 05 freeze and 06 load-profile records keep their packed wire shapes.
    from test_dl645_record import _hour_image, _minute_image, _freeze_time_at
    freeze_tail = bytes.fromhex("010000030124")
    freeze_requests = [
        read_di("05040001"), read_di("05040101"), read_di("05040201"),
        read_di("0504FF01"),
    ]
    freeze_lines = [f"at {cycle} uart 0 {request.hex()}"
                    for cycle, request in enumerate(freeze_requests, 17)]
    freeze_run = ctx.run(
        cycles=22,
        scenario="\n".join(freeze_lines) + "\n",
        seed_eeprom=_hour_image(),
        start_time="2024-01-02 23:59:50",
    )
    assert freeze_run.exit_code == 0, freeze_run.exit_code
    freeze_items = responses(freeze_run)
    time_bytes = assert_read("05040001", freeze_items[0], 5)
    assert time_bytes == _freeze_time_at(10), time_bytes.hex()
    assert assert_read("05040101", freeze_items[1], 4) == b"\x00" * 4
    assert assert_read("05040201", freeze_items[2], 4) == b"\x00" * 4
    block = assert_read("0504FF01", freeze_items[3], 16)
    assert block == (time_bytes + b"\xaa" + b"\x00" * 4 + b"\xaa"
                     + b"\x00" * 4 + b"\xaa"), block.hex()

    load_requests = [
        read_di("06100101", freeze_tail),
        read_di("06100601", freeze_tail),
    ]
    load_lines = [f"at {cycle} uart 0 {request.hex()}"
                  for cycle, request in enumerate(load_requests, 17)]
    load_run = ctx.run(
        cycles=21,
        scenario="\n".join(load_lines) + "\n",
        seed_eeprom=_minute_image(),
        start_time="2024-01-02 23:59:50",
    )
    assert load_run.exit_code == 0, load_run.exit_code
    load_items = responses(load_run)
    assert_load_ok = assert_read("06100101", load_items[0], 7)
    assert assert_load_ok == _freeze_time_at(10) + b"\x00\x00", assert_load_ok.hex()
    assert assert_read("06100601", load_items[1], 9) == _freeze_time_at(10) + b"\x00" * 4

    # Factory-mode writes of 04/A6/A8 DIs answer success, read back, and persist.
    write_run = run(
        ctx,
        [
            factory_mode(),
            write_di("04000207", b"\x03"),
            write_di("0400040F", bytes.fromhex("0102030405060708090a0b")),
            write_di("04001104", bytes.fromhex("0102030405060708")),
            write_di("A6000305", bytes.fromhex("11223344")),
            write_di("A8F00052", b"\x01"),
            read_di("04000207"), read_di("0400040F"), read_di("04001104"),
            read_di("A6000305"), read_di("A8F00052"),
        ],
        cycles=20,
    )
    assert write_run.exit_code == 0, write_run.exit_code
    written = responses(write_run)
    assert len(written) == 11, write_run.uart_tx.hex()
    for index in range(6):
        assert_success(written[index])
    assert assert_read("04000207", written[6], 1) == b"\x03"
    assert assert_read("0400040F", written[7], 11) == bytes.fromhex(
        "0a0806040a080604050403"
    )
    assert assert_read("04001104", written[8], 8) == bytes.fromhex("0102030405060708")
    assert_read("A6000305", written[9], 4)
    assert_read("A8F00052", written[10], 1)

    restarted = run(ctx, [read_di("04000207"), read_di("04001104"),
                          read_di("A6000305")],
                    cycles=8, seed_eeprom=write_run.eeprom)
    assert restarted.exit_code == 0, restarted.exit_code
    restarted_items = responses(restarted)
    assert assert_read("04000207", restarted_items[0], 1) == b"\x03"
    assert assert_read("04001104", restarted_items[1], 8) == bytes.fromhex(
        "0102030405060708"
    )
    assert assert_read("A6000305", restarted_items[2], 4) == bytes.fromhex("11223344")


def test_freeze_and_events(ctx):
    # Broadcast check-freeze request (C=16), event clear (C=1B) with the right
    # password, and the power-off event read lock the freeze/event control path.
    freeze = frame(0x16, bytes([0x12, 0x31, 0x23, 0x59]))
    clear = frame(0x1B, PASSWORD + b"\x00\x00\x00\x00" + b"\xff\xff\xff\xff")
    result = run(
        ctx,
        [factory_mode(), freeze, clear],
        cycles=14,
        tail="at 8 uart 0 " + read_di("03110001").hex() + "\n",
        start="2024-01-02 23:59:50",
    )
    assert result.exit_code == 0, result.exit_code
    items = responses(result)
    assert len(items) >= 3, result.uart_tx.hex()
    assert_success(items[0])
    assert items[1][1] in (0x96, 0xD6), items[1]
    assert items[2][1] == 0x9B and items[2][2] == b"", items[2]

    # A power-off/on cycle records the event and the 645 read returns the
    # recorded BCD start time with the unfilled tail.
    event_run = ctx.run(
        cycles=11,
        scenario=(
            "at 2 power off\nat 5 power on\n"
            f"at 8 uart 0 {read_di('03110001').hex()}\n"
            f"at 9 uart 0 {read_di('03110000').hex()}\n"
        ),
        start_time="2024-01-02 23:59:50",
    )
    assert event_run.exit_code == 0, event_run.exit_code
    event_items = responses(event_run)
    assert len(event_items) == 2, event_run.uart_tx.hex()
    from test_dl645_record import _time_at
    block = assert_read("03110001", event_items[0], 12)
    assert block == _time_at(2) + b"\xff" * 6, block.hex()
    assert assert_read("03110000", event_items[1], 3) == b"\x00\x00\x00"


def test_security_auth(ctx):
    wrong = frame(0x1B, bytes([0x02, 0, 0, 0]) + b"\x00\x00\x00\x00"
                  + b"\xff\xff\xff\xff")
    right = frame(0x1B, bytes([0x02, 0x56, 0x34, 0x12]) + b"\x00\x00\x00\x00"
                  + b"\xff\xff\xff\xff")
    seed = bytearray(b"\xff" * EEPROM_SIZE)
    seed[18138] = 0
    seed = parameters.set_parameters(bytes(seed), {"password02": b"\x02\x56\x34\x12"})
    bad_run = run(ctx, [wrong], cycles=10, seed_eeprom=seed,
                  tail="at 4 power off\nat 6 power on\n")
    assert bad_run.exit_code == 0, bad_run.exit_code
    bad_items = responses(bad_run)
    assert len(bad_items) == 1, bad_run.uart_tx.hex()
    assert bad_items[0][1] == 0xDB and bad_items[0][2] == b"\x04", bad_items[0]
    assert bad_run.eeprom[18138] == 1

    seed = bytearray(b"\xff" * EEPROM_SIZE)
    seed[18138] = 1
    seed = parameters.set_parameters(bytes(seed), {"password02": b"\x02\x56\x34\x12"})
    good_run = run(ctx, [right], cycles=10, seed_eeprom=seed,
                   tail="at 4 power off\nat 6 power on\n")
    assert good_run.exit_code == 0, good_run.exit_code
    good_items = responses(good_run)
    assert len(good_items) == 1, good_run.uart_tx.hex()
    assert good_items[0][1] == 0x9B and good_items[0][2] == b"", good_items[0]
    assert good_run.eeprom[18138] == 0

    # An all-0xFF password block is the production unconfigured state and must
    # fail closed even when the request repeats eight/three 0xFF bytes.
    unconfigured = frame(0x1B, b"\x02\xff\xff\xff" + b"\x00\x00\x00\x00"
                         + b"\xff\xff\xff\xff")
    seed = bytearray(b"\xff" * EEPROM_SIZE)
    seed[18138] = 0
    seed = parameters.set_parameters(
        bytes(seed), {"password02": b"\xff\xff\xff\xff"}
    )
    unconfigured_run = run(ctx, [unconfigured], cycles=10, seed_eeprom=seed,
                           tail="at 4 power off\nat 6 power on\n")
    assert unconfigured_run.exit_code == 0, unconfigured_run.exit_code
    unconfigured_items = responses(unconfigured_run)
    assert len(unconfigured_items) == 1, unconfigured_run.uart_tx.hex()
    assert unconfigured_items[0][1] == 0xDB
    assert unconfigured_items[0][2] == b"\x04", unconfigured_items[0]
    assert unconfigured_run.eeprom[18138] == 1

    # Plaintext parameter write is rejected outside factory mode.
    write = write_di("04000207", b"\x03")
    denied = run(ctx, [write], cycles=6)
    assert denied.exit_code == 0, denied.exit_code
    denied_items = responses(denied)
    assert len(denied_items) == 1, denied.uart_tx.hex()
    assert denied_items[0][1] == 0xD4, denied_items[0]


def test_blocked_upgrade(ctx):
    password = b"\x03\xff\xff\xff"

    def oad_frame(oad: int, payload: bytes) -> bytes:
        return frame(0xFA, oad.to_bytes(4, "little") + payload, long_length=True)

    def image_write(process_id: int, payload: bytes) -> bytes:
        return frame(0x04, process_id.to_bytes(2, "little") + password + payload)

    oad_start, oad_data, oad_bitmap = 0x304000FF, 0x304000EE, 0x304000DD
    header = ((0xEF87).to_bytes(2, "little") + (0x1234).to_bytes(2, "little")
              + (16).to_bytes(2, "little") + (2).to_bytes(2, "little")
              + (32).to_bytes(4, "little"))
    data_payload = b"\x00\x00" + b"\x10\x00" + bytes(range(16))
    first = run(
        ctx,
        [
            oad_frame(oad_start, header),
            oad_frame(oad_data, data_payload),
            oad_frame(oad_bitmap, b"\x11\x00"),
            frame(0xFA, bytes.fromhex("112233440000"), long_length=True),
        ],
        cycles=8,
    )
    assert first.exit_code == 0, first.exit_code
    first_items = responses(first)
    assert len(first_items) == 4, first.uart_tx.hex()
    assert first_items[0] == ("ffffffffffff", 0xFA,
                              oad_start.to_bytes(4, "little") + b"\x00")
    assert first_items[1] == ("ffffffffffff", 0xFA,
                              oad_data.to_bytes(4, "little") + b"\x03")
    assert first_items[2] == ("ffffffffffff", 0xFA,
                              oad_bitmap.to_bytes(4, "little"))
    assert first_items[3] == ("ffffffffffff", 0xFA, bytes.fromhex("11223344"))
    assert first.eeprom[:59] == b"\xff" * 59
    assert first.eeprom[1024:1024 + 59] == b"\xff" * 59
    assert first.non_ff_flash() == 0

    bad_magic = run(ctx, [oad_frame(oad_start, b"\x00\x00" + header[2:])],
                    cycles=4)
    assert bad_magic.exit_code == 0, bad_magic.exit_code
    bad_items = responses(bad_magic)
    assert bad_items[0] == ("ffffffffffff", 0xFA,
                            oad_start.to_bytes(4, "little") + b"\x01")

    restart = run(ctx, [oad_frame(oad_data, data_payload)], cycles=4,
                  seed_eeprom=first.eeprom)
    assert restart.exit_code == 0, restart.exit_code
    restart_items = responses(restart)
    assert restart_items[0] == ("ffffffffffff", 0xFA,
                                oad_data.to_bytes(4, "little") + b"\x01")

    # Online upgrade: CB50/CB51 answers, CAFD data is compiled out and returns
    # error 01 without writing flash.
    init = image_write(0xCB50, b"\x01")
    mode = image_write(0xCB51, b"\x02")
    block_header = (2).to_bytes(4, "big") + (1).to_bytes(4, "big")
    cadf = image_write(0xCAFD, block_header + bytes(196))
    online = run(ctx, [init, mode, cadf], cycles=7)
    assert online.exit_code == 0, online.exit_code
    online_items = responses(online)
    assert len(online_items) == 3, online.uart_tx.hex()
    assert online_items[0][1] == 0x84 and online_items[0][2] == b"\x50\xcb\x01"
    assert online_items[1][1] == 0x84 and online_items[1][2] == b"\x51\xcb\x02"
    assert online_items[2][1] == 0xC4 and online_items[2][2] == b"\x01"
    assert online.eeprom[:4] == b"\x02\x02\xc4\x00"
    assert online.non_ff_flash() == 0


def main() -> int:
    binary = Path(sys.argv[1]).resolve()
    harness = SimHarness(binary, ROOT, timeout=90)
    tests = (
        test_reads_and_writes,
        test_freeze_and_events,
        test_security_auth,
        test_blocked_upgrade,
    )
    with tempfile.TemporaryDirectory(prefix="sg645-reg-") as work:
        for index, test in enumerate(tests):
            case_dir = Path(work) / test.__name__
            case_dir.mkdir()
            test(harness.context(case_dir))
            print(f"PASS {test.__name__}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
