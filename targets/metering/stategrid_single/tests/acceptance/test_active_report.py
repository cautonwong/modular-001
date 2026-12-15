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

The factory 3320 lists are empty (para_init writes the 1-byte count=0
default and stamps the EEPROM checksum), so ACC-698-004 and ACC-RPT-001
close on real PLC REPORT-Notification frames with only the queued cover OAD.
ACC-EVT-010 injects a real PLC REPORT-Response (0x08): it stops retries and
clears the PLC 3320 list; an RS485-1 or general-SA ACK is ignored.
ACC-RPT-007 proves repeated same-event triggers stay deduplicated with the
configured retry cadence, and distinct events / re-triggers after ACK keep
newest-first list order.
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
SETTIME_REPORT_MODE = 0x30160B00
SETTIME_REPORT_FLAG = 0x30160800
SETTIME_CAPTURE = 0x30160300
SETTIME_EVENT = 0x30160200
RTC_OAD = 0x40000200
TIME_DATA = bytes.fromhex("1c07e50b0b000000")


def _frame(apdu: bytes, sa_type: int = 0) -> bytes:
    return protocol.build_frame(apdu, sa=BLANK_SA, ca=0x10, ctrl=0x43,
                                sa_type=sa_type)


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


def _configure_settime() -> str:
    return (
        f"at 2 uart 0 {_set(1, SETTIME_REPORT_MODE, MODE_ACTIVE).hex()}\n"
        f"at 3 uart 0 {_set(2, SETTIME_REPORT_FLAG, FLAG_ALL).hex()}\n"
        f"at 4 uart 0 {_set(3, SETTIME_CAPTURE, CAPTURE_DATA).hex()}\n"
    )


def _apdus(run) -> list[bytes]:
    return [protocol.parse_frame(frame).apdu for frame in protocol.iter_698_frames(run.uart_tx)]


def _plc_frames(run) -> list[protocol.Frame]:
    return [protocol.parse_frame(frame) for frame in protocol.iter_698_frames(run.uart_plc_tx)]


def _plc_reports_and_lists(run) -> tuple[list[dict], list[list[int]]]:
    """Split PLC TX frames into REPORT-Notification payloads and GET lists."""
    reports = []
    lists = []
    for frame in _plc_frames(run):
        apdu = frame.apdu
        if apdu[:2] == b"\x10\x00":
            reports.append(_decode_report(frame))
        elif apdu[0] == 0x85:
            assert apdu[1] == 0x01 and apdu[7] == 0x01, apdu.hex()
            assert int.from_bytes(apdu[3:7], "big") == REPORT_LIST, apdu.hex()
            lists.append(_list_oads(apdu[8:-2]))
    return reports, lists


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
    "ACC-698-004",
    "a fresh para_init meter serves GET 0x33200200 as the empty array 01 00 "
    "with valid checksums; real 698 policy SETs plus a cover-open event queue "
    "0x301B0200 and emit real REPORT-Notification (0x88) frames on the PLC "
    "sink carrying only that OAD; ActiveReport_en=0 still queues the event "
    "but sends zero PLC frames",
    ("dl698", "report", "active"),
)
def active_report_fresh_meter(ctx):
    bare = ctx.run(
        cycles=10,
        scenario=INIT_SCENARIO + f"at 6 uart 0 {_get(1, REPORT_LIST).hex()}\n",
    )
    assert bare.exit_code == 0, f"init run exited {bare.exit_code}"
    apdus = _apdus(bare)
    assert len(apdus) == 1, [apdu.hex() for apdu in apdus]
    oad, data = _get_raw(apdus[0])
    assert oad == REPORT_LIST, oad
    assert data == b"\x01\x00", data.hex()
    assert _list_oads(data) == [], data.hex()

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
    assert _list_data(apdus[5]) == []
    after = _list_data(apdus[6])
    assert after == [COVER_EVENT], after

    frames = _plc_frames(run)
    assert len(frames) == 2, [frame.raw.hex() for frame in frames]
    for frame in frames:
        report = _decode_report(frame)
        assert report["oads"] == [COVER_EVENT], report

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
    assert _list_data(disabled_apdus[5]) == after
    assert _plc_frames(disabled) == []


@case(
    "ACC-EVT-010",
    "a real PLC REPORT-Response (0x08) stops the cover-open active report: "
    "one REPORT-Notification is emitted before the ACK and none after, and "
    "GET 0x33200200 over PLC returns the empty array; the same ACK on "
    "RS485-1 or with a general SA address leaves three retries and keeps "
    "0x301B0200 queued",
    ("dl698", "report", "events", "ack"),
)
def event_report_ack(ctx):
    init = _init(ctx)
    ack = _frame(REPORT_RESPONSE)
    scenario = (
        _configure()
        + "at 8 cover open\n"
        + f"at 17 uart 1 {ack.hex()}\n"
        + f"at 50 uart 1 {_get(6, REPORT_LIST).hex()}\n"
    )
    run = ctx.run(
        cycles=55,
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=scenario,
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    apdus = _apdus(run)
    assert len(apdus) == 5, [apdu.hex() for apdu in apdus]
    for index, apdu in enumerate(apdus):
        assert protocol.parse_set_response(apdu) == (index + 1, 0)

    reports, lists = _plc_reports_and_lists(run)
    assert len(reports) == 1, reports
    assert reports[0]["piid"] == 0, reports
    assert reports[0]["oads"] == [COVER_EVENT], reports
    assert lists == [[]], lists

    negative_frames = (
        ("RS485-1", "uart 0", _frame(REPORT_RESPONSE)),
        ("general SA", "uart 1", _frame(REPORT_RESPONSE, sa_type=1)),
    )
    for label, port, frame in negative_frames:
        neg_scenario = (
            _configure()
            + "at 8 cover open\n"
            + f"at 17 {port} {frame.hex()}\n"
            + f"at 50 uart 1 {_get(6, REPORT_LIST).hex()}\n"
        )
        neg = ctx.run(
            cycles=55,
            seed_eeprom=init.eeprom,
            seed_flash=init.flash,
            scenario=neg_scenario,
        )
        assert neg.exit_code == 0, f"{label}: firmware_sim exited {neg.exit_code}"
        neg_apdus = _apdus(neg)
        assert len(neg_apdus) == 5, (label, [a.hex() for a in neg_apdus])
        neg_reports, neg_lists = _plc_reports_and_lists(neg)
        assert len(neg_reports) == 3, (label, neg_reports)
        assert [report["piid"] for report in neg_reports] == [0, 0, 1], (
            label, neg_reports)
        for report in neg_reports:
            assert report["oads"] == [COVER_EVENT], (label, report)
        assert neg_lists == [[COVER_EVENT]], (label, neg_lists)


@case(
    "ACC-RPT-007",
    "repeated cover start/end/start triggers before ACK leave the PLC 3320 "
    "list deduplicated at one 0x301B0200 entry while the configured three "
    "retries (PIID 0,0,1) still fire; distinct cover-open and time-set events "
    "report newest-first, ACK clears the PLC list, and re-triggering cover "
    "then time-set after the ACK restores the exact [0x30160200, 0x301B0200] "
    "order",
    ("dl698", "report", "dedup", "ordering"),
)
def report_dedup_and_ordering(ctx):
    init = _init(ctx)
    dedup_scenario = (
        _configure()
        + "at 8 cover open\n"
        + "at 12 cover closed\n"
        + "at 16 cover open\n"
        + f"at 50 uart 1 {_get(6, REPORT_LIST).hex()}\n"
    )
    dedup = ctx.run(
        cycles=55,
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=dedup_scenario,
    )
    assert dedup.exit_code == 0, f"firmware_sim exited {dedup.exit_code}"
    dedup_apdus = _apdus(dedup)
    assert len(dedup_apdus) == 5, [apdu.hex() for apdu in dedup_apdus]
    for index, apdu in enumerate(dedup_apdus):
        assert protocol.parse_set_response(apdu) == (index + 1, 0)
    dedup_reports, dedup_lists = _plc_reports_and_lists(dedup)
    assert len(dedup_reports) == 3, dedup_reports
    assert [report["piid"] for report in dedup_reports] == [0, 0, 1], dedup_reports
    for report in dedup_reports:
        assert report["oads"] == [COVER_EVENT], report
    assert dedup_lists == [[COVER_EVENT]], dedup_lists

    ack = _frame(REPORT_RESPONSE)
    order_scenario = (
        _configure()
        + _configure_settime()
        + "at 8 cover open\n"
        + f"at 14 uart 0 {_set(9, RTC_OAD, TIME_DATA).hex()}\n"
        + f"at 20 uart 1 {_get(8, REPORT_LIST).hex()}\n"
        + f"at 24 uart 1 {ack.hex()}\n"
        + f"at 28 uart 1 {_get(9, REPORT_LIST).hex()}\n"
        + "at 30 cover closed\n"
        + "at 36 cover open\n"
        + f"at 44 uart 1 {_get(10, REPORT_LIST).hex()}\n"
        + f"at 48 uart 0 {_set(11, RTC_OAD, TIME_DATA).hex()}\n"
        + f"at 54 uart 1 {_get(12, REPORT_LIST).hex()}\n"
    )
    ordered = ctx.run(
        cycles=60,
        seed_eeprom=init.eeprom,
        seed_flash=init.flash,
        scenario=order_scenario,
    )
    assert ordered.exit_code == 0, f"firmware_sim exited {ordered.exit_code}"
    ordered_apdus = _apdus(ordered)
    assert len(ordered_apdus) == 10, [apdu.hex() for apdu in ordered_apdus]
    for apdu in ordered_apdus:
        piid, dar = protocol.parse_set_response(apdu)
        assert dar == 0, (piid, dar)
    reports, lists = _plc_reports_and_lists(ordered)
    assert lists == [
        [SETTIME_EVENT, COVER_EVENT],
        [],
        [COVER_EVENT],
        [SETTIME_EVENT, COVER_EVENT],
    ], lists
    assert reports[0]["oads"] == [COVER_EVENT], reports[0]
    assert any(report["oads"] == [SETTIME_EVENT, COVER_EVENT]
               for report in reports), reports
    for report in reports:
        assert set(report["oads"]) <= {COVER_EVENT, SETTIME_EVENT}, report


@case(
    "ACC-RPT-001",
    "real 698 policy SETs read back: ActiveReport_en=1, Report_channel=[PLC], "
    "cover report mode=active, flag=all and the capture list; a cover-open "
    "event then reports only [0x301B0200] on PLC (no report frame on "
    "RS485-1). Flag=0 suppresses the queue entry and frames, and "
    "channel=[RS485-1] leaves the event queued but sends no PLC frame",
    ("dl698", "report", "policy"),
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
    assert listed == [COVER_EVENT], listed
    assert not any(apdu[0] in (0x88, 0x10) for apdu in apdus), [a.hex() for a in apdus]

    frames = _plc_frames(run)
    assert len(frames) == 1, [frame.raw.hex() for frame in frames]
    report = _decode_report(frames[0])
    assert report["oads"] == [COVER_EVENT], report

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
