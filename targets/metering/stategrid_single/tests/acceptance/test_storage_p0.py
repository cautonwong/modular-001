"""P0 storage-risk acceptance cases: parameter re-init, event ring rollover and
mid-write power-cut rollback.

Byte-layout anchors (mirrored by tests/acceptance/storage.py and parameters.py):

* EEPROM block order: targets/metering/stategrid_single/app/wiring_storage.c
  (parameter_1, parameter_1_bp, parameter, static_eprom, static_eprom_bp,
  persistent_eprom, event).  The parameter block starts at 2048.
* Parameter records: protocol698/nd698_core.c parameter_item[] rows, each row
  being data plus a 2-byte big-endian 0xA5A5 checksum (resource_tool.c
  verify_data/update_verify).  Offsets below follow the generated compact rows
  (stategrid_parameter_item_param_table.h) for ids 1999, 800, 1003 and 358.
* Event logs: protocol698/nd698_core.c record_item[].  The InstantFreeze region
  is the last event region and carries one boot record per cold start; the
  CoverOpenS manager row lives in the parameter block and its records in the
  event block.
"""

from __future__ import annotations

from cases import case

import parameters
import protocol
import storage

# --- parameter primary area (ACC-STO-002) -------------------------------
STATIC_BASE = storage.EEPROM_STATIC_BLOCK_OFFSET
STATIC_BACKUP_BASE = STATIC_BASE + storage.EEPROM_STATIC_BLOCK_SIZE
STATIC_CHECKSUM_OFFSET = 128
PARAMETER_FLAG_OFFSET = 9470  # ParaInitFinish_Flag, 4 data bytes
KEY_DISPLAY_OFFSET = 7487  # KeyDisplayList (id 800), 200 data bytes
REPORT_CHANNEL_OFFSET = 9005  # Report_channel (id 1003), 13 data bytes
OVER_CURRENT_OAD_OFFSET = 2600  # OverCurrentAS_oad (id 358), 61 data bytes
PARAMETER_RECORDS = (
    (PARAMETER_FLAG_OFFSET, 4),
    (KEY_DISPLAY_OFFSET, 200),
    (REPORT_CHANNEL_OFFSET, 13),
    (OVER_CURRENT_OAD_OFFSET, 61),
)
DEFAULT_SCENARIO = "at 0 cover open\nat 1 power off\nat 3 power on\n"

# --- InstantFreeze event ring (ACC-STO-003) -----------------------------
BOOT_RECORD_TIMESTAMP = bytes.fromhex("281f5644")  # sim default clock


def boot_record(sequence: int) -> bytes:
    return b"\x06" + sequence.to_bytes(4, "big") + b"\x1c" + BOOT_RECORD_TIMESTAMP


# --- CoverOpenS log (ACC-STO-005) ---------------------------------------
# CoverOpenS is record_item[] row 11 (event flag 0x301B); its manager row sits
# at offset 336 in the parameter block and its records start 10380 bytes into
# the event block.
COVER_MANAGER_OFFSET = storage.EEPROM_PARAMETER_BLOCK_OFFSET + 336
COVER_REGION_OFFSET = storage.EEPROM_EVENT_BLOCK_OFFSET + 10380
COVER_REGION_SIZE = 490
COVER_RECORD_SIZE = 17
COVER_VALUE_OAD = 0x301B0A00
COVER_SCENARIO = "at 2 cover open\nat 5 cover closed\n"
BLANK_SA = b"\xff" * 6


def _cover_log(image: bytes) -> storage.LogBlock:
    return storage.log_block(
        storage._read_manager(image, COVER_MANAGER_OFFSET),
        image[COVER_REGION_OFFSET : COVER_REGION_OFFSET + COVER_REGION_SIZE],
        name="cover_open",
        record_id=0x301B,
        region_offset=COVER_REGION_OFFSET,
    )


def _get_frame(piid: int, oad: int) -> str:
    frame = protocol.build_frame(
        protocol.get_request(piid, oad), sa=BLANK_SA, ca=0x10, ctrl=0x43
    )
    return frame.hex()


def _static_block_ok(image: bytes, base: int) -> bool:
    stored = int.from_bytes(
        image[base + STATIC_CHECKSUM_OFFSET : base + STATIC_CHECKSUM_OFFSET + 4],
        "little",
    )
    return stored == storage.checksum16(image[base + 1 : base + STATIC_CHECKSUM_OFFSET])


@case(
    "ACC-STO-002",
    "corrupting the parameter records and both static control-block copies of "
    "an initialized meter, then rebooting with the cover open, runs "
    "auto_parameter_inital/para_init: every parameter checksum verifies again, "
    "the factory defaults are restored and the run exits cleanly",
    ("storage", "eeprom", "parameters", "factory"),
)
def parameter_area_corruption_recovers(ctx):
    healthy = ctx.run(cycles=10, scenario=DEFAULT_SCENARIO)
    assert healthy.exit_code == 0, f"first boot exited {healthy.exit_code}"
    checks = parameters.verify_parameter_checksums(healthy.eeprom)
    assert all(checks.values()), checks
    defaults = parameters.read_parameters(healthy.eeprom)
    assert defaults["meter_const"] == 2000, defaults["meter_const"]
    assert defaults["imax_protect_value"] == 300000, defaults["imax_protect_value"]
    assert defaults["imax_protect_time"] == 1440, defaults["imax_protect_time"]
    assert defaults["remote_relay_off_time"] == 0, defaults["remote_relay_off_time"]
    assert defaults["meter_address"] == b"\x11" * 6, defaults["meter_address"].hex()

    image = bytearray(healthy.eeprom)
    for offset in (
        STATIC_BASE + 16,  # meter_const in the static copy
        STATIC_BACKUP_BASE + 16,
        PARAMETER_FLAG_OFFSET,
        KEY_DISPLAY_OFFSET,
        REPORT_CHANNEL_OFFSET,
        OVER_CURRENT_OAD_OFFSET,
    ):
        image[offset] ^= 0xFF
    corrupted = bytes(image)

    # Negative check: the seeded image must really be damaged before the reboot.
    damaged = parameters.verify_parameter_checksums(corrupted)
    assert not all(damaged.values()), damaged
    assert not damaged["meter_const"], damaged
    for offset, size in PARAMETER_RECORDS:
        assert not storage.checksum_ok(
            corrupted[offset : offset + size + 2]
        ), f"parameter record at {offset} was not corrupted"
    assert not _static_block_ok(corrupted, STATIC_BASE)
    assert not _static_block_ok(corrupted, STATIC_BACKUP_BASE)

    recovered = ctx.run(
        cycles=10,
        seed_eeprom=corrupted,
        seed_flash=healthy.flash,
        scenario=DEFAULT_SCENARIO,
    )
    assert recovered.exit_code == 0, f"recovery boot exited {recovered.exit_code}"
    assert recovered.done_line is not None, "recovery run did not finish normally"

    checks = parameters.verify_parameter_checksums(recovered.eeprom)
    assert all(checks.values()), checks
    restored = parameters.read_parameters(recovered.eeprom)
    assert restored["meter_const"] == 2000, restored["meter_const"]
    assert restored["imax_protect_value"] == 300000, restored["imax_protect_value"]
    assert restored["meter_address"] == b"\x11" * 6, restored["meter_address"].hex()
    assert _static_block_ok(recovered.eeprom, STATIC_BASE)
    assert _static_block_ok(recovered.eeprom, STATIC_BACKUP_BASE)
    assert recovered.eeprom[PARAMETER_FLAG_OFFSET : PARAMETER_FLAG_OFFSET + 2] == (
        b"\x55\x55"
    ), "para_init did not stamp the ParaInitFinish_Flag"


@case(
    "ACC-STO-003",
    "cold restarts fill the InstantFreeze boot-event ring past its depth and "
    "past the physical region: the oldest record is evicted, the newest three "
    "are served in exact order, and the manager cursor/count stay consistent "
    "when the region wraps",
    ("storage", "events", "eeprom"),
)
def event_ring_rollover(ctx):
    # One boot record per cold start. 68 > 670/10 slots, so the physical
    # cursor wraps and the very first record's slot is overwritten.
    previous = None
    runs = []
    for _ in range(68):
        run = ctx.run(cycles=3, seed_eeprom=previous.eeprom if previous else None)
        assert run.exit_code == 0, f"boot {len(runs)} exited {run.exit_code}"
        previous = run
        runs.append(run)

    early = storage.event_records(runs[3].eeprom)  # four boots
    assert early.manager.checksum_ok, early.manager
    assert early.manager.max_count == 3, early.manager.max_count
    assert early.manager.count == 3, early.manager.count
    assert [record.raw for record in early.records] == [
        boot_record(0),
        boot_record(1),
        boot_record(2),
    ]
    assert all(
        record.raw != boot_record(0xFFFFFFFF) for record in early.records
    ), "the first boot record is still served after the ring rolled over"

    final = storage.event_records(previous.eeprom)
    assert final.manager.checksum_ok, final.manager
    assert (
        final.manager.read_index,
        final.manager.write_index,
        final.manager.count,
        final.manager.unit_size,
        final.manager.max_count,
    ) == (65, 1, 3, 10, 3), final.manager
    assert [record.raw for record in final.records] == [
        boot_record(64),
        boot_record(65),
        boot_record(66),
    ]

    region = previous.eeprom[
        storage.INSTANT_FREEZE_REGION_OFFSET : storage.INSTANT_FREEZE_REGION_OFFSET
        + storage.INSTANT_FREEZE_REGION_SIZE
    ]
    # Slot 0 held the first-ever boot record; the 68th boot overwrote it.
    assert region[:10] == boot_record(66), region[:10].hex()
    assert boot_record(0xFFFFFFFF) not in region, (
        "the first boot record was not physically overwritten"
    )


@case(
    "ACC-STO-005",
    "cutting EEPROM writes between a cover-event payload write and its manager "
    "update, then cold-restarting from the torn image, keeps the committed "
    "record intact and never serves the torn one; the same run without the cut "
    "commits both records",
    ("storage", "events", "power"),
)
def mid_write_cut_rollback(ctx):
    baseline = ctx.run(cycles=8, scenario=COVER_SCENARIO)
    assert baseline.exit_code == 0, f"baseline boot exited {baseline.exit_code}"
    committed_log = _cover_log(baseline.eeprom)
    assert committed_log.manager.checksum_ok, committed_log.manager
    assert committed_log.manager.count == 1, committed_log.manager
    assert committed_log.manager.unit_size == COVER_RECORD_SIZE, committed_log.manager
    committed = committed_log.records[0].raw
    assert len(committed) == COVER_RECORD_SIZE

    # Negative check: without the cut the same run commits a second record.
    control = ctx.run(
        cycles=8,
        seed_eeprom=baseline.eeprom,
        seed_flash=baseline.flash,
        scenario=COVER_SCENARIO,
    )
    assert control.exit_code == 0, f"control boot exited {control.exit_code}"
    control_log = _cover_log(control.eeprom)
    assert control_log.manager.count == 2, control_log.manager
    assert control_log.records[0].raw == committed
    second = control_log.records[1].raw
    assert second[5] == 0x1C, second.hex()  # start timestamp tag
    assert second[10] == 0x1C, second.hex()  # end timestamp tag

    # `eeprom cut 2` lets the two writes after cycle 4 through and drops the
    # third: write 0 is the per-second parameter write at 5219, write 1 is the
    # slot-1 cover record payload at 28583, so the cut lands on the manager
    # metadata update at 2384 and freezes the image.
    cut_run = ctx.run(
        cycles=8,
        seed_eeprom=baseline.eeprom,
        seed_flash=baseline.flash,
        scenario="at 2 cover open\nat 4 eeprom cut 2\nat 5 cover closed\n",
    )
    assert cut_run.exit_code == 0, f"cut boot exited {cut_run.exit_code}"
    trace = "\n".join(cut_run.trace)
    assert "eeprom write 1 addr=28583 len=17" in trace, trace
    assert "eeprom cut after 2 writes: drop addr=2384 len=12" in trace, trace

    cut_log = _cover_log(cut_run.eeprom)
    assert cut_log.manager.checksum_ok, cut_log.manager
    assert cut_log.manager.count == 1, cut_log.manager
    assert cut_log.manager.write_index == committed_log.manager.write_index
    assert cut_log.records[0].raw == committed
    torn = cut_run.eeprom[
        COVER_REGION_OFFSET
        + COVER_RECORD_SIZE : COVER_REGION_OFFSET
        + 2 * COVER_RECORD_SIZE
    ]
    assert torn[0] == 0x06, torn.hex()
    assert torn[1:5] == (0).to_bytes(4, "big"), torn.hex()  # second cover event
    assert torn[5] == 0x1C, torn.hex()
    assert torn[10:15] == b"\xff" * 5, torn.hex()  # cut before the end timestamp
    assert torn != second, "the torn record must differ from the committed one"

    restart = ctx.run(
        cycles=8,
        seed_eeprom=cut_run.eeprom,
        seed_flash=cut_run.flash,
        scenario=f"at 5 uart 0 {_get_frame(1, COVER_VALUE_OAD)}\n",
    )
    assert restart.exit_code == 0, f"restart exited {restart.exit_code}"
    assert (
        restart.eeprom[
            COVER_REGION_OFFSET
            + COVER_RECORD_SIZE : COVER_REGION_OFFSET
            + 2 * COVER_RECORD_SIZE
        ]
        == torn
    ), "the torn payload did not persist in the restart image"
    restart_log = _cover_log(restart.eeprom)
    assert restart_log.manager.checksum_ok, restart_log.manager
    assert restart_log.manager.count == 1, restart_log.manager
    assert restart_log.records[0].raw == committed

    frames = protocol.iter_698_frames(restart.uart_tx)
    assert len(frames) == 1, restart.uart_tx.hex()
    data = protocol.parse_get_response(protocol.parse_frame(frames[0]).apdu).data
    # Exactly the committed cover event: start 2021-04-30 23:59:55 and end
    # 23:59:58 on the sim's fixed clock. A served torn record would add another
    # element (and its 0xFFFFFFFF end marker), so the byte string would differ.
    assert data == bytes.fromhex(
        "01010202000202" "1c07e5041e173b37" "1c07e5041e173b3a"
    ), data.hex()
