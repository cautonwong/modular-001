#!/usr/bin/env python3
"""Fail the build when a layer imports the wrong way.

Rules live in docs/architecture.md. New code uses repo-root-relative includes
such as "domain/metering/metering.h", so the first path segment is the layer.
"""
import argparse
import os
import re
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LAYERS = ("domain", "infra", "targets")
BANNED_DIRS = ("application",)
ALLOWED = {
    "domain": {"domain"},
    "infra": {"domain", "infra"},
    "targets": {"domain", "infra", "targets"},
}
SYSTEM_HEADERS = {"stdint.h", "stddef.h", "stdbool.h", "string.h"}
FORBIDDEN_ALLOC = re.compile(r"\b(malloc|calloc|realloc|free|strdup)\s*\(")
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')

# docs/platform-layout.md §4: vendor sublayers see core and infra only, and a
# product target never includes another product target (the shared host harness
# may).
VENDOR_DIRS = ("infra/soc/", "infra/drivers/", "infra/boards/", "infra/rtos/",
               "infra/third_party/")
# docs/guides/foundation.md: core is the shared kernel domain may use. Other
# components paths stay governed by check:components FORBIDDEN.domain.
CORE_DIR = "components/core/"
UPPER_LAYERS = ("domain", "components", "targets")
HARNESS_TARGET = "host"

# Not yet split into bounded contexts. Remove entries as each module migrates.
STAGING = ()


def layer_of(rel_path):
    head = rel_path.split(os.sep, 1)[0]
    return head if head in LAYERS else None


def source_files(layer):
    for dirpath, _dirs, files in os.walk(os.path.join(ROOT, layer)):
        rel_dir = os.path.relpath(dirpath, ROOT)
        if any(rel_dir == stage or rel_dir.startswith(stage + os.sep) for stage in STAGING):
            continue
        for name in files:
            if name.endswith((".c", ".h")):
                yield os.path.join(dirpath, name)


def check_file(path, rel_posix, layer):
    errors = []
    owner = rel_posix.split("/", 2)[1] if rel_posix.startswith("targets/") else None
    with open(path, encoding="utf-8", errors="replace") as handle:
        for number, line in enumerate(handle, 1):
            match = INCLUDE.match(line)
            if match:
                target = match.group(1)
                first = target.split("/", 1)[0]
                if (first in BANNED_DIRS
                        or any("/" + banned + "/" in target
                               for banned in BANNED_DIRS)):
                    errors.append(
                        f"{rel_posix}:{number}: application/ is banned: {target}"
                    )
                elif first in LAYERS:
                    if first not in ALLOWED[layer]:
                        errors.append(
                            f"{rel_posix}:{number}: {layer} may not include {target}"
                        )
                elif layer == "domain":
                    if (target not in SYSTEM_HEADERS
                            and not target.startswith(CORE_DIR)):
                        errors.append(
                            f"{rel_posix}:{number}: domain may not include {target}"
                        )
                if (rel_posix.startswith(VENDOR_DIRS)
                        and first in UPPER_LAYERS
                        and not target.startswith(CORE_DIR)):
                    errors.append(
                        f"{rel_posix}:{number}: vendor layer may not include {target}"
                    )
                if (layer == "targets" and owner != HARNESS_TARGET
                        and first == "targets"
                        and target.split("/", 2)[1] != owner):
                    errors.append(
                        f"{rel_posix}:{number}: {owner} may not include {target}"
                    )
            if layer == "domain" and FORBIDDEN_ALLOC.search(line):
                errors.append(
                    f"{rel_posix}:{number}: domain may not allocate directly"
                )
    return errors


def self_check():
    cases = (
        ("components/core/bus/nd_bus.h", True),
        ("components/services/foo.h", False),
        ("stdint.h", True),
        ("application/adapters/foo.h", False),
    )
    failures = []
    with tempfile.TemporaryDirectory() as temporary:
        path = os.path.join(temporary, "case.c")
        for target, accepted in cases:
            if target in SYSTEM_HEADERS:
                text = f"#include <{target}>\n"
            else:
                text = f'#include "{target}"\n'
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(text)
            errors = check_file(path, "domain/case.c", "domain")
            if (not errors) != accepted:
                failures.append(
                    f"{target}: expected {'pass' if accepted else 'fail'}, "
                    f"got {errors or 'pass'}")
    for failure in failures:
        print(f"check_layers self-check: {failure}")
    if failures:
        return False
    print("check_layers self-check ok: core and system headers pass; "
          "services and the banned application layer fail")
    return True


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-check", action="store_true")
    parser.parse_args()
    if not self_check():
        return 1
    errors = []
    for layer in LAYERS:
        for path in source_files(layer):
            rel_posix = os.path.relpath(path, ROOT).replace(os.sep, "/")
            errors.extend(check_file(path, rel_posix, layer))
    for error in errors:
        print(error)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
