"""DL/T 698.45 security-mode acceptance rows.

SecurityMode_En (0xF1010200) gates the SecurityMode_EXData table (0xF1010300).
The mode cases configure the table in factory mode, leave factory through 645,
then read the response DARs. The twin's ESAM chip model in tests/sim/sim_esam.c
answers the security commands with a reversible XOR cipher for SID_MAC, so the
cipher/MAC allow paths run end to end; `esam deny|fault` forces the reject
branches. Scope: SID-only is covered by the port unit tests (the twin models
SID_MAC), and RN/RN_MAC are covered for plaintext.
"""

from __future__ import annotations

from cases import case

import protocol

BLANK_SA = b"\xff" * 6
SEC_ON = b"\x11\x01"
BOOL_ON = b"\x03\x01"
CIPHER_BLOCK = b"\x11" * 8
FACTORY_LEAVE_DATA = (
    protocol.data_id_bytes("A8000100") + b"\x02\x00\x00\x00" + b"\x00" * 4 + b"\x00"
)


def _frame(apdu: bytes, ctrl: int = 0x43) -> bytes:
    return protocol.build_frame(apdu, sa=BLANK_SA, ca=0x10, ctrl=ctrl)


def _get(piid: int, oad: int) -> str:
    return _frame(protocol.get_request(piid, oad)).hex()


def _set(piid: int, oad: int, data: bytes) -> str:
    return _frame(protocol.set_request(piid, oad, data)).hex()


def _action(piid: int, oi: int, method: int, param: bytes) -> str:
    return _frame(protocol.action_request(piid, oi, method, mode=0, param=param)).hex()


def _645(control: int, data: bytes) -> str:
    body = bytes([0x68]) + b"\xff" * 6 + bytes([0x68, control, len(data)])
    body += bytes((byte + 0x33) & 0xFF for byte in data)
    return (body + bytes([protocol.checksum(body), 0x16])).hex()


def _security_request(choice: int, inner: bytes, verification: int) -> str:
    apdu = bytes([0x10, choice, len(inner)]) + inner + bytes([verification])
    return _frame(apdu).hex()


def _security_table(entries: list[tuple[int, int]]) -> bytes:
    body = bytes([0x01, len(entries)])
    for oi, mode in entries:
        body += bytes([0x02, 0x02, 0x50]) + oi.to_bytes(2, "big")
        body += bytes([0x12]) + mode.to_bytes(2, "big")
    return body


def _apdus(run) -> list[bytes]:
    return [protocol.parse_frame(frame).apdu for frame in protocol.iter_698_frames(run.uart_tx)]


def _get_dar(apdu: bytes) -> int:
    assert apdu[:2] == b"\x85\x01", apdu.hex()
    return apdu[8]


def _esam_mac(*parts: bytes) -> bytes:
    """The twin ESAM model: four bytes of FNV-1a over the plaintext bytes."""
    value = 0x811C9DC5
    for part in parts:
        for byte in part:
            value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return value.to_bytes(4, "big")


def _crypt(data: bytes) -> bytes:
    """The twin's reversible ciphertext transform (XOR 0x5A)."""
    return bytes(byte ^ 0x5A for byte in data)


def _connect() -> str:
    """Symmetry CONNECT; the twin ESAM model answers the key consult."""
    return _frame(protocol.connect_request(1, 2)).hex()


def _security_sid_mac(inner: bytes, *, choice: int, mac: bytes | None = None,
                      sid: int | None = None) -> str:
    """SID_MAC request. The SID's low bit tells the model ciphertext/plaintext;
    the MAC always covers the plaintext data unit."""
    if sid is None:
        sid = 0x01020305 if choice else 0x01020304
    head = sid.to_bytes(4, "big")
    wire = _crypt(inner) if choice else inner
    mac = _esam_mac(head, inner) if mac is None else mac
    apdu = (
        bytes([0x10, choice, len(wire)])
        + wire
        + b"\x00"
        + head
        + b"\x00"
        + bytes([len(mac)])
        + mac
    )
    return _frame(apdu).hex()


def _security_rn(inner: bytes) -> str:
    apdu = (
        bytes([0x10, 0x00, len(inner)])
        + inner
        + bytes([0x01, 0x10])
        + bytes(range(16))
    )
    return _frame(apdu).hex()


def _security_sid_mac_attach(inner: bytes, attach: bytes, choice: int) -> str:
    """SID_MAC request with an explicit AttachData payload; the attach prefix
    declares the chip transceive length and must not exceed the staged bytes."""
    head = (0x01020305 if choice else 0x01020304).to_bytes(4, "big")
    wire = _crypt(inner) if choice else inner
    apdu = (
        bytes([0x10, choice, len(wire)])
        + wire
        + b"\x00"
        + head
        + bytes([len(attach)])
        + attach
        + bytes([4])
        + _esam_mac(head, inner)
    )
    return protocol.build_frame(apdu, sa=b"\xaa" * 6, ca=0x10, ctrl=0x43,
                                sa_type=3).hex()


def _security_rn_mac(inner: bytes) -> str:
    rn = bytes(range(16))
    head = bytes([0x80, 0x0E, 0x40, 0x02])
    mac = _esam_mac(head, rn, inner)
    apdu = (
        bytes([0x10, 0x00, len(inner)])
        + inner
        + bytes([0x02, 0x10])
        + rn
        + bytes([0x04])
        + mac
    )
    return _frame(apdu).hex()


def _split_security(apdu: bytes) -> tuple[int, bytes, bytes]:
    """Return (security choice, protected data, verification tail)."""
    assert apdu[0] == 0x90, apdu.hex()
    length = apdu[2]  # the test responses stay under the one-byte A-XDR form
    return apdu[1], apdu[3 : 3 + length], apdu[3 + length :]


def _unprotect(choice: int, data: bytes) -> bytes:
    return _crypt(data) if choice else data


def _assert_mac_tail(tail: bytes) -> None:
    assert tail[:3] == b"\x01\x00\x04", tail.hex()
    assert len(tail) == 7, tail.hex()


def _assert_protected_get(apdu: bytes, choice: int, piid: int, oad: int,
                          data: bytes) -> tuple[bytes, bytes]:
    got_choice, inner, tail = _split_security(apdu)
    assert got_choice == choice, apdu.hex()
    plain = _unprotect(choice, inner)
    result = protocol.parse_get_response(plain)
    assert (result.piid, result.oad, result.data) == (piid, oad, data), plain.hex()
    _assert_mac_tail(tail)
    return plain, tail


def _assert_protected_action(apdu: bytes, choice: int, oi: int, method: int,
                             dar: int) -> tuple[bytes, bytes]:
    got_choice, inner, tail = _split_security(apdu)
    assert got_choice == choice, apdu.hex()
    plain = _unprotect(choice, inner)
    result = protocol.parse_action_response(plain)
    assert (result.oi, result.method, result.dar) == (oi, method, dar), plain.hex()
    _assert_mac_tail(tail)
    return plain, tail


@case(
    "ACC-SEC-001",
    "a listed OI is denied with DAR 20 or served with DAR 0/4 according to its "
    "security mode word, and SecurityMode_En=0 leaves the same table unenforced",
    ("dl698", "security"),
)
def security_mode_lookup(ctx):
    table = _security_table(
        [
            (0x3011, 0x4000),  # GET plain not allowed
            (0x202C, 0x8000),  # GET plain allowed
            (0x4300, 0x0800),  # SET plain allowed
            (0x5000, 0x0400),  # SET plain MAC required
        ]
    )
    enabled = ctx.run(
        cycles=12,
        scenario=(
            f"at 1 uart 0 {_set(1, 0xF1010300, table)}\n"
            f"at 2 uart 0 {_set(2, 0xF1010200, SEC_ON)}\n"
            f"at 3 uart 0 {_645(0x14, FACTORY_LEAVE_DATA)}\n"
            f"at 5 uart 0 {_get(3, 0x30110400)}\n"
            f"at 6 uart 0 {_get(4, 0x202C0200)}\n"
            f"at 7 uart 0 {_set(5, 0x43000700, BOOL_ON)}\n"
            f"at 8 uart 0 {_set(6, 0x50000400, BOOL_ON)}\n"
            f"at 9 uart 0 {_get(7, 0xF1010300)}\n"
        ),
    )
    assert enabled.exit_code == 0, f"firmware_sim exited {enabled.exit_code}"
    apdus = _apdus(enabled)
    assert len(apdus) == 7, [apdu.hex() for apdu in apdus]
    assert protocol.parse_set_response(apdus[0]) == (1, 0), apdus[0].hex()
    assert protocol.parse_set_response(apdus[1]) == (2, 0), apdus[1].hex()
    assert _get_dar(apdus[2]) == 20, apdus[2].hex()
    assert _get_dar(apdus[3]) == 4, apdus[3].hex()
    assert protocol.parse_set_response(apdus[4]) == (5, 0), apdus[4].hex()
    assert protocol.parse_set_response(apdus[5]) == (6, 20), apdus[5].hex()
    readback = apdus[6]
    assert readback[7] == 0x01, readback.hex()
    data = readback[8:-2]
    for entry in ("503011124000", "50202c128000", "504300120800", "505000120400"):
        assert bytes.fromhex(entry) in data, (entry, data.hex())

    bypassed = ctx.run(
        cycles=8,
        scenario=(
            f"at 1 uart 0 {_set(1, 0xF1010300, table)}\n"
            f"at 2 uart 0 {_645(0x14, FACTORY_LEAVE_DATA)}\n"
            f"at 4 uart 0 {_get(2, 0x30110400)}\n"
            f"at 5 uart 0 {_set(3, 0x50000400, BOOL_ON)}\n"
        ),
    )
    assert bypassed.exit_code == 0, f"firmware_sim exited {bypassed.exit_code}"
    apdus = _apdus(bypassed)
    assert len(apdus) == 3, [apdu.hex() for apdu in apdus]
    assert protocol.parse_get_response(apdus[1]).data == bytes.fromhex("120000")
    assert protocol.parse_set_response(apdus[2]) == (3, 3), apdus[2].hex()


@case(
    "ACC-SEC-002",
    "a security request with verification choice 4, with ciphertext plus "
    "SID_MAC on an unconnected link, and a unicast plaintext ACTION on the "
    "broadcast-time object 0x40007F00 each return the expected "
    "SECURITY_Response DAR; a security choice of 0x02 is rejected with DAR 1 "
    "before the wrapped ACTION runs; connected, a SID_MAC ciphertext request and "
    "a plaintext RN request are served through the ESAM model, and a wrong MAC "
    "is rejected with DAR 15",
    ("dl698", "security"),
)
def security_request_checks(ctx):
    attack_attach = b"\xff\xff"
    # Inner ACTION-Request-Normal on OI 0x5000 (the repro red-team frame) with
    # an RN verification tail: choice 0x02 used to map to NONE, run the inner
    # ACTION, and only fail while wrapping the response (DAR 255).
    attack_inner = bytes.fromhex("070101500003000000")
    attack = (
        bytes([0x10, 0x02, len(attack_inner)])
        + attack_inner
        + bytes([0x01, 0x10])
        + bytes(range(16))
    )
    denied = ctx.run(
        cycles=6,
        scenario=(
            f"at 1 uart 0 {_security_request(0x00, protocol.get_request(1, 0xF1010200), 0x04)}\n"
            f"at 2 uart 0 {_security_request(0x01, CIPHER_BLOCK, 0x00)}\n"
            f"at 3 uart 0 {_security_request(0x00, protocol.action_request(3, 0x4000, 0x7F, mode=0), 0x01)}\n"
            f"at 4 uart 0 {_security_sid_mac_attach(protocol.get_request(4, 0x80000400), attack_attach, 1)}\n"
            f"at 5 uart 0 {_frame(attack).hex()}\n"
        ),
    )
    assert denied.exit_code == 0, f"firmware_sim exited {denied.exit_code}"
    apdus = _apdus(denied)
    assert [apdu.hex() for apdu in apdus] == [
        "90020100", "90020f00", "90020300", "90020f00", "90020100"
    ], [apdu.hex() for apdu in apdus]

    inner = protocol.get_request(2, 0x80000400)
    wrong_mac = b"\x00\x00\x00\x00"
    invalid_inner = bytes.fromhex("05090102030405")  # GET choice 9 is invalid
    allowed = ctx.run(
        cycles=9,
        scenario=(
            f"at 1 uart 0 {_connect()}\n"
            f"at 2 uart 0 {_security_sid_mac(inner, choice=1)}\n"
            f"at 3 uart 0 {_security_rn(inner)}\n"
            f"at 4 uart 0 {_security_sid_mac(inner, choice=1, mac=wrong_mac)}\n"
            f"at 5 uart 0 {_security_rn(invalid_inner)}\n"
        ),
    )
    assert allowed.exit_code == 0, f"firmware_sim exited {allowed.exit_code}"
    apdus = _apdus(allowed)
    assert len(apdus) == 5, [apdu.hex() for apdu in apdus]
    assert protocol.parse_connect_response(apdus[0]).result == 0, apdus[0].hex()
    cipher_plain, cipher_tail = _assert_protected_get(
        apdus[1], 1, 2, 0x80000400, bytes.fromhex("040800"))
    # The protected data is really transformed, and the tail MAC covers the
    # plaintext response with the ciphertext SID_MAC command head.
    assert _split_security(apdus[1])[1] != cipher_plain, apdus[1].hex()
    assert cipher_tail[3:] == _esam_mac(
        bytes([0x81, 0x1C, 0x00, 0xA7]), cipher_plain), cipher_tail.hex()
    _assert_protected_get(apdus[2], 0, 2, 0x80000400, bytes.fromhex("040800"))
    # The RN response is chip-protected with the stored nonce: the tail MAC
    # is the model MAC over the RN plaintext command head, the 16-byte RN and
    # the protected data.
    _, rn_protected, rn_tail = _split_security(apdus[2])
    assert rn_tail[3:] == _esam_mac(bytes([0x80, 0x0E, 0x40, 0x02]),
                                    bytes(range(16)), rn_protected), rn_tail.hex()
    assert apdus[3].hex() == "90020f00", apdus[3].hex()
    # P2: an inner parse error of a verified security request is itself a
    # protected SECURITY-Response, not a bare ERROR_S-Response.
    error_choice, error_inner, _ = _split_security(apdus[4])
    assert error_choice == 0, apdus[4].hex()
    assert error_inner[:1] == b"\xee", error_inner.hex()
    assert error_inner[2] == 1, error_inner.hex()  # DAR_HARDWARE_INVALID


@case(
    "ACC-SEC-006",
    "with SecurityMode_En on, plaintext GET is served where GET_PLAIN is set, "
    "plaintext ACTION runs where ACTION_PLAIN is set, and plaintext ACTION is "
    "denied with DAR 20 where only ACTION_PLAIN_MAC is set; a ciphertext "
    "SID_MAC ACTION on the same object is allowed where the plaintext RN "
    "variant is denied",
    ("dl698", "security"),
)
def security_mode_transition(ctx):
    table = _security_table(
        [
            (0x8000, 0x8080),  # GET_PLAIN + ACTION_PLAIN
            (0x2015, 0x0080),  # ACTION_PLAIN
            (0x5000, 0x0040),  # ACTION_PLAIN_MAC
        ]
    )
    run = ctx.run(
        cycles=10,
        scenario=(
            f"at 1 uart 0 {_set(1, 0xF1010300, table)}\n"
            f"at 2 uart 0 {_set(2, 0xF1010200, SEC_ON)}\n"
            f"at 3 uart 0 {_645(0x14, FACTORY_LEAVE_DATA)}\n"
            f"at 5 uart 0 {_get(3, 0x80000400)}\n"
            f"at 6 uart 0 {_action(4, 0x2015, 0x7F, bytes.fromhex('042000000001'))}\n"
            f"at 7 uart 0 {_action(5, 0x5000, 3, bytes.fromhex('120000'))}\n"
        ),
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    apdus = _apdus(run)
    assert len(apdus) == 5, [apdu.hex() for apdu in apdus]
    assert protocol.parse_set_response(apdus[0]) == (1, 0), apdus[0].hex()
    assert protocol.parse_set_response(apdus[1]) == (2, 0), apdus[1].hex()
    assert protocol.parse_get_response(apdus[2]).data == bytes.fromhex("040800")
    allowed = protocol.parse_action_response(apdus[3])
    assert (allowed.oi, allowed.method, allowed.dar) == (0x2015, 0x7F, 0), apdus[3].hex()
    denied = protocol.parse_action_response(apdus[4])
    assert (denied.oi, denied.method, denied.dar) == (0x5000, 3, 20), apdus[4].hex()

    secured = ctx.run(
        cycles=10,
        scenario=(
            f"at 1 uart 0 {_set(1, 0xF1010300, table)}\n"
            f"at 2 uart 0 {_set(2, 0xF1010200, SEC_ON)}\n"
            f"at 3 uart 0 {_645(0x14, FACTORY_LEAVE_DATA)}\n"
            f"at 4 uart 0 {_connect()}\n"
            f"at 5 uart 0 {_security_rn(protocol.action_request(3, 0x5000, 3, mode=0, param=bytes.fromhex('120000')))}\n"
            f"at 6 uart 0 {_security_sid_mac(protocol.action_request(4, 0x5000, 3, mode=0, param=bytes.fromhex('120000')), choice=1)}\n"
        ),
    )
    assert secured.exit_code == 0, f"firmware_sim exited {secured.exit_code}"
    apdus = _apdus(secured)
    assert len(apdus) == 5, [apdu.hex() for apdu in apdus]
    assert protocol.parse_connect_response(apdus[2]).result == 0, apdus[2].hex()
    _assert_protected_action(apdus[3], 0, 0x5000, 3, 20)
    cipher_plain, _ = _assert_protected_action(apdus[4], 1, 0x5000, 3, 0)
    assert _split_security(apdus[4])[1] != cipher_plain, apdus[4].hex()


@case(
    "ACC-698-005",
    "a ciphertext SID_MAC request is decrypted and served under a "
    "SECURITY_Response MAC tail, a plaintext RN_MAC request is MAC-verified "
    "and served, a wrong MAC is rejected with DAR 15, and the injectable ESAM "
    "model can deny or fault the chip check",
    ("dl698", "security"),
)
def esam_security_request(ctx):
    inner = protocol.get_request(2, 0x80000400)
    forced_mac = b"\xde\xad\xbe\xef"
    rn = bytes(range(16))
    run = ctx.run(
        cycles=13,
        scenario=(
            f"at 1 uart 0 {_connect()}\n"
            f"at 2 uart 0 {_security_rn_mac(inner)}\n"
            f"at 3 uart 0 {_security_sid_mac(inner, choice=1)}\n"
            f"at 4 uart 0 {_security_sid_mac(inner, choice=1, mac=forced_mac)}\n"
            f"at 5 esam deny\n"
            f"at 6 uart 0 {_security_sid_mac(inner, choice=1)}\n"
            f"at 7 esam ok\n"
            f"at 8 uart 0 {_security_sid_mac(inner, choice=1)}\n"
            f"at 9 esam fault\n"
            f"at 10 uart 0 {_security_sid_mac(inner, choice=1)}\n"
        ),
    )
    assert run.exit_code == 0, f"firmware_sim exited {run.exit_code}"
    apdus = _apdus(run)
    assert len(apdus) == 7, [apdu.hex() for apdu in apdus]
    assert protocol.parse_connect_response(apdus[0]).result == 0, apdus[0].hex()
    rn_plain, rn_tail = _assert_protected_get(apdus[1], 0, 2, 0x80000400,
                                              bytes.fromhex("040800"))
    assert rn_tail[3:] == _esam_mac(bytes([0x80, 0x0E, 0x40, 0x02]), rn,
                                    rn_plain), rn_tail.hex()
    cipher_plain, cipher_tail = _assert_protected_get(
        apdus[2], 1, 2, 0x80000400, bytes.fromhex("040800"))
    # The wire data is not the plaintext; the MAC covers the plaintext.
    assert _split_security(apdus[2])[1] != cipher_plain, apdus[2].hex()
    assert cipher_tail[3:] == _esam_mac(bytes([0x81, 0x1C, 0x00, 0xA7]),
                                        cipher_plain), cipher_tail.hex()
    assert apdus[3].hex() == "90020f00", apdus[3].hex()
    assert apdus[4].hex() == "90020f00", apdus[4].hex()
    _assert_protected_get(apdus[5], 1, 2, 0x80000400, bytes.fromhex("040800"))
    assert apdus[6].hex() == "90020f00", apdus[6].hex()
