#!/usr/bin/env python3
"""Build a deterministic release bundle.

Every entry is added in sorted order with a fixed mtime (`SOURCE_DATE_EPOCH` or
`--epoch`), uid/gid 0 and empty owner names, so two checkouts at the same commit
produce the same bytes on any machine. The gzip header mtime is pinned as well.

The bundle carries `tools/hx_release.txt`: it names the eureka commit, the Rust
toolchain version and the `hx` binary SHA-256, which is the audit trail for the
schema compiler used to generate the checked-in headers.
"""
from __future__ import annotations

import argparse
import gzip
import hashlib
import io
import os
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_PATHS = ("AGENTS.md", "ARCHITECTURE.md", "ENDSTATE.md", "ci.sh",
                 "cmake", "components", "domains", "docs", "infra", "modules",
                 "targets", "tests", "tools", "formal", ".local",
                 "status.json", "README.md")


def git_files(root: Path) -> list[str]:
    out = subprocess.check_output(["git", "-C", str(root), "ls-files", "-z"])
    return sorted(entry for entry in out.decode().split("\0") if entry)


def git_modes(root: Path) -> dict[str, int]:
    """Modes come from the index, not the filesystem: a 9p mount reports 0777."""
    out = subprocess.check_output(["git", "-C", str(root), "ls-files", "-s", "-z"])
    modes: dict[str, int] = {}
    for entry in out.decode().split("\0"):
        if not entry:
            continue
        meta, _, path = entry.partition("\t")
        mode = meta.split()[0]
        modes[path] = 0o755 if mode == "100755" else 0o644
    return modes


def normalize(info: tarfile.TarInfo, epoch: int) -> tarfile.TarInfo:
    info.uid = 0
    info.gid = 0
    info.uname = ""
    info.gname = ""
    info.mtime = epoch
    info.mode = 0o755 if info.isdir() or info.mode & 0o111 else 0o644
    return info


def build(root: Path, files: list[str], epoch: int,
          modes: dict[str, int]) -> bytes:
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w", format=tarfile.PAX_FORMAT) as tar:
        seen_dirs: set[str] = set()
        for relative in sorted(files):
            source = root / relative
            if not source.exists():
                continue
            parents = Path(relative).parents
            for parent in sorted(parents, key=lambda p: len(p.parts)):
                name = parent.as_posix()
                if name in (".", "") or name in seen_dirs:
                    continue
                seen_dirs.add(name)
                info = tarfile.TarInfo(name)
                info.type = tarfile.DIRTYPE
                info.mode = 0o755
                info.mtime = 0
                tar.addfile(normalize(info, epoch))
            info = tar.gettarinfo(str(source), arcname=relative)
            info.mode = modes.get(relative, 0o644)
            info.mtime = epoch
            info.uid = 0
            info.gid = 0
            info.uname = ""
            info.gname = ""
            with open(source, "rb") as handle:
                tar.addfile(normalize(info, epoch), handle)
    compressed = io.BytesIO()
    with gzip.GzipFile(fileobj=compressed, mode="wb", mtime=epoch, compresslevel=9) as gz:
        gz.write(raw.getvalue())
    return compressed.getvalue()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--epoch", type=int,
                        default=int(os.environ.get("SOURCE_DATE_EPOCH", "0")))
    parser.add_argument("--include", action="append", default=[],
                        help="tracked path prefix to include; repeatable")
    parser.add_argument("--list", action="store_true")
    args = parser.parse_args()

    tracked = git_files(args.root)
    prefixes = args.include or list(DEFAULT_PATHS)
    files = [path for path in tracked
             if any(path == prefix or path.startswith(prefix.rstrip("/") + "/")
                    for prefix in prefixes)]
    if not files:
        print("release bundle: no tracked files matched", file=sys.stderr)
        return 1
    if args.list:
        print("\n".join(files))
        return 0
    payload = build(args.root, files, args.epoch, git_modes(args.root))
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_bytes(payload)
    else:
        sys.stdout.buffer.write(payload)
    digest = hashlib.sha256(payload).hexdigest()
    print(f"release bundle: {len(files)} files, {len(payload)} bytes, "
          f"sha256={digest}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
