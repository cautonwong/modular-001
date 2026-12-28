#!/usr/bin/env python3
"""C51: async drivers keep one step state machine and bounded sync wrappers."""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import c_loop_guard

ENUM = re.compile(r"(?:typedef\s+)?enum\s*(?:\w+)?\s*\{([^}]*)\}", re.S)


def analyze(root: Path) -> tuple[list[str], int]:
    errors = []
    checked = 0
    base = Path(root) / "infra" / "drivers"
    if not base.is_dir():
        return errors, checked
    for path in sorted(base.glob("*/*/*.c")):
        text = path.read_text(encoding="utf-8", errors="replace")
        functions = c_loop_guard.functions(text)
        names = {name for name, _body, _line in functions}
        has_start = any(name.endswith("_start") for name in names)
        has_step = any(name.endswith("_step") for name in names)
        if not (has_start and has_step):
            continue
        checked += 1
        rel = path.relative_to(root).as_posix()
        enums = [body for body in ENUM.findall(text)
                 if len([item for item in body.split(",") if item.strip()]) >= 2]
        if len(enums) > 1:
            errors.append(f"{rel}: parallel state-machine enums ({len(enums)}) "
                          "for one *_step driver; keep a single kernel")
        loop_by_func: dict[str, list] = {}
        for loop in c_loop_guard.find_loops(text):
            loop_by_func.setdefault(loop.function, []).append(loop)
        for name, body, _line in functions:
            if name.endswith(("_step", "_start", "_init")):
                continue
            calls_step = re.search(r"\b\w+_step\s*\(", body) is not None
            if not calls_step:
                continue
            own_loops = loop_by_func.get(name, [])
            for loop in own_loops:
                if not c_loop_guard.loop_is_bounded(loop):
                    errors.append(f"{rel}:{loop.line}: sync wrapper {name} has "
                                  f"unbounded {loop.kind} loop")
            # A wrapper that calls a helper which itself loops unboundedly is
            # still a second synchronous wait path; check called helper names
            # against loop functions in this driver.
            called = set(re.findall(r"\b([A-Za-z_]\w*)\s*\(", body))
            for helper in called:
                if helper == name:
                    continue
                for loop in loop_by_func.get(helper, []):
                    if not c_loop_guard.loop_is_bounded(loop):
                        errors.append(f"{rel}:{loop.line}: sync wrapper {name} "
                                      f"reaches unbounded loop in {helper}")
    return errors, checked


def self_check() -> list[str]:
    failures = []
    with tempfile.TemporaryDirectory(prefix="sync-wrapper-self-") as tmp:
        root = Path(tmp)
        driver = root / "infra/drivers/demo/chip/chip.c"
        driver.parent.mkdir(parents=True)
        good = """enum { DEMO_IDLE = 0, DEMO_DONE };
int demo_start(void) { return 0; }
int demo_step(void) { return 1; }
int demo_write(void) {
    for (uint32_t i = 0u; i < 4u; i++) { (void)demo_step(); }
    return 0;
}
"""
        driver.write_text(good, encoding="utf-8")
        errors, checked = analyze(root)
        if errors or checked != 1:
            failures.append(f"valid wrapper rejected: {errors} checked={checked}")
        parallel = good.replace("enum { DEMO_IDLE = 0, DEMO_DONE };",
                                "enum { DEMO_IDLE = 0, DEMO_DONE };\n"
                                "enum { DEMO2_A = 0, DEMO2_B = 1 };")
        driver.write_text(parallel, encoding="utf-8")
        if not any("parallel state-machine" in e for e in analyze(root)[0]):
            failures.append("parallel state-machine enum accepted")
        unbounded = good.replace(
            "for (uint32_t i = 0u; i < 4u; i++) { (void)demo_step(); }",
            "while (flag) { (void)demo_step(); }")
        driver.write_text(unbounded, encoding="utf-8")
        if not any("unbounded" in e for e in analyze(root)[0]):
            failures.append("unbounded sync wrapper accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"sync-wrapper self-check: {failure}", file=sys.stderr)
        return 1
    print("sync-wrapper self-check ok: single-step bounded wrapper passes; "
          "parallel enums and unbounded wrapper reject")
    errors, checked = analyze(args.root.resolve())
    for error in errors:
        print(f"sync-wrapper: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"sync wrapper ok ({checked} async drivers, single state machine, "
          "bounded sync wrappers)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
