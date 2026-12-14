"""DL/T 698.45 infrared-channel plaintext restriction (ACC-SEC-005).

IR frames are injected on UART channel 2 and captured from the separate
--uart-ir-tx sink; RS485-1 frames stay on channel 0 / --uart-tx. The firmware
policy is owned by targets/metering/stategrid_single/app/dl698_security_port.c:
with the IR authentication timeout clear, a plaintext request is served only
for the OADs listed by nd_security_infrared_oad_allowed (0x202C/0x4000/0x4001/
0x4002/0x4111 attribute 2), denied with DAR 3 (RW_REJECT) otherwise, and the
SecurityMode_EXData table does not widen that list.
"""
from __future__ import annotations

from cases import case
import protocol

BLANK_SA = b"\xff" * 6
SEC_ON = b"\x11\x01"
FACTORY_LEAVE_DATA = (
    protocol.data_id_bytes("A8000100") + b"\x02\x00\x00\x00" + b"\x00" * 4 + b"\x00"
)
# RTC lives in the IR plaintext list; the power-off event object does not.
IR_PLAIN_OAD = 0x40000200
RESTRICTED_OAD = 0x30110400
IR_DENIED_DAR = 3  # DAR_RW_REJECT from infrared_auth_check


def _frame(apdu: bytes) -> bytes:
    return protocol.build_frame(apdu, sa=BLANK_SA, ca=0x10, ctrl=0x43)


def _get(piid: int, oad: int) -> str:
    return _frame(protocol.get_request(piid, oad)).hex()


def _set(piid: int, oad: int, data: bytes) -> str:
    return _frame(protocol.set_request(piid, oad, data)).hex()


def _645(control: int, data: bytes) -> str:
    body = bytes([0x68]) + b"\xff" * 6 + bytes([0x68, control, len(data)])
    body += bytes((byte + 0x33) & 0xFF for byte in data)
    return (body + bytes([protocol.checksum(body), 0x16])).hex()


def _security_table(entries: list[tuple[int, int]]) -> bytes:
    body = bytes([0x01, len(entries)])
    for oi, mode in entries:
        body += bytes([0x02, 0x02, 0x50]) + oi.to_bytes(2, "big")
        body += bytes([0x12]) + mode.to_bytes(2, "big")
    return body


def _apdus(data: bytes) -> list[bytes]:
    return [protocol.parse_frame(frame).apdu for frame in protocol.iter_698_frames(data)]


def _get_responses(data: bytes) -> list[bytes]:
    return [apdu for apdu in _apdus(data) if apdu[:2] == b"\x85\x01"]


def _get_dar(apdu: bytes) -> int:
    assert apdu[:2] == b"\x85\x01", apdu.hex()
    return apdu[8]


@case(
    "ACC-SEC-005",
    "a plaintext 698 GET of a non-listed object over IR is denied with the "
    "infrared RW DAR while the same GET on RS485-1 is served, a listed object "
    "is served over IR, and an explicit SecurityMode_EXData GET_PLAIN grant "
    "does not widen the IR list",
    ("dl698", "security", "ir"),
)
def infrared_plaintext_policy(ctx):
    # Policy run: blank security-mode table (SecurityMode_En reads 0xFF, so
    # the RS485 path is unrestricted) proves the IR list alone drives the DAR.
    run = ctx.run(
        cycles=10,
        scenario=(
            f"at 3 uart 2 {_get(1, RESTRICTED_OAD)}\n"
            f"at 5 uart 0 {_get(2, RESTRICTED_OAD)}\n"
            f"at 7 uart 2 {_get(3, IR_PLAIN_OAD)}\n"
        ),
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    ir = _get_responses(run.uart_ir_tx)
    rs485 = _get_responses(run.uart_tx)
    assert len(ir) == 2, [apdu.hex() for apdu in ir]
    assert len(rs485) == 1, [apdu.hex() for apdu in rs485]
    # Same request, different channel: denied on IR, served on RS485-1.
    assert _get_dar(ir[0]) == IR_DENIED_DAR, ir[0].hex()
    rs485_get = protocol.parse_get_response(rs485[0])
    assert (rs485_get.piid, rs485_get.oad) == (2, RESTRICTED_OAD), rs485[0].hex()
    assert rs485_get.data == bytes.fromhex("120000"), rs485[0].hex()
    # The IR plaintext list itself is served in plaintext.
    plain = protocol.parse_get_response(ir[1])
    assert (plain.piid, plain.oad) == (3, IR_PLAIN_OAD), ir[1].hex()
    assert plain.data[0] == 0x1C and len(plain.data) == 8, ir[1].hex()

    # Explicit-table run: SecurityMode_En on plus a GET_PLAIN grant for the
    # restricted OI. RS485-1 now serves it through the table; IR still denies.
    granted = ctx.run(
        cycles=10,
        scenario=(
            f"at 1 uart 0 {_set(1, 0xF1010300, _security_table([(0x3011, 0x8000)]))}\n"
            f"at 2 uart 0 {_set(2, 0xF1010200, SEC_ON)}\n"
            f"at 3 uart 0 {_645(0x14, FACTORY_LEAVE_DATA)}\n"
            f"at 5 uart 2 {_get(3, RESTRICTED_OAD)}\n"
            f"at 6 uart 0 {_get(4, RESTRICTED_OAD)}\n"
            f"at 7 uart 2 {_get(5, IR_PLAIN_OAD)}\n"
        ),
    )
    assert granted.exit_code == 0, f"firmware_sim exited {granted.exit_code}"
    set_apdus = [apdu for apdu in _apdus(granted.uart_tx) if apdu[:1] == b"\x86"]
    assert [protocol.parse_set_response(apdu) for apdu in set_apdus] == [(1, 0), (2, 0)]
    ir = _get_responses(granted.uart_ir_tx)
    rs485 = _get_responses(granted.uart_tx)
    assert len(ir) == 2, [apdu.hex() for apdu in ir]
    assert len(rs485) == 1, [apdu.hex() for apdu in rs485]
    assert _get_dar(ir[0]) == IR_DENIED_DAR, ir[0].hex()
    allowed = protocol.parse_get_response(rs485[0])
    assert (allowed.piid, allowed.oad) == (4, RESTRICTED_OAD), rs485[0].hex()
    assert allowed.data == bytes.fromhex("120000"), rs485[0].hex()
    plain = protocol.parse_get_response(ir[1])
    assert (plain.piid, plain.oad) == (5, IR_PLAIN_OAD), ir[1].hex()
    assert plain.data[0] == 0x1C and len(plain.data) == 8, ir[1].hex()
