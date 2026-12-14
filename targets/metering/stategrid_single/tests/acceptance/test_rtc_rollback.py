"""Clock rollback versus stored freeze records (ACC-RTC-005).

A first run initializes the parameter block and crosses midnight, writing one
day-freeze record on 2026-11-11. The later runs seed that image, cross the next
midnight, and real 698 time-sets move the clock:

* backward 13 s before the newest record: record_rollback_after_set_time must
  drop the reverted-window record, keep the older one byte-identical, and roll
  the sequence counter back so the re-created record reuses sequence 0;
* forward past the record: nothing is rolled back, so both records remain.

Both the flash image (storage.freeze_records) and the 698 record readback
(0x50040200) are asserted, so the case is not a tautology over one artifact.
"""
from __future__ import annotations

from datetime import datetime, timezone

from cases import case
import protocol
import storage

BLANK_SA = b"\xff" * 6
DAY_FREEZE_OAD = 0x50040200
DAY_FREEZE_SEQ_FIRST = 0xFFFFFFFF
DAY_FREEZE_1 = datetime(2026, 11, 11, 0, 0, tzinfo=timezone.utc)
DAY_FREEZE_2 = datetime(2026, 11, 12, 0, 0, tzinfo=timezone.utc)
# 698 A-XDR date_time_s encodings of DAY_FREEZE_1/2 used by the response body.
DAY_FREEZE_1_DT = bytes.fromhex("07ea0b0b000000")
DAY_FREEZE_2_DT = bytes.fromhex("07ea0b0c000000")
# A run: blank meter; the cover-open reboot initializes the parameter defaults,
# then the clock crosses midnight inside the same run.
INIT_SCENARIO = "at 0 cover open\nat 1 power off\nat 3 power on\n"

LAST_N = lambda n: b"\x09" + bytes([n])


def _frame(apdu: bytes) -> bytes:
    return protocol.build_frame(apdu, sa=BLANK_SA, ca=0x10, ctrl=0x43)


def _time_set(piid: int, value: str) -> str:
    return _frame(protocol.set_request(piid, 0x40000200,
                                       bytes.fromhex(value))).hex()


def _record_request(piid: int, n: int) -> str:
    """GET-Request-Record: 05 | 03 | PIID | OAD | RSD | RCSD-null | time tag."""
    apdu = (
        bytes([0x05, 0x03, piid])
        + DAY_FREEZE_OAD.to_bytes(4, "big")
        + LAST_N(n)
        + b"\x00"
        + b"\x00"
    )
    return _frame(apdu).hex()


def _apdus(run) -> list[bytes]:
    return [protocol.parse_frame(frame).apdu for frame in protocol.iter_698_frames(run.uart_tx)]


def _set_dar(run) -> int:
    for apdu in _apdus(run):
        if apdu[:1] == b"\x86":
            return protocol.parse_set_response(apdu)[1]
    raise AssertionError("no SET response")


def _record(apdu: bytes) -> tuple[int, bytes]:
    assert apdu[0] == 0x85 and apdu[1] == 0x03, apdu.hex()
    position = 8 + apdu[7] * 5
    assert apdu[position] == 0x01, apdu.hex()
    return apdu[position + 1], apdu[position + 2 :]


def _record_meta(body: bytes) -> tuple[int, bytes]:
    assert body[0] == 0x06, body.hex()
    assert body[5] == 0x1C, body.hex()
    return int.from_bytes(body[1:5], "big"), body[6:13]


def _records(run) -> list[tuple[int, bytes]]:
    return [_record(apdu) for apdu in _apdus(run) if apdu[:2] == b"\x85\x03"]


@case(
    "ACC-RTC-005",
    "after a cross-day freeze, a backward 698 time-set removes only the record "
    "and sequence entry of the reverted window while the older record stays "
    "byte-identical in flash and readable through 698; a forward time-set "
    "leaves both records, and re-crossing midnight after the rollback reuses "
    "the rolled-back sequence",
    ("freeze", "rtc", "rollback"),
)
def clock_rollback_keeps_freeze_records(ctx):
    first = ctx.run(cycles=14, start_time="2026-11-10 23:59:55",
                    scenario=INIT_SCENARIO)
    assert first.exit_code == 0, f"seed run exited {first.exit_code}"
    seed_day = storage.freeze_records(first.eeprom, first.flash)["day"]
    assert seed_day.manager.checksum_ok, seed_day.manager
    assert seed_day.manager.count == 1, seed_day.manager
    saved = seed_day.records[0]
    assert (saved.sequence, saved.timestamp) == (DAY_FREEZE_SEQ_FIRST, DAY_FREEZE_1)
    slot_bytes = saved.raw
    assert first.flash[
        storage.DAY_FREEZE_REGION_OFFSET
        : storage.DAY_FREEZE_REGION_OFFSET + len(slot_bytes)
    ] == slot_bytes

    # Backward set: 23:59:50 is 13 s before the current time and before the
    # newest day record, so the rollback drops that record and its sequence.
    backward = ctx.run(
        cycles=14,
        start_time="2026-11-11 23:59:55",
        seed_eeprom=first.eeprom,
        seed_flash=first.flash,
        scenario=(
            f"at 8 uart 0 {_time_set(1, '1c07ea0b0b173b32')}\n"
            f"at 12 uart 0 {_record_request(2, 1)}\n"
            f"at 13 uart 0 {_record_request(3, 2)}\n"
        ),
    )
    assert backward.exit_code == 0, f"firmware_sim exited {backward.exit_code}"
    assert _set_dar(backward) == 0
    rolled = storage.freeze_records(backward.eeprom, backward.flash)["day"]
    assert rolled.manager.checksum_ok, rolled.manager
    assert rolled.manager.count == 1, rolled.manager
    assert rolled.records == (saved,), rolled.records
    # The preserved slot did not move or pick up newer bytes.
    assert backward.flash[
        storage.DAY_FREEZE_REGION_OFFSET
        : storage.DAY_FREEZE_REGION_OFFSET + len(slot_bytes)
    ] == slot_bytes
    reads = _records(backward)
    assert len(reads) == 2, [body.hex() for _, body in reads]
    count, body = reads[0]
    seq, dt = _record_meta(body)
    assert count == 1, reads[0]
    assert (seq, dt) == (DAY_FREEZE_SEQ_FIRST, DAY_FREEZE_1_DT), body.hex()
    assert reads[1][0] == 0, reads[1]

    # Forward control: 00:00:10 is after the newest record, so no rollback and
    # both day-freeze records survive. Same seed and start time as above.
    forward = ctx.run(
        cycles=14,
        start_time="2026-11-11 23:59:55",
        seed_eeprom=first.eeprom,
        seed_flash=first.flash,
        scenario=(
            f"at 8 uart 0 {_time_set(1, '1c07ea0b0c00000a')}\n"
            f"at 12 uart 0 {_record_request(2, 1)}\n"
            f"at 13 uart 0 {_record_request(3, 2)}\n"
        ),
    )
    assert forward.exit_code == 0, f"firmware_sim exited {forward.exit_code}"
    assert _set_dar(forward) == 0
    kept = storage.freeze_records(forward.eeprom, forward.flash)["day"]
    assert kept.manager.checksum_ok, kept.manager
    assert kept.manager.count == 2, kept.manager
    assert kept.records[0] == saved, kept.records
    assert (kept.records[1].sequence, kept.records[1].timestamp) == (0, DAY_FREEZE_2)
    reads = _records(forward)
    assert len(reads) == 2, [body.hex() for _, body in reads]
    seq, dt = _record_meta(reads[0][1])
    assert (reads[0][0], seq, dt) == (1, 0, DAY_FREEZE_2_DT), reads[0][1].hex()
    seq, dt = _record_meta(reads[1][1])
    assert (reads[1][0], seq, dt) == (1, DAY_FREEZE_SEQ_FIRST, DAY_FREEZE_1_DT)

    # Backward set again, then keep running so the clock reaches the next
    # midnight. The re-created record takes the rolled-back sequence 0 (the
    # value the forward control's first new record has), not 1.
    reused = ctx.run(
        cycles=23,
        start_time="2026-11-11 23:59:55",
        seed_eeprom=first.eeprom,
        seed_flash=first.flash,
        scenario=(
            f"at 8 uart 0 {_time_set(1, '1c07ea0b0b173b32')}\n"
            f"at 12 uart 0 {_record_request(2, 1)}\n"
            f"at 21 uart 0 {_record_request(3, 1)}\n"
            f"at 22 uart 0 {_record_request(4, 2)}\n"
        ),
    )
    assert reused.exit_code == 0, f"firmware_sim exited {reused.exit_code}"
    assert _set_dar(reused) == 0
    again = storage.freeze_records(reused.eeprom, reused.flash)["day"]
    assert again.manager.checksum_ok, again.manager
    assert again.manager.count == 2, again.manager
    assert again.records[0] == saved, again.records
    assert (again.records[1].sequence, again.records[1].timestamp) == (0, DAY_FREEZE_2)
    assert again.records[1].sequence == kept.records[1].sequence
    reads = _records(reused)
    assert len(reads) == 3, [body.hex() for _, body in reads]
    seq, dt = _record_meta(reads[0][1])
    assert (reads[0][0], seq, dt) == (1, DAY_FREEZE_SEQ_FIRST, DAY_FREEZE_1_DT)
    seq, dt = _record_meta(reads[1][1])
    assert (reads[1][0], seq, dt) == (1, 0, DAY_FREEZE_2_DT)
    seq, dt = _record_meta(reads[2][1])
    assert (reads[2][0], seq, dt) == (1, DAY_FREEZE_SEQ_FIRST, DAY_FREEZE_1_DT)
