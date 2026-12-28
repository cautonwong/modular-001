#!/usr/bin/env python3
"""Ratchet duplicate same-name board/*.c sources shared by one SoC.

Targets that declare the same `platform.soc` in product.toml must not grow new
same-name `board/*.c` files. Existing duplicates are frozen in
`tools/checks/board_duplicate_sources_baseline.json` and may only ratchet down
via `--ratchet-down` (a raise is always rejected). Every invocation runs an
embedded positive/negative self-check before scanning the real repository.
"""
from __future__ import annotations

import argparse
import json
import sys
import tempfile
from collections import Counter, defaultdict
from pathlib import Path

try:
    import tomllib
except ModuleNotFoundError:  # Python 3.10
    import tomli as tomllib

ROOT = Path(__file__).resolve().parents[2]
BASELINE = Path(__file__).resolve().parent / "board_duplicate_sources_baseline.json"
SCHEMA = "board-duplicate-sources-v1"
GUIDANCE = ("将 SoC 外设 LL 上收 infra/soc/<vendor>/<soc>/ 或改用 board 数据表")


def discover_products(root: Path) -> tuple[dict[str, dict], list[str]]:
    products: dict[str, dict] = {}
    errors: list[str] = []
    for manifest in sorted(root.glob("targets/*/*/product.toml")):
        relative = manifest.relative_to(root).as_posix()
        try:
            with open(manifest, "rb") as handle:
                data = tomllib.load(handle)
        except Exception as error:  # noqa: BLE001 - report parse failure
            errors.append(f"{relative}: cannot parse product.toml: {error}")
            continue
        platform = data.get("platform")
        soc = platform.get("soc") if isinstance(platform, dict) else None
        if not isinstance(soc, str) or not soc:
            errors.append(f"{relative}: missing platform.soc")
            continue
        board_dir = manifest.parent / "board"
        files = sorted(path.name for path in board_dir.glob("*.c")) if board_dir.is_dir() else []
        products[relative] = {"soc": soc, "board": set(files)}
    return products, errors


def duplicate_map(root: Path) -> tuple[dict[str, list[str]], list[str]]:
    products, errors = discover_products(root)
    by_soc: dict[str, list[tuple[str, set[str]]]] = defaultdict(list)
    for relative, info in products.items():
        by_soc[info["soc"]].append((relative, info["board"]))
    duplicates: dict[str, list[str]] = {}
    for soc in sorted(by_soc):
        entries = by_soc[soc]
        if len(entries) < 2:
            continue
        counts: Counter[str] = Counter()
        for _, files in entries:
            counts.update(files)
        common = sorted(name for name, count in counts.items() if count >= 2)
        if common:
            duplicates[soc] = common
    return duplicates, errors


def load_baseline(path: Path) -> tuple[dict, list[str]]:
    if not path.is_file():
        return {"schema": SCHEMA, "socs": {}}, [f"baseline missing: {path}"]
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        return {"schema": SCHEMA, "socs": {}}, [f"{path}: invalid JSON: {error}"]
    if data.get("schema") != SCHEMA or not isinstance(data.get("socs"), dict):
        return {"schema": SCHEMA, "socs": {}}, [
            f"{path}: expected schema {SCHEMA!r} with a socs object"]
    return data, []


def evaluate(root: Path, baseline: dict) -> tuple[list[str], list[str], dict[str, list[str]]]:
    duplicates, errors = duplicate_map(root)
    allowed_map = baseline.get("socs", {})
    for soc, names in duplicates.items():
        allowed = set(allowed_map.get(soc, []))
        for name in names:
            if name not in allowed:
                errors.append(
                    f"soc {soc}: new duplicate board/*.c {name} across targets; "
                    f"{GUIDANCE}")
    reductions: list[str] = []
    for soc in sorted(allowed_map):
        allowed = set(allowed_map.get(soc, []))
        current = set(duplicates.get(soc, []))
        removed = sorted(allowed - current)
        if removed:
            reductions.append(
                f"soc {soc}: duplicate board/*.c reduced ({', '.join(removed)}); "
                "run --ratchet-down to tighten the baseline")
    return errors, reductions, duplicates


def ratchet_down(root: Path, baseline_path: Path, quiet: bool = False) -> list[str]:
    duplicates, errors = duplicate_map(root)
    baseline, baseline_errors = load_baseline(baseline_path)
    if baseline_errors:
        return baseline_errors
    allowed_map = baseline.get("socs", {})
    for soc, names in duplicates.items():
        added = sorted(set(names) - set(allowed_map.get(soc, [])))
        if added:
            return [
                f"soc {soc}: --ratchet-down may not raise the baseline; "
                f"new duplicate board/*.c: {', '.join(added)}; {GUIDANCE}"]
    payload = {"schema": SCHEMA, "socs": {soc: names for soc, names in sorted(duplicates.items()) if names}}
    baseline_path.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n",
                             encoding="utf-8")
    if not quiet:
        print(f"board duplicate baseline tightened: {baseline_path} "
              f"({sum(len(v) for v in payload['socs'].values())} locked files)")
    return errors


def _write_product(root: Path, line: str, product: str, soc: str,
                   board_files: list[str]) -> None:
    directory = root / "targets" / line / product
    board = directory / "board"
    board.mkdir(parents=True, exist_ok=True)
    for old in board.glob("*.c"):
        old.unlink()
    for name in board_files:
        (board / name).write_text("/* fixture */\n", encoding="utf-8")
    (directory / "product.toml").write_text(
        f'name = "{line}_{product}"\nversion = "0.1.0"\nline = "{line}"\n'
        f'target = "{product}"\n[platform]\nsoc = "{soc}"\n'
        'runtimes = ["baremetal"]\n[selection]\ncomponents = ["x"]\n'
        '[budgets.img]\nrom_bytes = 1\nram_bytes = 1\nstack_bytes = 1\n'
        'wcet_us = 1\n', encoding="utf-8")


def self_check() -> list[str]:
    failures: list[str] = []

    def expect(condition: bool, message: str) -> None:
        if not condition:
            failures.append(message)

    with tempfile.TemporaryDirectory(prefix="board-duplicate-self-") as tmp:
        root = Path(tmp)
        soc = "v/c"
        _write_product(root, "line", "a", soc, ["dup.c", "only_a.c"])
        _write_product(root, "line", "b", soc, ["dup.c", "only_b.c"])
        baseline_path = root / "baseline.json"
        baseline_path.write_text(json.dumps(
            {"schema": SCHEMA, "socs": {soc: ["dup.c"]}}, indent=2) + "\n",
            encoding="utf-8")
        baseline, base_errors = load_baseline(baseline_path)
        expect(not base_errors, f"baseline fixture rejected: {base_errors}")
        errors, reductions, duplicates = evaluate(root, baseline)
        expect(not errors and not reductions and duplicates == {soc: ["dup.c"]},
               f"clean duplicate fixture failed: errors={errors} reductions={reductions} dup={duplicates}")

        # A new same-name board/*.c in the shared SoC must fail hard.
        _write_product(root, "line", "a", soc, ["dup.c", "only_a.c", "new_dup.c"])
        _write_product(root, "line", "b", soc, ["dup.c", "only_b.c", "new_dup.c"])
        errors, _, _ = evaluate(root, baseline)
        expect(any("new_dup.c" in error and "duplicate board/*.c" in error
                   and "infra/soc/" in error for error in errors),
               f"new duplicate was not rejected with guidance: {errors}")

        # Removing the existing duplicate passes and advertises ratchet-down.
        _write_product(root, "line", "a", soc, ["only_a.c"])
        _write_product(root, "line", "b", soc, ["only_b.c"])
        errors, reductions, duplicates = evaluate(root, baseline)
        expect(not errors, f"reduced duplicate tree failed: {errors}")
        expect(not duplicates, f"clean no-duplicate fixture failed: {duplicates}")
        expect(any("dup.c" in line for line in reductions),
               f"reduction hint missing: {reductions}")

        # ratchet-down lowers the baseline on a reduction.
        errors = ratchet_down(root, baseline_path, quiet=True)
        expect(not errors, f"ratchet-down failed on subset: {errors}")
        lowered = json.loads(baseline_path.read_text(encoding="utf-8"))
        expect(not lowered["socs"].get(soc), f"ratchet-down kept duplicate: {lowered}")

        # Restoring a duplicate is now a raise and must be rejected.
        _write_product(root, "line", "a", soc, ["dup.c", "only_a.c"])
        _write_product(root, "line", "b", soc, ["dup.c", "only_b.c"])
        errors, _, _ = evaluate(root, lowered)
        expect(any("dup.c" in error for error in errors),
               f"restored duplicate not rejected: {errors}")
        errors = ratchet_down(root, baseline_path, quiet=True)
        expect(any("may not raise" in error for error in errors),
               f"ratchet-down allowed a raise: {errors}")
        unchanged = json.loads(baseline_path.read_text(encoding="utf-8"))
        expect(not unchanged["socs"].get(soc),
               f"rejected ratchet-down modified baseline: {unchanged}")

    # Three targets on one SoC: new duplicate between A/B still caught even when
    # C has different board files; existing dup.c is not zeroed by intersection.
    with tempfile.TemporaryDirectory(prefix="board-duplicate-3-") as tmp:
        root = Path(tmp)
        soc = "v/c"
        _write_product(root, "line", "a", soc, ["dup.c", "new_dup.c"])
        _write_product(root, "line", "b", soc, ["dup.c", "new_dup.c"])
        _write_product(root, "line", "c", soc, ["only_c.c"])
        baseline = {"schema": SCHEMA, "socs": {soc: ["dup.c"]}}
        errors, reductions, duplicates = evaluate(root, baseline)
        expect(any("new_dup.c" in error for error in errors),
               f"3-target new duplicate not rejected: {errors}")
        expect(duplicates.get(soc) == ["dup.c", "new_dup.c"],
               f"3-target duplicates changed: {duplicates}")
        expect(not any("dup.c" in line for line in reductions),
               f"3-target misreported dup.c reduction: {reductions}")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ratchet-down", action="store_true")
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--baseline", type=Path)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"board duplicate self-check: {failure}", file=sys.stderr)
        return 1
    print("board duplicate self-check ok: clean pass, new duplicate rejected, "
          "reduction advertised and ratchet-down lowering/no-raise enforced")
    root = args.root.resolve()
    baseline_path = args.baseline or (root / "tools/checks/board_duplicate_sources_baseline.json")
    if args.ratchet_down:
        errors = ratchet_down(root, baseline_path)
        for error in errors:
            print(error, file=sys.stderr)
        return 1 if errors else 0
    baseline, baseline_errors = load_baseline(baseline_path)
    if baseline_errors:
        for error in baseline_errors:
            print(error, file=sys.stderr)
        return 1
    errors, reductions, duplicates = evaluate(root, baseline)
    for reduction in reductions:
        print(reduction)
    for error in errors:
        print(error, file=sys.stderr)
    if errors:
        return 1
    v8500 = len(duplicates.get("v85xxp/v8500", []))
    total = sum(len(names) for names in duplicates.values())
    print(f"board duplicate sources ok: V8500 locks {v8500} duplicate board/*.c "
          f"files; {len(duplicates)} shared soc(s), {total} total locked")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
