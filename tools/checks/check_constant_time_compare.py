#!/usr/bin/env python3
"""Reject non-constant-time memcmp on credentials in security C files.

The scan covers production C sources whose path names a security, ESAM,
authentication or credential unit. A ``memcmp`` call is flagged when either
its arguments or its enclosing function name carries a sensitive identifier
(password, MAC, secret, token, hash or digest). The helper ``nd_consttime_eq``
is the approved replacement.
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PRODUCTION_ROOTS = ("domains", "components", "infra", "targets")
SKIP_PARTS = {"tests", "third_party", "vendor", "build", "backupfiles",
              "__pycache__"}
SECURITY_PATH_PARTS = {
    "security", "secure", "esam", "auth", "password", "passwd", "crypto",
    "secret", "token", "hash", "digest"
}
SENSITIVE_IDENTIFIER_PARTS = {
    "password", "passwd", "mac", "secret", "token", "hash", "digest"
}
MEMCMP = re.compile(r"\bmemcmp\s*\(")
IDENTIFIER = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")


def strip_comments(line: str, in_block: bool) -> tuple[str, bool]:
    out = []
    i = 0
    while i < len(line):
        if in_block:
            end = line.find("*/", i)
            if end < 0:
                return "".join(out), True
            i = end + 2
            in_block = False
            continue
        start = line.find("/*", i)
        slashes = line.find("//", i)
        if slashes >= 0 and (start < 0 or slashes < start):
            out.append(line[i:slashes])
            return "".join(out), False
        if start < 0:
            out.append(line[i:])
            return "".join(out), False
        out.append(line[i:start])
        i = start + 2
        in_block = True
    return "".join(out), in_block


def is_security_path(relative: str) -> bool:
    parts = [part for part in re.split(r"[/_.-]+", relative.lower()) if part]
    return bool(set(parts) & SECURITY_PATH_PARTS)


def sensitive_identifiers(text: str) -> bool:
    for identifier in IDENTIFIER.findall(text):
        parts = [part for part in identifier.lower().split("_") if part]
        if set(parts) & SENSITIVE_IDENTIFIER_PARTS:
            return True
    return False


def scan_source(relative: str, text: str) -> list[tuple[int, str]]:
    if not is_security_path(relative):
        return []
    violations: list[tuple[int, str]] = []
    depth = 0
    function = ""
    signature: list[str] = []
    in_block = False
    for lineno, raw in enumerate(text.splitlines(), 1):
        line, in_block = strip_comments(raw, in_block)
        stripped = line.strip()
        if not stripped:
            continue
        if depth == 0 and not stripped.startswith("#"):
            signature.append(stripped)
            if "{" in line:
                head = " ".join(signature).split("{", 1)[0].strip()
                match = re.search(r"([A-Za-z_]\w*)\s*\([^;{}]*\)\s*$", head)
                function = match.group(1) if match else ""
                signature = []
            elif ";" in line:
                signature = []
        if MEMCMP.search(line):
            statement = stripped
            if sensitive_identifiers(statement) or sensitive_identifiers(function):
                violations.append((lineno, function or "<file scope>"))
        depth += line.count("{") - line.count("}")
        if depth <= 0:
            depth = 0
            if "}" in line:
                function = ""
                signature = []
    return violations


def production_sources(root: Path = ROOT) -> list[tuple[Path, str]]:
    try:
        output = subprocess.check_output(
            ["git", "-C", str(root), "ls-files", "-z"],
            stderr=subprocess.DEVNULL)
        paths = [name for name in output.decode().split("\0") if name]
    except (OSError, subprocess.CalledProcessError):
        paths = []
        for base in PRODUCTION_ROOTS:
            start = root / base
            if start.is_dir():
                for path in start.rglob("*"):
                    if path.suffix in (".c", ".h"):
                        paths.append(path.relative_to(root).as_posix())
    result = []
    for relative in sorted(paths):
        if not relative.endswith((".c", ".h")):
            continue
        if not relative.startswith(tuple(base + "/" for base in PRODUCTION_ROOTS)):
            continue
        parts = set(relative.split("/"))
        if parts & SKIP_PARTS:
            continue
        result.append((root / relative, relative))
    return result


def self_check() -> list[str]:
    failures: list[str] = []
    fixtures = [
        ("password arg", "domains/common/security/fixture.c",
         "int check(const uint8_t *password, const uint8_t *stored) {\n"
         "    return memcmp(password, stored, 8) == 0;\n}\n", 1),
        ("mac function", "domains/common/security/esam_result.c",
         "int nd_esam_mac_optional_matches(const uint8_t *a, const uint8_t *b) {\n"
         "    return memcmp(a, b, 4) == 0;\n}\n", 1),
        ("mac field", "targets/x/security/port.c",
         "int verify(void *ctx) {\n"
         "    return memcmp(output.MAC_data, req->mac, 4) == 0;\n}\n", 1),
        ("constant-time helper", "domains/common/security/safe.c",
         "int check_password(const uint8_t *password, const uint8_t *stored) {\n"
         "    return nd_consttime_eq(password, stored, 8);\n}\n", 0),
        ("non-security file", "components/services/ota_verify/ota_verify.c",
         "int verify(const uint8_t *digest, const uint8_t *expected) {\n"
         "    return memcmp(digest, expected, 32) == 0;\n}\n", 0),
        ("public key compare", "components/security/ed25519/impl.c",
         "int nd_ed25519_verify(const uint8_t *encoded, const uint8_t *identity) {\n"
         "    return memcmp(encoded, identity, 32) == 0;\n}\n", 0),
        ("non-sensitive argument", "targets/x/security/port.c",
         "int compare_address(const uint8_t *addr, const uint8_t *peer) {\n"
         "    return memcmp(addr, peer, 6) == 0;\n}\n", 0),
    ]
    for name, relative, source, expected in fixtures:
        found = scan_source(relative, source)
        if len(found) != expected:
            failures.append(f"self-check: {name} returned {len(found)} hits, "
                            f"expected {expected}")
    return failures


def repo_violations(root: Path = ROOT) -> list[str]:
    errors: list[str] = []
    for path, relative in production_sources(root):
        try:
            text = path.read_text(encoding="utf-8", errors="replace")
        except OSError as error:
            errors.append(f"{relative}: cannot read: {error}")
            continue
        for lineno, function in scan_source(relative, text):
            errors.append(
                f"{relative}:{lineno}: memcmp on sensitive data in "
                f"{function}; use nd_consttime_eq")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    self_failures = self_check()
    for failure in self_failures:
        print(failure, file=sys.stderr)
    if self_failures:
        return 1
    print("constant-time compare self-check ok")
    errors = repo_violations(args.root)
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    print("constant-time compare check ok (0 production violations)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
