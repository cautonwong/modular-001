#!/usr/bin/env python3
"""Driver behavior-contract gate for infra/drivers/<class>/<chip>.

Checks the six shipped off-board device drivers:
  * opaque fixed storage or stateless ops table in the public header;
  * zero mutable globals in driver sources;
  * injected bus struct plus nonblocking start/step for slow devices
    (rn8209 is a registered pure-register O(1) interface);
  * a host fake-bus unit test under tests/unit/ for every driver (100%);
  * no SoC #ifdef/#if conditionals, vendor/RTOS headers, or delay waiting in
    start/step functions.

Every invocation runs an embedded positive/negative self-check before scanning
the real repository.
"""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CHECKS = Path(__file__).resolve().parent
sys.path.insert(0, str(CHECKS))
import check_drivers
import check_mutable_globals
import modules

INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
COND = re.compile(r'^\s*#\s*(if|ifdef|ifndef|elif)\b(.*)$')
GUARD_NEXT = re.compile(r'^\s*#\s*define\s+(\w+)')
SLOW_DRIVERS = {"metering/rn8209", "security/esam",
                "storage/eeprom", "storage/mx25l3206e"}
# Registered exception: rn8209 is a pure register O(1) interface (no erase/wait
# machine), kept as a contract entry so it cannot silently grow hidden waits.
PURE_REGISTER_O1 = {"metering/rn8209"}
BANNED_HEADER_HINTS = re.compile(
    r"(^|/)(stm32|zephyr|freertos|threadx|cmsis|hal|soc|vendor)(/|\.|_)",
    re.IGNORECASE)


def _strip_guard(text: str) -> list[str]:
    """Return conditional-directive lines other than the include guard."""
    lines = text.splitlines()
    errors: list[str] = []
    for index, line in enumerate(lines):
        match = COND.match(line)
        if not match:
            continue
        if match.group(1) == "ifndef":
            name = match.group(2).strip().split()[0] if match.group(2).strip() else ""
            following = ""
            for later in lines[index + 1:]:
                if later.strip():
                    following = later
                    break
            next_match = GUARD_NEXT.match(following)
            if name and next_match and next_match.group(1) == name:
                continue
        errors.append(line.strip())
    return errors


def _driver_dirs(root: Path) -> list[Path]:
    base = root / "infra" / "drivers"
    if not base.is_dir():
        return []
    return sorted(path for path in base.glob("*/*") if path.is_dir())


def _unit_tests(root: Path, driver_rel: str) -> list[Path]:
    tests = root / "tests" / "unit"
    if not tests.is_dir():
        return []
    needle = f"infra/drivers/{driver_rel}/"
    hits = []
    for path in sorted(tests.glob("*.c")):
        try:
            text = path.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        if needle in text:
            hits.append(path)
    return hits


def catalog_records(root: Path = ROOT) -> list[dict]:
    """Structured driver contract rows reused by gen_catalog.py."""
    root = Path(root).resolve()
    units, _ = modules.load(root)
    owner = {source: unit for unit in units for source in unit["paths"]}
    records: list[dict] = []
    for directory in _driver_dirs(root):
        rel = directory.relative_to(root / "infra" / "drivers").as_posix()
        headers = sorted(directory.glob("*.h"))
        sources = sorted(directory.glob("*.c"))
        if not headers and not sources:
            continue
        header_text = "\n".join(path.read_text(encoding="utf-8", errors="replace")
                                for path in headers)
        header_rel = (headers[0].relative_to(root).as_posix()
                      if headers else "")
        unit_names = {owner[path.relative_to(root).as_posix()]["name"]
                      for path in headers + sources
                      if path.relative_to(root).as_posix() in owner}
        unit = sorted(unit_names)[0] if len(unit_names) == 1 else "?"
        has_storage = bool(re.search(r"_storage_t\b|_ops_t\b", header_text))
        if rel in PURE_REGISTER_O1:
            async_contract = "registered pure-register O(1)"
        elif (re.search(r"\w*_start\s*\(", header_text)
              and re.search(r"\w*step\s*\(", header_text)):
            async_contract = "yes (start/step)"
        elif re.search(r"\w*step\s*\(", header_text):
            async_contract = "yes (step)"
        else:
            async_contract = "n/a"
        tests = _unit_tests(root, rel)
        zero_globals = all(not check_mutable_globals.mutable(
            path.read_text(encoding="utf-8", errors="replace"))
            for path in sources)
        conditionals = []
        for path in sources + headers:
            text = path.read_text(encoding="utf-8", errors="replace")
            conditionals.extend(_strip_guard(text))
        zero_ifdef = not conditionals
        records.append({
            "unit": unit,
            "category": rel,
            "header": header_rel,
            "storage": has_storage,
            "async": async_contract,
            "tests": [path.relative_to(root).as_posix() for path in tests],
            "zero_globals": zero_globals,
            "zero_ifdef": zero_ifdef,
        })
    return sorted(records, key=lambda item: (item["category"], item["unit"]))


def _registered_in_cmake(root: Path, test: Path) -> bool:
    cmake = root / "tests" / "CMakeLists.txt"
    if not cmake.is_file():
        return True
    text = cmake.read_text(encoding="utf-8", errors="replace")
    if re.search(rf"\b{re.escape(test.stem)}\b", text):
        return True
    # A unit/*.c glob also registers the test in the host build.
    return bool(re.search(r"unit/\*\.c", text))


def scan(root: Path = ROOT) -> tuple[list[str], int]:
    root = Path(root).resolve()
    errors: list[str] = []
    covered = 0
    for directory in _driver_dirs(root):
        rel = directory.relative_to(root / "infra" / "drivers").as_posix()
        headers = sorted(directory.glob("*.h"))
        sources = sorted(directory.glob("*.c"))
        if not headers and not sources:
            continue
        header_text = "\n".join(path.read_text(encoding="utf-8", errors="replace")
                                for path in headers)
        source_texts = {path: path.read_text(encoding="utf-8", errors="replace")
                        for path in sources}
        if not re.search(r"_storage_t\b|_ops_t\b", header_text):
            errors.append(f"infra/drivers/{rel}: header declares neither "
                          "opaque *_storage_t nor stateless *_ops_t")
        for path, text in source_texts.items():
            line = text.count("\n") + 1
            found = check_mutable_globals.mutable(text)
            for kind, name, number in found:
                errors.append(f"{path.relative_to(root)}:{number}: mutable "
                              f"global {name!r} in driver ({kind})")
            for directive in _strip_guard(text):
                errors.append(f"{path.relative_to(root)}: conditional "
                              f"directive not allowed in driver: {directive}")
            for number, raw in enumerate(text.splitlines(), 1):
                match = INCLUDE.match(raw)
                if match:
                    target = match.group(1)
                    if (target in check_drivers.BANNED_INCLUDES
                            or target.startswith(check_drivers.BANNED_PREFIXES)
                            or BANNED_HEADER_HINTS.search(target)):
                        errors.append(f"{path.relative_to(root)}:{number}: "
                                      f"forbidden driver include {target}")
            errors.extend(check_drivers.rule_errors(
                path.relative_to(root).as_posix(), text))
        for header in headers:
            text = header.read_text(encoding="utf-8", errors="replace")
            for directive in _strip_guard(text):
                errors.append(f"{header.relative_to(root)}: conditional "
                              f"directive not allowed in driver: {directive}")
            for number, raw in enumerate(text.splitlines(), 1):
                match = INCLUDE.match(raw)
                if match:
                    target = match.group(1)
                    if (target in check_drivers.BANNED_INCLUDES
                            or target.startswith(check_drivers.BANNED_PREFIXES)
                            or BANNED_HEADER_HINTS.search(target)):
                        errors.append(f"{header.relative_to(root)}:{number}: "
                                      f"forbidden driver include {target}")
        tests = _unit_tests(root, rel)
        if not tests:
            errors.append(f"infra/drivers/{rel}: missing host unit test under "
                          "tests/unit/ (must include the driver header)")
        else:
            if not any(_registered_in_cmake(root, test) for test in tests):
                names = ", ".join(test.name for test in tests)
                errors.append(f"infra/drivers/{rel}: host unit test {names} is "
                              "not registered in tests/CMakeLists.txt")
            else:
                covered += 1
        if rel in SLOW_DRIVERS:
            if not re.search(r"_bus_t\b", header_text):
                errors.append(f"infra/drivers/{rel}: missing injected *_bus_t")
            if rel not in PURE_REGISTER_O1:
                if not re.search(r"\w*_start\s*\(", header_text):
                    errors.append(f"infra/drivers/{rel}: missing nonblocking *_start()")
                if not re.search(r"\w*step\s*\(", header_text):
                    errors.append(f"infra/drivers/{rel}: missing nonblocking *step()")
    return errors, covered


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _fixture(root: Path, test: bool = True, global_state: bool = False,
             ifdef_soc: bool = False, cmake_registered: bool = True) -> None:
    header = """#ifndef ND_INFRA_DRIVERS_TEST_CLEAN_CLEAN_H
#define ND_INFRA_DRIVERS_TEST_CLEAN_CLEAN_H
#include <stdint.h>
typedef union { uint64_t align; uint8_t bytes[8]; } nd_clean_storage_t;
typedef struct { void *ctx; int (*transfer)(void *ctx, uint8_t **buf); } nd_clean_bus_t;
typedef struct nd_clean nd_clean_t;
nd_clean_t *nd_clean_start(nd_clean_t *dev, uint32_t now_us);
int nd_clean_step(nd_clean_t *dev, uint32_t now_us);
#endif
"""
    source = '#include "infra/drivers/test/clean/clean.h"\n'
    if global_state:
        source += "static int leaked_counter;\n"
    if ifdef_soc:
        source += "#ifdef STM32\nint platform_hack(void);\n#endif\n"
    source += """struct nd_clean { int state; };
nd_clean_t *nd_clean_start(nd_clean_t *dev, uint32_t now_us)
{
    (void)now_us;
    if (dev != NULL) { dev->state = 1; }
    return dev;
}
int nd_clean_step(nd_clean_t *dev, uint32_t now_us)
{
    (void)now_us;
    return dev == NULL ? -1 : 1;
}
"""
    _write(root / "infra/drivers/test/clean/clean.h", header)
    _write(root / "infra/drivers/test/clean/clean.c", source)
    if test:
        _write(root / "tests/unit/test_clean.c",
               '#include "infra/drivers/test/clean/clean.h"\n')
        _write(root / "tests/CMakeLists.txt",
               "set(DRIVER_CONTRACT_TESTS test_clean)\n"
               if cmake_registered else "project(tests)\n")


def self_check() -> list[str]:
    failures: list[str] = []

    def expect(name: str, root: Path, needle: str | None,
               expected_covered: int = 0) -> None:
        errors, covered = scan(root)
        if needle is None:
            if errors:
                failures.append(f"{name}: clean driver rejected: {errors}")
            if covered != expected_covered:
                failures.append(f"{name}: covered {covered}, expected {expected_covered}")
        elif not any(needle in error for error in errors):
            failures.append(f"{name}: missing {needle!r}; got {errors}")

    with tempfile.TemporaryDirectory(prefix="driver-contract-self-") as tmp:
        root = Path(tmp)
        _fixture(root)
        expect("clean", root, None, 1)
    with tempfile.TemporaryDirectory(prefix="driver-contract-self-") as tmp:
        root = Path(tmp)
        _fixture(root, test=False)
        expect("missing unit test", root, "missing host unit test")
    with tempfile.TemporaryDirectory(prefix="driver-contract-self-") as tmp:
        root = Path(tmp)
        _fixture(root, global_state=True)
        expect("global state", root, "mutable global")
    with tempfile.TemporaryDirectory(prefix="driver-contract-self-") as tmp:
        root = Path(tmp)
        _fixture(root, ifdef_soc=True)
        expect("#ifdef SoC", root, "conditional directive")
    with tempfile.TemporaryDirectory(prefix="driver-contract-self-") as tmp:
        root = Path(tmp)
        _fixture(root, cmake_registered=False)
        expect("unregistered test", root, "not registered in tests/CMakeLists.txt")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"driver contract self-check: {failure}", file=sys.stderr)
        return 1
    print("driver contract self-check ok: clean pass, missing test, "
          "unregistered CMake test, global state and #ifdef SoC fixtures all behave")
    errors, covered = scan(args.root.resolve())
    total = len(_driver_dirs(args.root.resolve()))
    for error in errors:
        print(error, file=sys.stderr)
    if errors or covered != total:
        return 1
    print(f"driver contracts ok ({covered}/{total} drivers with host unit "
          "tests, opaque storage, bus+async step and zero globals/ifdefs)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
