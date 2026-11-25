#!/usr/bin/env python3
"""Guard the domain layer against COSEM/DLMS/target leakage."""

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DOMAIN = ROOT / "domain"
BASELINE = ROOT / "tools" / "domain_purity_baseline.txt"

BANNED = [
    r"\bnd_obis_t\b",
    r"\bND_OBIS_",
    r"\bclass_id\b",
    r"\battribute_id\b",
    r"\bnd_axdr",
    r'"components/protocol/dlms',
    r'"targets/',
]

COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)

PURITY = {
    "oad": re.compile(r"\bOAD\b"),
    "report_flag": re.compile(r"report_flag"),
    "report_mode": re.compile(r"report_mode"),
    "3320": re.compile(r"3320"),
    "3011": re.compile(r"3011"),
    "2015": re.compile(r"2015"),
    "esam": re.compile(r"esam", re.IGNORECASE),
    "lcd": re.compile(r"\blcd\b", re.IGNORECASE),
    "backlight": re.compile(r"backlight", re.IGNORECASE),
    "page_id": re.compile(r"page_id"),
    "key_pressed": re.compile(r"key_pressed"),
    "full_display": re.compile(r"full_display"),
    "0x5a": re.compile(r"0x5a+", re.IGNORECASE),
    "0xaa": re.compile(r"0xaa+", re.IGNORECASE),
    "0xffff": re.compile(r"0xffff+", re.IGNORECASE),
    "retry": re.compile(r"retry", re.IGNORECASE),
    "time_format": re.compile(r"time_format"),
    "push": re.compile(r"\bpush\b", re.IGNORECASE),
    "record_capture": re.compile(r"record_capture"),
    "sector": re.compile(r"\bsectors?\b", re.IGNORECASE),
    "mbus": re.compile(r"\bm_?bus\b", re.IGNORECASE),
    "topic": re.compile(r"\btopics?\b", re.IGNORECASE),
}


def strip_comments(text: str) -> str:
    return COMMENTS.sub(lambda match: "\n" * match.group(0).count("\n"), text)


def banned_errors(root: Path = ROOT) -> list[str]:
    violations = []
    for path in sorted((root / "domain").rglob("*.h")):
        text = path.read_text(encoding="utf-8", errors="replace")
        for pattern in BANNED:
            for match in re.finditer(pattern, text):
                line = text.count("\n", 0, match.start()) + 1
                violations.append(f"{path.relative_to(root)}:{line}: {pattern}")
    return violations


def scan(root: Path = ROOT) -> dict[str, set[str]]:
    found: dict[str, set[str]] = {}
    for path in sorted((root / "domain").rglob("*")):
        if path.suffix not in (".h", ".c"):
            continue
        text = strip_comments(path.read_text(encoding="utf-8", errors="replace"))
        rel = path.relative_to(root).as_posix()
        for word, pattern in PURITY.items():
            if pattern.search(text):
                found.setdefault(rel, set()).add(word)
    return found


def parse(lines: list[str]) -> dict[str, set[str]]:
    baseline: dict[str, set[str]] = {}
    for line in lines:
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        path, word = line.rsplit(None, 1)
        baseline.setdefault(path, set()).add(word)
    return baseline


def load(path: Path = BASELINE) -> dict[str, set[str]]:
    return parse(path.read_text(encoding="utf-8").splitlines())


def render(current: dict[str, set[str]]) -> str:
    lines = ["# path word"]
    for path in sorted(current):
        for word in sorted(current[path]):
            lines.append(f"{path} {word}")
    return "\n".join(lines) + "\n"


def summary(current: dict[str, set[str]]) -> str:
    total = sum(len(found) for found in current.values())
    return f"{total} entries in {len(current)} files"


def diff(baseline: dict[str, set[str]],
         current: dict[str, set[str]]) -> list[str]:
    failures = []
    for path in sorted(current):
        for word in sorted(current[path] - baseline.get(path, set())):
            failures.append(f"{path}: new domain purity hit {word!r}; move the "
                            "protocol/UI concern out of domain, or --update if "
                            "it belongs there")
    for path in sorted(baseline):
        for word in sorted(baseline[path] - current.get(path, set())):
            failures.append(f"{path}: baseline entry {word!r} has no hit; "
                            "run --update")
    return failures


def tree_check() -> bool:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        (root / "domain" / "demo").mkdir(parents=True)
        clean = root / "domain" / "demo" / "clean.h"
        clean.write_text(
            "/* 0xFFFF in a comment and OAD in a comment are not hits */\n"
            "int nd_clean(int value);\n", encoding="utf-8")
        first = scan(root)
        if first:
            print(f"domain purity self-check failed: clean domain reported {first}")
            return False
        baseline_file = root / "baseline.txt"
        baseline_file.write_text(render(first), encoding="utf-8")
        if diff(load(baseline_file), first):
            print("domain purity self-check failed: empty baseline does not clear")
            return False
        hit = root / "domain" / "demo" / "leak.c"
        hit.write_text("int nd_report_flag_matches(int flag) { return flag; }\n",
                       encoding="utf-8")
        added = diff(load(baseline_file), scan(root))
        if not any("report_flag" in message for message in added):
            print(f"domain purity self-check failed: new hit reported {added}")
            return False
        baseline_file.write_text(render(scan(root)), encoding="utf-8")
        hit.write_text("int nd_clean_flag(int flag) { return flag; }\n",
                       encoding="utf-8")
        stale = diff(load(baseline_file), scan(root))
        if not any("no hit" in message for message in stale):
            print(f"domain purity self-check failed: stale entry reported {stale}")
            return False
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update", action="store_true")
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()

    if not tree_check():
        return 1

    current = scan(ROOT)
    if args.update:
        BASELINE.write_text(render(current), encoding="utf-8")

    errors = banned_errors(ROOT) + diff(load(BASELINE), current)
    if args.self_check and not errors:
        print("domain purity self-check ok (new hit and stale entry rejected)")
    print(f"domain purity: {summary(current)}")
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    print("domain contracts clean")
    return 0


if __name__ == "__main__":
    sys.exit(main())
