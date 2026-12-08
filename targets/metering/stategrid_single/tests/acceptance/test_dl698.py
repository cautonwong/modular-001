from __future__ import annotations

from cases import case

import protocol

BLANK_SA = b"\xff" * 6


def _get(ctx, oad: int, *, cycles: int = 3, prefix: str = ""):
    request = protocol.build_frame(
        protocol.get_request(1, oad), sa=BLANK_SA, ca=0x10, ctrl=0x43
    )
    run = ctx.run(
        cycles=cycles,
        scenario=prefix + f"at 1 uart 0 {request.hex()}\n",
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    frames = protocol.iter_698_frames(run.uart_tx)
    assert frames, f"no 698 response for OAD {oad:08x}: {run.uart_tx.hex()}"
    result = protocol.parse_get_response(protocol.parse_frame(frames[0]).apdu)
    assert result.oad == oad, f"response OAD {result.oad:08x}, expected {oad:08x}"
    return result


@case(
    "ACC-698-001",
    "a 698 GET of the total active energy returns the zeroed blank-meter object",
    ("698", "metering"),
)
def get_total_energy(ctx):
    result = _get(ctx, 0x00000201)

    value = result.values()[0]
    assert value.tag == protocol.AXDR_DOUBLE_LONG, value.tag
    assert value.value == 0, value.value


@case(
    "ACC-698-002",
    "a 698 SET survives a restart and is visible through GET",
    ("698", "persistence"),
)
def set_parameter_survives_restart(ctx):
    set_apdu = protocol.set_request(9, 0x40120200, b"\x04\x08\x5a")
    set_frame = protocol.build_frame(set_apdu, sa=BLANK_SA, ca=0x10, ctrl=0x43)
    first = ctx.run(cycles=4, scenario=f"at 1 uart 0 {set_frame.hex()}\n")
    assert first.exit_code == 0, f"first run exited {first.exit_code}"

    get_frame = protocol.build_frame(
        protocol.get_request(10, 0x40120200), sa=BLANK_SA, ca=0x10, ctrl=0x43
    )
    second = ctx.run(
        cycles=4,
        seed_eeprom=first.eeprom,
        scenario=f"at 1 uart 0 {get_frame.hex()}\n",
    )
    assert second.exit_code == 0, f"second run exited {second.exit_code}"
    frames = protocol.iter_698_frames(second.uart_tx)
    assert frames, f"no GET response after restart: {second.uart_tx.hex()}"
    result = protocol.parse_get_response(protocol.parse_frame(frames[0]).apdu)
    assert result.oad == 0x40120200
    assert result.data == bytes.fromhex("04085a"), result.data.hex()


@case(
    "ACC-698-009",
    "698 GET reads variable and parameter objects and SET changes a writable bit string",
    ("698", "parameter"),
)
def get_variable_and_set_parameter(ctx):
    voltage = _get(ctx, 0x20000200).values()[0].children[0]
    current = _get(ctx, 0x20010200).values()[0].children[0]
    power = _get(ctx, 0x20040200).values()[0]
    address = _get(ctx, 0x40010200).values()[0]

    assert voltage.tag == protocol.AXDR_LONG_UNSIGNED
    assert current.tag == protocol.AXDR_DOUBLE_LONG
    assert power.tag == protocol.AXDR_ARRAY and len(power.children) == 2
    assert address.tag == protocol.AXDR_OCTET_STRING and address.value == b"\xff" * 6

    set_apdu = protocol.set_request(
        5, 0x20150400, b"\x04\x20" + b"\xff\xff\xff\xff"
    )
    set_frame = protocol.build_frame(set_apdu, sa=BLANK_SA, ca=0x10, ctrl=0x43)
    get_frame = protocol.build_frame(
        protocol.get_request(6, 0x20150400), sa=BLANK_SA, ca=0x10, ctrl=0x43
    )
    run = ctx.run(
        cycles=8,
        scenario=(
            f"at 1 uart 0 {set_frame.hex()}\n"
            f"at 3 uart 0 {get_frame.hex()}\n"
        ),
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    frames = protocol.iter_698_frames(run.uart_tx)
    assert len(frames) == 2, f"expected SET and GET responses: {run.uart_tx.hex()}"

    piid, dar = protocol.parse_set_response(protocol.parse_frame(frames[0]).apdu)
    assert (piid, dar) == (5, 0), (piid, dar)
    readback = protocol.parse_get_response(protocol.parse_frame(frames[1]).apdu)
    assert readback.oad == 0x20150400
    assert readback.data == bytes.fromhex("0420ffffffff"), readback.data.hex()


@case(
    "ACC-698-003",
    "a 698 ACTION executes a supported method and returns DAR success",
    ("698", "control"),
)
def action_report_confirmation(ctx):
    request = protocol.build_frame(
        protocol.action_request(7, 0x2015, 0x7F, param=b"\x04\x20" + b"\x00" * 4),
        sa=BLANK_SA,
        ca=0x10,
        ctrl=0x43,
    )
    run = ctx.run(cycles=4, scenario=f"at 1 uart 0 {request.hex()}\n")
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    frames = protocol.iter_698_frames(run.uart_tx)
    assert frames, f"no ACTION response: {run.uart_tx.hex()}"

    result = protocol.parse_action_response(protocol.parse_frame(frames[0]).apdu)
    assert (result.piid, result.oi, result.method) == (7, 0x2015, 0x7F)
    assert result.dar == 0, result.dar
    assert result.ok


@case(
    "ACC-698-010",
    "698 GET answers each implemented object class with its declared data type",
    ("698", "object-model"),
)
def get_object_families(ctx):
    expected = {
        0x00000200: (protocol.AXDR_ARRAY, 1),
        0x00000201: (protocol.AXDR_DOUBLE_LONG, None),
        0x00100200: (protocol.AXDR_ARRAY, 1),
        0x20000200: (protocol.AXDR_ARRAY, 1),
        0x20010200: (protocol.AXDR_ARRAY, 1),
        0x20040200: (protocol.AXDR_ARRAY, 2),
        0x301B0A00: (protocol.AXDR_ARRAY, 1),
        0x40010200: (protocol.AXDR_OCTET_STRING, None),
        0x60000200: (protocol.AXDR_ARRAY, 1),
        0x80000200: (protocol.AXDR_STRUCTURE, 2),
        0xE0000200: (protocol.AXDR_ARRAY, 1),
    }
    lines = []
    for piid, oad in enumerate(expected, 1):
        request = protocol.build_frame(
            protocol.get_request(piid, oad), sa=BLANK_SA, ca=0x10, ctrl=0x43
        )
        lines.append(f"at {piid} uart 0 {request.hex()}")
    run = ctx.run(cycles=len(expected) + 2, scenario="\n".join(lines) + "\n")
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"

    frames = protocol.iter_698_frames(run.uart_tx)
    assert len(frames) == len(expected), (
        f"expected {len(expected)} responses, got {len(frames)}: {run.uart_tx.hex()}"
    )
    for frame, (oad, (tag, size)) in zip(frames, expected.items()):
        result = protocol.parse_get_response(protocol.parse_frame(frame).apdu)
        assert result.oad == oad
        value = result.values()[0]
        assert value.tag == tag, f"OAD {oad:08x} tag {value.tag:#x}, expected {tag:#x}"
        if size is not None:
            assert len(value.children) == size, (
                f"OAD {oad:08x} has {len(value.children)} children, expected {size}"
            )

    unsupported = protocol.build_frame(
        bytes([0x7F, 0x00, 0x33]), sa=BLANK_SA, ca=0x10, ctrl=0x43
    )
    error_run = ctx.run(cycles=3, scenario=f"at 1 uart 0 {unsupported.hex()}\n")
    assert error_run.exit_code == 0, f"firmware_sim exited {error_run.exit_code}"
    error_frames = protocol.iter_698_frames(error_run.uart_tx)
    assert error_frames, f"no ERROR_S response: {error_run.uart_tx.hex()}"
    piid, dar = protocol.parse_error_response(
        protocol.parse_frame(error_frames[0]).apdu
    )
    assert piid == 0x33, piid
    assert dar == 2, dar


def _connect_reject(ctx, mode: int, mechanism: bytes = b"", *, sa_type: int = 0):
    request = protocol.build_frame(
        protocol.connect_request(1, mode, mechanism),
        sa=b"\xaa" * 6 if sa_type else BLANK_SA,
        ca=0x10,
        ctrl=0x43,
        sa_type=sa_type,
    )
    run = ctx.run(cycles=3, scenario=f"at 1 uart 0 {request.hex()}\n")
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    frames = protocol.iter_698_frames(run.uart_tx)
    assert frames, f"no CONNECT response: {run.uart_tx.hex()}"
    reply = protocol.parse_connect_response(protocol.parse_frame(frames[0]).apdu)
    assert reply.piid == 1, reply.piid
    assert reply.result == protocol.CONNECT_RESULT_OTHERS, reply.result
    assert reply.extra == 0, reply.extra
    assert (reply.send_frame_size, reply.recv_frame_size) == (0x0200, 0x0200), (
        reply.send_frame_size,
        reply.recv_frame_size,
    )
    return reply


@case(
    "ACC-698-014",
    "CONNECT with mechanism choice 4 is rejected with result 255 and the "
    "current configuration",
    ("698", "connect"),
)
def connect_rejects_mechanism_four(ctx):
    _connect_reject(ctx, 4)


@case(
    "ACC-698-015",
    "CONNECT with mechanism choice 5 is rejected with result 255 and the "
    "current configuration",
    ("698", "connect"),
)
def connect_rejects_mechanism_five(ctx):
    _connect_reject(ctx, 5)


@case(
    "ACC-698-016",
    "CONNECT from a wildcard SA is rejected with result 255 and does not "
    "negotiate the requested sizes",
    ("698", "connect"),
)
def connect_rejects_wildcard_address(ctx):
    _connect_reject(ctx, 1, b"\x06" + b"000000", sa_type=1)


@case(
    "ACC-698-017",
    "a 698 GET of the demand scaler unit returns the declared type and unit, "
    "and a demand structure read without demand data returns DAR 6",
    ("698", "object-model"),
)
def get_demand_object(ctx):
    requests = [
        protocol.build_frame(
            protocol.get_request(1, 0x11000200), sa=BLANK_SA, ca=0x10, ctrl=0x43
        ),
        protocol.build_frame(
            protocol.get_request(2, 0x11000300), sa=BLANK_SA, ca=0x10, ctrl=0x43
        ),
    ]
    run = ctx.run(
        cycles=4,
        scenario="".join(
            f"at {index + 1} uart 0 {request.hex()}\n"
            for index, request in enumerate(requests)
        ),
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    frames = protocol.iter_698_frames(run.uart_tx)
    assert len(frames) == 2, f"expected two responses: {run.uart_tx.hex()}"
    expected = ("8501011100020000060000", "850102110003000159ff1b0000")
    for frame, apdu_hex in zip(frames, expected):
        assert protocol.parse_frame(frame).apdu.hex() == apdu_hex


@case(
    "ACC-698-018",
    "a 698 ACTION event reset on OI 0x301B accepts an integer zero argument "
    "and returns DAR success",
    ("698", "event"),
)
def action_event_reset(ctx):
    request = protocol.build_frame(
        protocol.action_request(1, 0x301B, 1, param=b"\x0f\x00"),
        sa=BLANK_SA,
        ca=0x10,
        ctrl=0x43,
    )
    run = ctx.run(cycles=3, scenario=f"at 1 uart 0 {request.hex()}\n")
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    frames = protocol.iter_698_frames(run.uart_tx)
    assert len(frames) == 1, f"expected one response: {run.uart_tx.hex()}"
    result = protocol.parse_action_response(protocol.parse_frame(frames[0]).apdu)
    assert (result.piid, result.oi, result.method) == (1, 0x301B, 1)
    assert result.dar == 0, result.dar


@case(
    "ACC-698-019",
    "an ACTION on an unknown OI rejects with DAR 3, and the vendor "
    "security-list action on a blank meter rejects with DAR 255",
    ("698", "other"),
)
def action_other_class(ctx):
    unknown = protocol.build_frame(
        protocol.action_request(1, 0xFFFF, 1, param=b"\x0f\x00"),
        sa=BLANK_SA,
        ca=0x10,
        ctrl=0x43,
    )
    vendor = protocol.build_frame(
        protocol.action_request(
            2, 0xF101, 0x7F, param=bytes.fromhex("0202502015120004")
        ),
        sa=BLANK_SA,
        ca=0x10,
        ctrl=0x43,
    )
    run = ctx.run(
        cycles=5,
        scenario=f"at 1 uart 0 {unknown.hex()}\nat 3 uart 0 {vendor.hex()}\n",
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    frames = protocol.iter_698_frames(run.uart_tx)
    assert len(frames) == 2, f"expected two responses: {run.uart_tx.hex()}"
    dars = tuple(
        protocol.parse_action_response(protocol.parse_frame(frame).apdu).dar
        for frame in frames
    )
    assert dars == (3, 255), dars


@case(
    "ACC-698-020",
    "a PasswordSecurity CONNECT with a visible-string mechanism is framed and "
    "answered as a CONNECT response, and the password check fails closed "
    "because the twin cannot read the stored password",
    ("698", "connect"),
)
def connect_password_mechanism(ctx):
    mechanism = bytes([0x0A, 8]) + b"00000000"
    request = protocol.build_frame(
        protocol.connect_request(1, 1, mechanism), sa=BLANK_SA, ca=0x10, ctrl=0x43
    )
    run = ctx.run(cycles=3, scenario=f"at 1 uart 0 {request.hex()}\n")
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    frames = protocol.iter_698_frames(run.uart_tx)
    assert len(frames) == 1, f"expected one response: {run.uart_tx.hex()}"
    reply = protocol.parse_connect_response(protocol.parse_frame(frames[0]).apdu)
    assert reply.piid == 1, reply.piid
    assert reply.result == 1, reply.result
