"""Storage pipeline consumer (ACC-STO-006).

`at N record <id>` calls stategrid_record_enqueue, the same entry the event
adapters use, so the record id lands on the firmware's record FIFO and is
consumed by the resource tick one per pass. The EventClrS record (id 18) has a
10-slot log in the EEPROM event block, so the case can assert both the drained
queue (sim-visible depth of the real FIFO) and the stored record bytes.
"""
from __future__ import annotations

from datetime import datetime, timezone

from cases import case
import protocol
import storage

BLANK_SA = b"\xff" * 6
EVENTCLR_RECORD_ID = 18  # EventClrS in domains/telemetry/events/event_id.h
EVENTCLR_OAD = 0x30150200
# record_item[] row order: 18 freeze managers, then the event managers; this
# row is the fifth event manager (OverCurrent, PowerOff, MeterWr, MeterClr,
# EventClr). Its 320-byte region follows the first four event regions.
EVENTCLR_MANAGER_OFFSET = storage.EEPROM_PARAMETER_BLOCK_OFFSET + 18 * 12 + 4 * 12
EVENTCLR_REGION_OFFSET = storage.EEPROM_EVENT_BLOCK_OFFSET + 630 + 3560 + 910 + 360
EVENTCLR_REGION_SIZE = 320
EVENTCLR_UNIT_SIZE = 24
EVENTCLR_DEPTH = 10
TIMES = [
    datetime(2026, 11, 11, 12, 0, 3, tzinfo=timezone.utc),
    datetime(2026, 11, 11, 12, 0, 4, tzinfo=timezone.utc),
    datetime(2026, 11, 11, 12, 0, 5, tzinfo=timezone.utc),
]

LAST_N = lambda n: b"\x09" + bytes([n])


def _frame(apdu: bytes) -> bytes:
    return protocol.build_frame(apdu, sa=BLANK_SA, ca=0x10, ctrl=0x43)


def _record_request(piid: int, n: int) -> str:
    """GET-Request-Record: 05 | 03 | PIID | OAD | RSD | RCSD-null | time tag."""
    apdu = (
        bytes([0x05, 0x03, piid])
        + EVENTCLR_OAD.to_bytes(4, "big")
        + LAST_N(n)
        + b"\x00"
        + b"\x00"
    )
    return _frame(apdu).hex()


def _apdus(run) -> list[bytes]:
    return [protocol.parse_frame(frame).apdu for frame in protocol.iter_698_frames(run.uart_tx)]


def _record(apdu: bytes) -> tuple[int, bytes]:
    assert apdu[0] == 0x85 and apdu[1] == 0x03, apdu.hex()
    position = 8 + apdu[7] * 5
    assert apdu[position] == 0x01, apdu.hex()
    return apdu[position + 1], apdu[position + 2 :]


def _meta(body: bytes) -> tuple[int, bytes]:
    assert body[0] == 0x06 and body[5] == 0x1C, body.hex()
    return int.from_bytes(body[1:5], "big"), body[6:13]


def _queue_depths(run) -> list[int]:
    prefix = "[sim] record-queue used="
    return [
        int(line[len(prefix):])
        for line in run.trace
        if line.startswith(prefix)
    ]


@case(
    "ACC-STO-006",
    "three record messages posted through the firmware record queue are each "
    "written to the EEPROM event log and readable through 698, while the queue "
    "depth observed from the real FIFO rises and then drains to zero; a fourth "
    "read returns no record",
    ("storage", "pipeline", "queue"),
)
def storage_pipeline_drains(ctx):
    run = ctx.run(
        cycles=14,
        verbose=True,
        start_time="2026-11-11 12:00:00",
        scenario=(
            "at 1 record_queue\n"
            f"at 2 record {EVENTCLR_RECORD_ID}\n"
            f"at 2 record {EVENTCLR_RECORD_ID}\n"
            f"at 2 record {EVENTCLR_RECORD_ID}\n"
            "at 3 record_queue\n"
            "at 6 record_queue\n"
            f"at 7 uart 0 {_record_request(1, 1)}\n"
            f"at 8 uart 0 {_record_request(2, 2)}\n"
            f"at 9 uart 0 {_record_request(3, 3)}\n"
            f"at 10 uart 0 {_record_request(4, 4)}\n"
        ),
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    # The enqueue ran through the firmware API and the resource tick consumed
    # one record per pass: two bytes per id, so four bytes are still queued
    # when the third enqueue pass ends and zero once all three are consumed.
    assert [hit.pipeline for hit in run.filters].count("app_resource_manager") == 3
    assert _queue_depths(run) == [0, 4, 0], _queue_depths(run)

    manager = storage._read_manager(run.eeprom, EVENTCLR_MANAGER_OFFSET)
    assert manager.checksum_ok, manager
    assert (manager.count, manager.unit_size, manager.max_count) == (
        3, EVENTCLR_UNIT_SIZE, EVENTCLR_DEPTH)
    block = storage.log_block(
        manager,
        run.eeprom[
            EVENTCLR_REGION_OFFSET : EVENTCLR_REGION_OFFSET + EVENTCLR_REGION_SIZE
        ],
        name="eventclr",
        record_id=EVENTCLR_RECORD_ID,
        region_offset=EVENTCLR_REGION_OFFSET,
    )
    assert [record.sequence for record in block.records] == [
        0xFFFFFFFF, 0, 1
    ], block.records
    assert [record.timestamp for record in block.records] == TIMES, block.records

    reads = [_record(apdu) for apdu in _apdus(run) if apdu[:2] == b"\x85\x03"]
    assert len(reads) == 4, [body.hex() for _, body in reads]
    assert [count for count, _ in reads] == [1, 1, 1, 0], reads
    # LAST_N(1) is the newest record, so the readback walks the log backwards.
    for (count, body), record in zip(reads[:3], reversed(block.records)):
        seq, dt = _meta(body)
        assert seq == record.sequence, (seq, record.sequence, body.hex())
        expected_dt = bytes(
            [record.timestamp.year >> 8, record.timestamp.year & 0xFF]
            + [
                record.timestamp.month,
                record.timestamp.day,
                record.timestamp.hour,
                record.timestamp.minute,
                record.timestamp.second,
            ]
        )
        assert dt == expected_dt, (dt.hex(), expected_dt.hex())
