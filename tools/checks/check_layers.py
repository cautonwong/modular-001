#!/usr/bin/env python3
"""Fail the build when a layer imports the wrong way.

Rules live in docs/plans/w2-01b-layout.md and ARCHITECTURE.md. Code uses
repo-root-relative includes such as "domains/metering/metering.h", so the
First path segment is the plane.
primitive subtree that components may include; every other infra path is
forbidden to domains and components.
"""
import argparse
import os
import re
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LAYERS = ("domains", "components", "infra", "targets")
BANNED_DIRS = ("application", "domain", "products",
               "targets/stategrid_meter", "targets/idis_single")
ALLOWED = {
    "domains": {"domains"},
    "components": {"domains", "components"},
    "infra": {"infra"},
    "targets": {"domains", "components", "infra", "targets"},
}
SYSTEM_HEADERS = {"stdint.h", "stddef.h", "stdbool.h", "string.h"}
FORBIDDEN_ALLOC = re.compile(r"\b(malloc|calloc|realloc|free|strdup)\s*\(")
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
HARNESS_TARGET = "host"


def layer_of(rel_path):
    head = rel_path.split(os.sep, 1)[0]
    return head if head in LAYERS else None


def source_files(layer):
    for dirpath, _dirs, files in os.walk(os.path.join(ROOT, layer)):
        for name in files:
            if name.endswith((".c", ".h")):
                yield os.path.join(dirpath, name)


def banned(rel_posix):
    parts = rel_posix.split("/")
    for entry in BANNED_DIRS:
        wanted = entry.split("/")
        for index in range(len(parts) - len(wanted) + 1):
            if parts[index:index + len(wanted)] == wanted:
                return entry
    return None


def owner_of(rel_posix):
    """targets/<line>/<product>/... -> (line, product); host harness -> None."""
    parts = rel_posix.split("/")
    if len(parts) >= 3 and parts[0] == "targets":
        if parts[1] == HARNESS_TARGET:
            return None
        return parts[1], parts[2]
    return None


def check_file(path, rel_posix, layer):
    errors = []
    owner = owner_of(rel_posix)
    with open(path, encoding="utf-8", errors="replace") as handle:
        for number, line in enumerate(handle, 1):
            match = INCLUDE.match(line)
            if match:
                target = match.group(1)
                first = target.split("/", 1)[0]
                banned_entry = banned(rel_posix) or banned(target)
                if banned_entry is not None:
                    errors.append(
                        f"{rel_posix}:{number}: {banned_entry}/ is banned: "
                        f"{target}")
                elif first in LAYERS:
                    if first not in ALLOWED[layer]:
                        errors.append(
                            f"{rel_posix}:{number}: {layer} may not include "
                            f"{target}")
                if (layer == "targets" and owner is not None
                        and target.startswith("targets/")):
                    parts = target.split("/")
                    if len(parts) < 3 or (parts[1], parts[2]) != owner:
                        errors.append(
                            f"{rel_posix}:{number}: target {owner[1]} may not "
                            f"include {target}")
            if layer == "domains" and FORBIDDEN_ALLOC.search(line):
                errors.append(
                    f"{rel_posix}:{number}: domains may not allocate directly")
    return errors


def self_check():
    cases = (
        ("domains/common/x.h", True),
        ("components/services/foo.h", False),
        ("components/core/types/x.h", False),
        ("infra/soc/x.h", False),
        ("application/adapters/foo.h", False),
        ("stdint.h", True),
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
            errors = check_file(path, "domains/case.c", "domains")
            if (not errors) != accepted:
                failures.append(
                    f"domain {target}: expected {'pass' if accepted else 'fail'}, "
                    f"got {errors or 'pass'}")
        component_cases = (
            ("domains/common/x.h", True),
            ("components/services/foo.h", True),
            ("components/core/fifo/fifo.h", True),
            ("infra/soc/v85xxp/x.h", False),
            ("targets/metering/a/app/x.h", False),
        )
        for target, accepted in component_cases:
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(f'#include "{target}"\n')
            errors = check_file(path, "components/protocol/case.c", "components")
            if (not errors) != accepted:
                failures.append(
                    f"component {target}: expected "
                    f"{'pass' if accepted else 'fail'}, got {errors or 'pass'}")
        infra_cases = (("infra/drivers/x.h", True),
                       ("domains/common/x.h", False),
                       ("components/core/types/x.h", False),
                       ("components/protocol/x.h", False),
                       ("targets/metering/a/x.h", False))
        for target, accepted in infra_cases:
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(f'#include "{target}"\n')
            errors = check_file(path, "infra/drivers/case.c", "infra")
            if (not errors) != accepted:
                failures.append(
                    f"infra {target}: expected "
                    f"{'pass' if accepted else 'fail'}, got {errors or 'pass'}")
        target_cases = (
            ("targets/metering/a/app/x.h", True, "targets/metering/a/app/case.c"),
            ("targets/metering/b/app/x.h", False, "targets/metering/a/app/case.c"),
            ("targets/host/x.h", True, "targets/host/case.c"),
        )
        for target, accepted, rel in target_cases:
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(f'#include "{target}"\n')
            errors = check_file(path, rel, "targets")
            if (not errors) != accepted:
                failures.append(
                    f"target {target}: expected "
                    f"{'pass' if accepted else 'fail'}, got {errors or 'pass'}")
    for failure in failures:
        print(f"check_layers self-check: {failure}")
    if failures:
        return False
    print("check_layers self-check ok: plane direction, the components/core "
          "allowance, banned old roots, infra->components and cross-product "
          "isolation all behave")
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
