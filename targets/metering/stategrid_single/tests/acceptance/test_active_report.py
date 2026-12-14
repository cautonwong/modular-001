"""Active 698 REPORT-Notification over the PLC channel.

A fresh para_init meter (cover-open power cycle, no EEPROM seeding) is
configured through real 698 SET frames: ActiveReport_en, the PLC Report_channel
OAD, the cover-open report mode/flag and the event capture list. A real
cover-open event then queues 0x301B0200 into the 3320 lists and the engine
sends REPORT-Notification frames (outer security envelope 0x10 00, inner
0x88 01, list OAD 0x33200200) on the PLC TX sink, retrying every 10 s up to
3 sends.

ACC-RPT-003 proves the retry count/interval and stop after the limit on an
unanswered channel. ACC-RPT-004 decodes the whole APDU and relies on
protocol.parse_frame for the HDLC HCS/FCS checks.

ACC-698-004 / ACC-EVT-010 / ACC-RPT-001 stay blocked: ids 1521..1525 sit in
the generator's direct-init range (1400..1999), so para_init copies row->len
(161/241) bytes from the 2-byte init_Report3320_empty = { 1, 0x00 } and the
factory 3320 lists start with count=1 and a phantom rodata OAD instead of the
empty array { 0x01, 0x00 }. REPORT frames are emitted but carry that phantom
entry, and REPORT-Response (0x08) is consumed by nd698_engine.c handle_request
without calling nd698_report_response, so an ACK neither stops retries nor
clears the list. The -BLOCKED cases pin the current behaviour.
"""
from __future__ import annotations

from cases import case
import protocol

BLANK_SA = b"\xff" * 6
INIT_SCENARIO = "at 0 cover open\nat 1 power off\nat 3 power on\n"
ACTIVE_REPORT_EN = 0x43000800
REPORT_CHANNEL = 0x43000A00
COVER_REPORT_MODE = 0x301B0B00
COVER_REPORT_FLAG = 0x301B0800
COVER_CAPTURE = 0x301B0300
REPORT_LIST = 0x33200200
COVER_EVENT = 0x301B0200
PLC_CHANNEL = 0xF2090201
RS485_CHANNEL = 0xF2010201
CAPTURE_OAD = 0x20218200
ACTIVE = b"\x03\x01"
DISABLED = b"\x03\x00"
MODE_ACTIVE = b"\x16\x00"
FLAG_ALL = b"\x16\x03"
FLAG_OFF = b"\x16\x00"
PLC_CHANNEL_DATA = b"\x01\x01\x51" + PLC_CHANNEL.to_bytes(4, "big")
RS485_CHANNEL_DATA = b"\x01\x01\x51" + RS485_CHANNEL.to_bytes(4, "big")
CAPTURE_DATA = b"\x01\x01\x51" + CAPTURE_OAD.to_bytes(4, "big")
REPORT_RESPONSE = bytes([0x08, 0x01, 0x01, 0x01]) + REPORT_LIST.to_bytes(4, "big")


def _frame(apdu: bytes) -> bytes:
    return protocol.build_frame(apdu, sa=BLANK_SA, ca=0x10, ctrl=0x43)


def _get(piid: int, oad: int) -> bytes:
    return _frame(protocol.get_request(piid, oad))


def _set(piid: int, oad: int, data: bytes) -> bytes:
    return _frame(protocol.set_request(piid, oad, data))


def _configure(
    *,
    active: bytes = ACTIVE,
    channel: bytes = PLC_CHANNEL_DATA,
    mode: bytes = MODE_ACTIVE,
    flag: bytes = FLAG_ALL,
    capture: bytes = CAPTURE_DATA,
) -> str:
    return (
        f"at 2 uart 0 {_set(1, ACTIVE_REPORT_EN, active).hex()}\n"
        f"at 3 uart 0 {_set(2, REPORT_CHANNEL, channel).hex()}\n"
        f"at 4 uart 0 {_set(3, COVER_REPORT_MODE, mode).hex()}\n"
        f"at 5 uart 0 {_set(4, COVER_REPORT_FLAG, flag).hex()}\n"
        f"at 6 uart 0 {_set(5, COVER_CAPTURE, capture).hex()}\n"
    )


def _apdus(run) -> list[bytes]:
    return [protocol.parse_frame(frame).apdu for frame in protocol.iter_698_frames(run.uart_tx)]


def _plc_frames(run) -> list[protocol.Frame]:
    return [protocol.parse_frame(frame) for frame in protocol.iter_698_frames(run.uart_plc_tx)]


def _get_raw(apdu: bytes) -> tuple[int, bytes]:
    """Return (OAD, data) from GET-Response-Normal without AXDR decoding.

    Report-list data contains OAD tags (0x51) that protocol.py's decoder does
    not know.
    """
    assert apdu[0] == 0x85 and apdu[1] == 0x01, apdu.hex()
    assert apdu[7] == 0x01, apdu.hex()
    return int.from_bytes(apdu[3:7], "big"), apdu[8:-2]


def _list_data(apdu: bytes) -> list[int]:
    oad, data = _get_raw(apdu)
    assert oad == REPORT_LIST, (hex(oad), apdu.hex())
    return _list_oads(data)


def _list_oads(data: bytes) -> list[int]:
    """Decode the A-XDR array of OAD (tag 0x51) returned by GET 0x33200200."""
    assert data[0] == protocol.AXDR_ARRAY, data.hex()
    count = data[1]
    oads = []
    offset = 2
    for _ in range(count):
        assert data[offset] == 0x51, data.hex()
        oads.append(int.from_bytes(data[offset + 1 : offset + 5], "big"))
        offset += 5
    assert offset == len(data), data.hex()
    return oads


def _decode_report(frame: protocol.Frame) -> dict:
    """Decode a REPORT-Notification frame; parse_frame already checked HCS/FCS."""
    apdu = frame.apdu
    raw = frame.raw
    assert frame.ctrl == 0x83, hex(frame.ctrl)
    assert raw[4] == 0x05 and raw[5:11] == b"\x11" * 6 and raw[11] == 0x00, raw[:12].hex()
    assert apdu[0] == 0x10 and apdu[1] == 0x00, apdu.hex()
    length = apdu[2]
    assert length < 0x80, apdu.hex()
    inner = apdu[3 : 3 + length]
    tail = apdu[3 + length :]
    assert inner[0] == 0x88 and inner[1] == 0x01, inner.hex()
    piid = inner[2]
    assert inner[3] == 0x01, inner.hex()
    assert int.from_bytes(inner[4:8], "big") == REPORT_LIST, inner.hex()
    assert inner[8] == 0x01 and inner[9] == protocol.AXDR_ARRAY, inner.hex()
    count = inner[10]
    oads = []
    offset = 11
    for _ in range(count):
        assert inner[offset] == 0x51, inner.hex()
        oads.append(int.from_bytes(inner[offset + 1 : offset + 5], "big"))
        offset += 5
    assert inner[offset:] == b"\x00\x00", inner.hex()
    assert len(tail) == 19 and tail[0] == 0x02 and tail[1] == 0x0C, tail.hex()
    assert tail[14] == 0x04, tail.hex()
    return {"piid": piid, "oads": oads}


def _init(ctx):
    run = ctx.run(cycles=10, scenario=INIT_SCENARIO)
    assert run.exit_code == 0, f"init run exited {run.exit_code}"
    return run


@case(
    "ACC-RPT-003",
    "an unanswered PLC active report sends exactly three REPORT-Notification "
    "frames with a 10 s retry interval and advances the report PIID when the "
    "retry count reaches the limit: 1 frame by 15 cycles, 2 by 25, 3 by 35, "
    "and no fourth frame by 60 cycles",
    ("dl698", "report", "retry"),
)
def report_retry_cadence(ctx):
    init = _init(ctx)
    scenario = _configure() + "at 8 cover open\n"
    windows = (10, 15, 20, 25, 30, 35, 60)
    expected = (0, 1, 1, 2, 2, 3, 3)
    counts = []
    for cycles in windows:
        run = ctx.run(
            cycles=cycles,
            seed_eeprom=init.eeprom,
            seed_flash=init.flash,
            scenario=scenario,
        )
        assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
        frames = _plc_frames(run)
        counts.append(len(frames))
        decoded = [_decode_report(frame) for frame in frames]
        for report in decoded:
            assert COVER_EVENT in report["oads"], report
        if cycles == 35:
            assert [report["piid"] for report in decoded] == [0, 0, 1], decoded
    assert tuple(counts) == expected, (windows, counts)


@case(
    "ACC-RPT-004",
    "a real cover-open event produces a PLC REPORT-Notification whose full "
    "APDU decodes as security envelope 0x10 00 | inner service 0x88 choice "
    "0x01 | PIID | one item OAD 0x33200200 | A-XDR array of OAD with "
    "0x301B0200 | ESAM tail; protocol.parse_frame validates the HDLC HCS and "
    "FCS and no report frame appears on RS485-1",
    ("dl698", "report", "encoding"),
)
def report_encoding(ctx):
    init = _init(ctx)
    scenario = (
        _configure()
        + "at 8 cover open\n"
        + f"at 13 uart 0 {_get(6, REPORT_LIST).hex()}\n"
    )
    run = ctx.run(
        cycles=16,
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=scenario,
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    apdus = _apdus(run)
    assert len(apdus) == 6, [apdu.hex() for apdu in apdus]
    for index in range(5):
        piid, dar = protocol.parse_set_response(apdus[index])
        assert (piid, dar) == (index + 1, 0), (index, piid, dar)
    listed = _list_data(apdus[5])
    assert COVER_EVENT in listed, listed
    assert not any(apdu[0] in (0x88, 0x10) for apdu in apdus), [a.hex() for a in apdus]

    frames = _plc_frames(run)
    assert len(frames) == 1, [frame.raw.hex() for frame in frames]
    report = _decode_report(frames[0])
    assert report["piid"] == 0, report
    assert COVER_EVENT in report["oads"], report


@case(
    "ACC-698-004-BLOCKED",
    "a fresh para_init meter now stamps valid 3320 checksums and the active "
    "report path emits real PLC frames after a cover-open event, but the "
    "factory 3320 lists are not empty: 1521..1525 are in the direct-init "
    "range (1400..1999) so para_init copies row->len bytes from the 2-byte "
    "init_Report3320_empty = { 1, 0x00 }, leaving count=1 and a phantom "
    "rodata OAD. GET 0x33200200 is non-empty before the event and every "
    "REPORT_Notification payload carries the phantom entry; ActiveReport_en=0 "
    "still queues the event but suppresses all PLC frames",
    ("dl698", "report", "blocked"),
)
def active_report_blocked(ctx):
    bare = ctx.run(
        cycles=10,
        scenario=INIT_SCENARIO + f"at 6 uart 0 {_get(1, REPORT_LIST).hex()}\n",
    )
    assert bare.exit_code == 0, f"init run exited {bare.exit_code}"
    apdus = _apdus(bare)
    assert len(apdus) == 1, [apdu.hex() for apdu in apdus]
    oad, data = _get_raw(apdus[0])
    assert oad == REPORT_LIST, oad
    initial = _list_oads(data)
    assert len(initial) == 1, data.hex()
    assert COVER_EVENT not in initial, initial
    assert data != b"\x01\x00", "factory list is empty; unblock the row"

    scenario = (
        _configure()
        + f"at 7 uart 0 {_get(6, REPORT_LIST).hex()}\n"
        + "at 8 cover open\n"
        + f"at 11 uart 0 {_get(7, REPORT_LIST).hex()}\n"
    )
    run = ctx.run(
        cycles=25,
        seed_eeprom=bare.eeprom,
        seed_flash=bare.flash,
        scenario=scenario,
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    apdus = _apdus(run)
    assert len(apdus) == 7, [apdu.hex() for apdu in apdus]
    for index in range(5):
        piid, dar = protocol.parse_set_response(apdus[index])
        assert (piid, dar) == (index + 1, 0), (index, piid, dar)
    before = _list_data(apdus[5])
    assert before == initial, before
    after = _list_data(apdus[6])
    assert after == [COVER_EVENT] + initial, after

    frames = _plc_frames(run)
    assert len(frames) == 2, [frame.raw.hex() for frame in frames]
    for frame in frames:
        report = _decode_report(frame)
        assert report["oads"] == after, report

    disabled_scenario = (
        _configure(active=DISABLED)
        + "at 8 cover open\n"
        + f"at 13 uart 0 {_get(6, REPORT_LIST).hex()}\n"
    )
    disabled = ctx.run(
        cycles=25,
        seed_eeprom=bare.eeprom,
        seed_flash=bare.flash,
        scenario=disabled_scenario,
    )
    assert disabled.exit_code == 0, f"firmware_sim exited {disabled.exit_code}"
    disabled_apdus = _apdus(disabled)
    assert len(disabled_apdus) == 6, [apdu.hex() for apdu in disabled_apdus]
    for index in range(5):
        piid, dar = protocol.parse_set_response(disabled_apdus[index])
        assert (piid, dar) == (index + 1, 0), (index, piid, dar)
    disabled_list = _list_data(disabled_apdus[5])
    assert disabled_list == after, disabled_list
    assert _plc_frames(disabled) == []


@case(
    "ACC-EVT-010-BLOCKED",
    "the cover-open event drives PLC REPORT-Notification frames with three "
    "retries 10 s apart, but the row stays blocked: every payload carries the "
    "phantom factory-default 3320 OAD (ACC-698-004-BLOCKED), and a raw "
    "REPORT-Response (0x08) on the PLC channel is consumed silently without "
    "calling nd698_report_response, so retries continue to the limit and the "
    "3320 list is not cleared",
    ("dl698", "report", "events", "blocked"),
)
def event_report_ack_blocked(ctx):
    init = _init(ctx)
    ack = _frame(REPORT_RESPONSE)
    scenario = (
        _configure()
        + "at 8 cover open\n"
        + f"at 15 uart 1 {ack.hex()}\n"
        + f"at 50 uart 0 {_get(6, REPORT_LIST).hex()}\n"
    )
    run = ctx.run(
        cycles=55,
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=scenario,
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    apdus = _apdus(run)
    assert len(apdus) == 6, [apdu.hex() for apdu in apdus]
    for index in range(5):
        piid, dar = protocol.parse_set_response(apdus[index])
        assert (piid, dar) == (index + 1, 0), (index, piid, dar)

    frames = _plc_frames(run)
    assert len(frames) == 3, [frame.raw.hex() for frame in frames]
    decoded = [_decode_report(frame) for frame in frames]
    assert [report["piid"] for report in decoded] == [0, 0, 1], decoded
    for report in decoded:
        assert COVER_EVENT in report["oads"] and len(report["oads"]) == 2, report

    listed = _list_data(apdus[5])
    assert COVER_EVENT in listed and len(listed) == 2, listed


@case(
    "ACC-RPT-001-BLOCKED",
    "real 698 policy SETs read back: ActiveReport_en=1, Report_channel=[PLC], "
    "cover report mode=active, flag=all and the capture list; a cover-open "
    "event then reports only on PLC (no report frame on RS485-1). Flag=0 "
    "suppresses the queue entry and frames, and channel=[RS485-1] leaves the "
    "event queued but sends no PLC frame. The selected object set still "
    "includes the phantom factory-default OAD, so the row stays blocked",
    ("dl698", "report", "policy", "blocked"),
)
def report_policy_blocked(ctx):
    init = _init(ctx)
    scenario = (
        _configure()
        + "at 8 cover open\n"
        + f"at 10 uart 0 {_get(6, ACTIVE_REPORT_EN).hex()}\n"
        + f"at 11 uart 0 {_get(7, REPORT_CHANNEL).hex()}\n"
        + f"at 12 uart 0 {_get(8, COVER_REPORT_MODE).hex()}\n"
        + f"at 13 uart 0 {_get(9, COVER_REPORT_FLAG).hex()}\n"
        + f"at 14 uart 0 {_get(10, COVER_CAPTURE).hex()}\n"
        + f"at 15 uart 0 {_get(11, REPORT_LIST).hex()}\n"
    )
    run = ctx.run(
        cycles=20,
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=scenario,
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    apdus = _apdus(run)
    assert len(apdus) == 11, [apdu.hex() for apdu in apdus]
    for index in range(5):
        piid, dar = protocol.parse_set_response(apdus[index])
        assert (piid, dar) == (index + 1, 0), (index, piid, dar)
    expected = (
        (5, ACTIVE_REPORT_EN, ACTIVE),
        (6, REPORT_CHANNEL, PLC_CHANNEL_DATA),
        (7, COVER_REPORT_MODE, MODE_ACTIVE),
        (8, COVER_REPORT_FLAG, FLAG_ALL),
        (9, COVER_CAPTURE, CAPTURE_DATA),
    )
    for index, oad, data in expected:
        got_oad, got_data = _get_raw(apdus[index])
        assert (got_oad, got_data) == (oad, data), (
            hex(oad), hex(got_oad), got_data.hex())
    listed = _list_data(apdus[10])
    assert COVER_EVENT in listed and len(listed) == 2, listed
    assert not any(apdu[0] in (0x88, 0x10) for apdu in apdus), [a.hex() for a in apdus]

    frames = _plc_frames(run)
    assert len(frames) == 1, [frame.raw.hex() for frame in frames]
    report = _decode_report(frames[0])
    assert report["oads"] == listed, report
    assert len(report["oads"]) == 2, report

    off_scenario = (
        _configure(flag=FLAG_OFF)
        + "at 8 cover open\n"
        + f"at 11 uart 0 {_get(6, REPORT_LIST).hex()}\n"
    )
    off = ctx.run(
        cycles=25,
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=off_scenario,
    )
    assert off.exit_code == 0, f"firmware_sim exited {off.exit_code}"
    off_apdus = _apdus(off)
    assert len(off_apdus) == 6, [apdu.hex() for apdu in off_apdus]
    for index in range(5):
        piid, dar = protocol.parse_set_response(off_apdus[index])
        assert (piid, dar) == (index + 1, 0), (index, piid, dar)
    off_list = _list_data(off_apdus[5])
    assert COVER_EVENT not in off_list, off_list
    assert _plc_frames(off) == [], [frame.raw.hex() for frame in _plc_frames(off)]

    channel_scenario = (
        _configure(channel=RS485_CHANNEL_DATA)
        + "at 8 cover open\n"
        + f"at 11 uart 0 {_get(6, REPORT_LIST).hex()}\n"
    )
    channel_run = ctx.run(
        cycles=25,
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=channel_scenario,
    )
    assert channel_run.exit_code == 0, f"firmware_sim exited {channel_run.exit_code}"
    channel_apdus = _apdus(channel_run)
    assert len(channel_apdus) == 6, [apdu.hex() for apdu in channel_apdus]
    for index in range(5):
        piid, dar = protocol.parse_set_response(channel_apdus[index])
        assert (piid, dar) == (index + 1, 0), (index, piid, dar)
    channel_list = _list_data(channel_apdus[5])
    assert COVER_EVENT in channel_list, channel_list
    assert _plc_frames(channel_run) == []
