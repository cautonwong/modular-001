from __future__ import annotations

from cases import case
from sim import EEPROM_SIZE

import parameters
import protocol

# A blank EEPROM leaves the meter TSA at FF FF FF FF FF FF. The protocol
# builders reject that address and the FF password bytes, so 645 requests are
# framed locally the way test_dl645.py does.
BLANK_ADDRESS = b"\xff" * 6

# A blank EEPROM leaves Pass02Err_Cnt at 0xFF, which Cmp_Password() treats as a
# permanent lockout. Seed it to 0 so the plaintext password is compared
# (fr_645.c:557, test_dl645.py:15-22).
PASS02_ERR_CNT_OFFSET = 18138

STATUS_OAD = 0x80000500
SWITCH_OFF_COUNT = 0x301F0400
SWITCH_ON_COUNT = 0x30200400


def _seed(**overrides) -> bytes:
    seed = bytearray([0xFF]) * EEPROM_SIZE
    seed[PASS02_ERR_CNT_OFFSET] = 0
    values = {"remote_relay_off_time": 0}
    values.update(overrides)
    return parameters.set_parameters(bytes(seed), values)


def _698(piid: int, oad: int) -> str:
    return protocol.build_frame(
        protocol.get_request(piid, oad), sa=b"\xff" * 6, ca=0x10, ctrl=0x43
    ).hex()


def _gets(run) -> list[bytes]:
    frames = protocol.iter_698_frames(run.uart_tx)
    return [protocol.parse_get_response(protocol.parse_frame(frame).apdu).data for frame in frames]


def _count(data: bytes) -> int:
    # class 7 event count: long-unsigned <count> (get_current_record_number)
    assert data[0] == 0x12 and len(data) == 3, data.hex()
    return int.from_bytes(data[1:3], "big")


def _frame(address: bytes, control: int, data: bytes) -> bytes:
    # The factory-mode value 0xFB plus the 0x33 offset overflows a byte, which
    # protocol._escape refuses; the firmware only subtracts the offset.
    body = bytes([0x68]) + address + bytes([0x68, control, len(data)])
    body += bytes((byte + protocol.DATA_OFFSET) & 0xFF for byte in data)
    return body + bytes([protocol.checksum(body), 0x16])


def _factory_frame() -> bytes:
    data = (
        protocol.data_id_bytes("A8000100")
        + b"\x02\x00\x00\x00"
        + b"\x00\x00\x00\x00"
        + b"\xfb"
    )
    return _frame(BLANK_ADDRESS, 0x14, data)


def _control(command: int, valid_until: bytes) -> bytes:
    data = (
        b"\x02\xff\xff\xff"
        + b"\x00\x00\x00\x00"
        + bytes([command])
        + b"\x00"
        + valid_until
    )
    return _frame(BLANK_ADDRESS, 0x1C, data)


def _645(run) -> list[bytes]:
    return protocol.iter_645_frames(run.uart_tx)


def _parse_645(frame: bytes) -> tuple[str, int, bytes]:
    address, control, raw = protocol.parse_frame_645(frame)
    return address, control, bytes((byte - protocol.DATA_OFFSET) & 0xFF for byte in raw)


@case(
    "ACC-645-003",
    "a 645 trip command (C=1C, N1=1A) drops the relay and records SwitchOffS; "
    "a direct close (N1=1C) picks the relay up and records SwitchOnS",
    ("645", "control", "relay"),
)
def relay_control_645(ctx):
    factory = _factory_frame()
    trip = _control(protocol.CMD_TRIP, bytes.fromhex("000412300421"))
    close = _control(0x1C, bytes.fromhex("000412300421"))

    scenario = (
        f"at 1 uart 0 {factory.hex()}\n"
        f"at 2 uart 0 {trip.hex()}\n"
        f"at 3 uart 0 {_698(1, STATUS_OAD)}\n"
        f"at 4 uart 0 {_698(2, SWITCH_OFF_COUNT)}\n"
        f"at 6 uart 0 {close.hex()}\n"
        f"at 7 uart 0 {_698(3, STATUS_OAD)}\n"
        f"at 8 uart 0 {_698(4, SWITCH_ON_COUNT)}\n"
    )
    run = ctx.run(
        cycles=10,
        seed_eeprom=_seed(),
        scenario=scenario,
        start_time="2021-04-30 12:00:00",
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"

    frames = _645(run)
    assert len(frames) == 3, f"expected three 645 responses: {run.uart_tx.hex()}"
    controls = []
    for frame in frames:
        address, control, data = _parse_645(frame)
        assert address == "ffffffffffff", address
        controls.append(control)
    assert controls == [0x94, 0x9C, 0x9C], controls

    gets = _gets(run)
    assert len(gets) == 4, f"expected four 698 responses: {run.uart_tx.hex()}"
    assert gets[0] == bytes.fromhex("040880"), gets[0].hex()
    assert _count(gets[1]) == 1, gets[1].hex()
    assert gets[2] == bytes.fromhex("040800"), gets[2].hex()
    assert _count(gets[3]) == 1, gets[3].hex()

    actions = [
        (int(parts[1]), parts[-1]) for parts in (line.split() for line in run.relay_log)
    ]
    # Cycle 0 re-asserts the relay at power-on; the injected commands follow.
    assert actions[-2:] == [(2, "disconnect"), (6, "connect")], run.relay_log
