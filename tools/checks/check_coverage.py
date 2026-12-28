#!/usr/bin/env python3
"""Line/branch coverage measurement gate using real gcc --coverage + gcov.

With no --dir, every invocation runs an embedded compile+run self-check
(high coverage passes >=80%, low coverage rejects below 50%). If gcov is
missing the gate fails loudly, never silently green.
"""
from __future__ import annotations

import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LINE_RE = re.compile(r"^\s*([^:]+):\s*(\d+):(.*)$")
BRANCH_RE = re.compile(r"^\s*branch\s+\d+\s+(.*)$")
DEFAULT_MIN_LINE = 70.0


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _parse_gcov_text(text: str) -> tuple[int, int, int, int]:
    executable = covered = branches = taken = 0
    for line in text.splitlines():
        match = LINE_RE.match(line)
        if match:
            count = match.group(1).strip()
            if count == "-":
                continue
            executable += 1
            if re.match(r"^\d+", count):
                covered += 1
            continue
        bmatch = BRANCH_RE.match(line)
        if bmatch:
            rest = bmatch.group(1)
            branches += 1
            taken_match = re.search(r"taken\s+(\d+)", rest)
            if taken_match and int(taken_match.group(1)) > 0:
                taken += 1
    return executable, covered, branches, taken


def measure_gcda(gcda: Path) -> tuple[int, int, int, int]:
    gcov = shutil.which("gcov")
    if gcov is None:
        raise RuntimeError("gcov not found on PATH")
    with tempfile.TemporaryDirectory(prefix="gcov-parse-") as tmp:
        cwd = Path(tmp)
        result = subprocess.run(
            [gcov, "-b", "-c", str(gcda)], cwd=cwd,
            capture_output=True, text=True)
        if result.returncode != 0:
            raise RuntimeError(f"gcov failed for {gcda}: {result.stderr.strip()}")
        executable = covered = branches = taken = 0
        gcov_files = list(cwd.glob("*.gcov"))
        if not gcov_files:
            raise RuntimeError(f"gcov produced no .gcov file for {gcda}")
        for path in gcov_files:
            e, c, b, t = _parse_gcov_text(
                path.read_text(encoding="utf-8", errors="replace"))
            executable += e
            covered += c
            branches += b
            taken += t
        return executable, covered, branches, taken


def compile_and_measure(source_text: str, run_args: list[str] | None = None
                        ) -> tuple[int, int, int, int]:
    cc = shutil.which("gcc") or shutil.which("cc")
    if cc is None:
        raise RuntimeError("gcc/cc not found on PATH")
    if shutil.which("gcov") is None:
        raise RuntimeError("gcov not found on PATH")
    with tempfile.TemporaryDirectory(prefix="coverage-self-") as tmp:
        root = Path(tmp)
        source = root / "sample.c"
        binary = root / "sample"
        source.write_text(source_text, encoding="utf-8")
        build = subprocess.run(
            [cc, "--coverage", "-O0", str(source), "-o", str(binary)],
            cwd=root, capture_output=True, text=True)
        if build.returncode != 0:
            raise RuntimeError(f"gcc --coverage failed: {build.stderr.strip()}")
        run = subprocess.run([str(binary), *(run_args or [])], cwd=root,
                             capture_output=True, text=True)
        if run.returncode != 0:
            raise RuntimeError(f"coverage sample failed rc={run.returncode}")
        gcda = root / "sample.gcda"
        if not gcda.is_file():
            candidates = list(root.glob("*.gcda"))
            if not candidates:
                raise RuntimeError("gcc --coverage produced no .gcda")
            gcda = candidates[0]
        return measure_gcda(gcda)


def summarize(executable: int, covered: int, branches: int, taken: int,
              min_line: float) -> dict:
    line_percent = (100.0 * covered / executable) if executable else 0.0
    branch_percent = (100.0 * taken / branches) if branches else 0.0
    return {
        "lines_total": executable,
        "lines_covered": covered,
        "line_percent": round(line_percent, 2),
        "branches_total": branches,
        "branches_covered": taken,
        "branch_percent": round(branch_percent, 2),
        "min_line": min_line,
        "passed": line_percent >= min_line,
    }


def self_check() -> list[str]:
    failures: list[str] = []
    if shutil.which("gcov") is None:
        return ["gcov not found on PATH (coverage gate cannot verify)"]
    high_source = """int main(void)
{
    int sum = 0;
    for (int i = 0; i < 4; i++) {
        sum += i;
    }
    if (sum > 0) {
        sum += 1;
    }
    return sum == 0;
}
"""
    low_source = """int main(int argc, char **argv)
{
    int value = 0;
    (void)argv;
    if (argc > 1) {
        value += 1;
        value += 2;
        value += 3;
        value += 4;
        value += 5;
        value += 6;
        value += 7;
        value += 8;
        value += 9;
        value += 10;
    }
    return value == 0 ? 0 : 1;
}
"""
    try:
        high = summarize(*compile_and_measure(high_source), 80.0)
        low = summarize(*compile_and_measure(low_source), 50.0)
    except RuntimeError as error:
        return [f"measurement failed: {error}"]
    if not high["passed"] or high["line_percent"] < 80.0:
        failures.append(f"high coverage fixture did not pass >=80%: {high}")
    if low["passed"] or low["line_percent"] >= 50.0:
        failures.append(f"low coverage fixture did not fall below 50%: {low}")
    return failures


def measure_directory(directory: Path, min_line: float) -> dict:
    if shutil.which("gcov") is None:
        raise RuntimeError("gcov not found on PATH")
    gcda_files = sorted(directory.rglob("*.gcda"))
    if not gcda_files:
        raise RuntimeError(f"no .gcda files found under {directory}")
    executable = covered = branches = taken = 0
    for gcda in gcda_files:
        e, c, b, t = measure_gcda(gcda)
        executable += e
        covered += c
        branches += b
        taken += t
    summary = summarize(executable, covered, branches, taken, min_line)
    summary["gcda_files"] = len(gcda_files)
    return summary


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dir", type=Path)
    parser.add_argument("--build-coverage", action="store_true")
    parser.add_argument("--min-line", type=float, default=DEFAULT_MIN_LINE)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"coverage self-check: {failure}", file=sys.stderr)
        return 1
    print("coverage self-check ok: real gcc --coverage + gcov; >=80% passes "
          "and low sample <50% is rejected")
    directory = args.dir
    if args.build_coverage and directory is None:
        base = args.root.resolve() / "build"
        directory = base / "coverage" if (base / "coverage").is_dir() else base
    if directory is None:
        return 0
    try:
        summary = measure_directory(directory.resolve(), args.min_line)
    except RuntimeError as error:
        print(f"coverage: {error}", file=sys.stderr)
        return 1
    print(json.dumps(summary, indent=2, sort_keys=True))
    if not summary["passed"]:
        print(f"coverage: line {summary['line_percent']}% below minimum "
              f"{args.min_line}%", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
