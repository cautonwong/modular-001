#!/usr/bin/env python3
"""Generate and verify a per-product pre-certification evidence pack."""
from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(TOOLS / "lib"))
sys.path.insert(0, str(TOOLS / "checks"))
sys.path.insert(0, str(TOOLS / "generators"))
import check_welmec_ln
import gen_sbom
import product_manifest

MANIFEST = "MANIFEST.sha256"
DOC_COPIES = (
    "docs/PROVED-NOT-PROVED.md",
    "docs/risk-register.md",
    "docs/ARCHITECTURE-SPEC-v1.1.md",
)
ROOT_COPIES = ("status.json",)


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _git_head(root: Path) -> str:
    result = subprocess.run(["git", "-C", str(root), "rev-parse", "HEAD"],
                            capture_output=True, text=True)
    return result.stdout.strip() if result.returncode == 0 else "unknown"


def _config_explain(root: Path, product: str) -> dict:
    nd_py = root / "tools" / "nd.py"
    if nd_py.is_file():
        result = subprocess.run(
            [sys.executable, str(nd_py), "config", "explain",
             product, "--json", "--root", str(root)],
            cwd=root, capture_output=True, text=True)
        if result.returncode != 0:
            raise RuntimeError(f"nd config explain failed: {result.stderr.strip()}")
        try:
            return json.loads(result.stdout)
        except json.JSONDecodeError as error:
            raise RuntimeError(
                f"nd config explain returned invalid JSON: {error}") from error
    import config_solver
    return config_solver.explain(root, product)


def _manifest_entries(out_dir: Path) -> list[tuple[str, str]]:
    entries = []
    for path in sorted(item for item in out_dir.rglob("*") if item.is_file()):
        relative = path.relative_to(out_dir).as_posix()
        if relative == MANIFEST:
            continue
        entries.append((relative, _sha256(path)))
    return entries


def generate_pack(root: Path, product: str, out_dir: Path) -> Path:
    root = Path(root).resolve()
    out_dir = Path(out_dir).resolve()
    if out_dir.exists() and any(out_dir.iterdir()):
        raise RuntimeError(f"out-dir must be empty: {out_dir}")
    out_dir.mkdir(parents=True, exist_ok=True)
    product_file = product_manifest.find_product(product, root)
    data = product_manifest.load_product(product_file)
    target = f"{data['line']}/{data['target']}"
    explain = _config_explain(root, target)
    sbom, sbom_text, _ = gen_sbom.generate_outputs(root)
    welmec = check_welmec_ln.hash_report(root, target)
    if welmec.get("errors"):
        raise RuntimeError(
            f"WELMEC L/N check failed for {target}: "
            + "; ".join(welmec["errors"]))
    head = _git_head(root)

    shutil.copyfile(product_file, out_dir / "product.toml")
    _write(out_dir / "config_explain.json",
           json.dumps(explain, indent=2, sort_keys=True) + "\n")
    _write(out_dir / "sbom.cdx.json", sbom_text)
    _write(out_dir / "welmec_ln.json",
           json.dumps(welmec, indent=2, sort_keys=True) + "\n")
    _write(out_dir / "git_head.txt", head + "\n")
    for relative in DOC_COPIES:
        source = root / relative
        if not source.is_file():
            raise RuntimeError(f"required document missing: {relative}")
        destination = out_dir / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, destination)
    for relative in ROOT_COPIES:
        source = root / relative
        if not source.is_file():
            raise RuntimeError(f"required document missing: {relative}")
        shutil.copyfile(source, out_dir / relative)

    safety = data.get("safety", {})
    unverified = sum(1 for item in sbom.get("components", [])
                     if any(lic.get("license", {}).get("name") ==
                            gen_sbom.UNVERIFIED
                            for lic in item.get("licenses", [])))
    summary = [
        "# Evidence Pack Summary\n\n",
        f"- Product: `{target}`\n",
        f"- Git commit: `{head}`\n",
        f"- Schema version: {explain.get('schema_version')}\n",
        f"- Safety tier / market: "
        f"{safety.get('tier', 'L0')} / {safety.get('market', 'global')}\n",
        f"- Solved closure components: {len(explain.get('solved_closure', []))}\n",
        f"- SBOM components: {len(sbom.get('components', []))} "
        f"(UNVERIFIED-LICENSE: {unverified})\n",
        f"- WELMEC L/N frozen SHA-256: `{welmec.get('sha256')}` "
        f"({len(welmec.get('files', []))} files)\n",
        f"- Manifest: `{MANIFEST}` lists every packaged file with SHA-256.\n\n",
        "Open items remain tracked in `docs/PROVED-NOT-PROVED.md` and "
        "`docs/risk-register.md`; G5 HIL pending items are not claimed as proved.\n",
    ]
    _write(out_dir / "SUMMARY.md", "".join(summary))
    entries = _manifest_entries(out_dir)
    _write(out_dir / MANIFEST,
           "".join(f"{digest}  {relative}\n" for relative, digest in entries))
    return out_dir / MANIFEST


def verify_pack(out_dir: Path) -> list[str]:
    out_dir = Path(out_dir).resolve()
    manifest = out_dir / MANIFEST
    if not manifest.is_file():
        return [f"{MANIFEST}: missing"]
    errors: list[str] = []
    listed: dict[str, str] = {}
    for number, line in enumerate(
            manifest.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
        parts = line.split("  ", 1)
        if len(parts) != 2 or len(parts[0]) != 64 or any(
                ch not in "0123456789abcdef" for ch in parts[0]):
            errors.append(f"{MANIFEST}:{number}: malformed entry")
            continue
        digest, relative = parts
        if relative.startswith("/") or ".." in Path(relative).parts:
            errors.append(f"{MANIFEST}:{number}: unsafe path {relative!r}")
            continue
        listed[relative] = digest
    actual = {relative for relative, _ in _manifest_entries(out_dir)}
    for relative in sorted(actual - set(listed)):
        errors.append(f"{relative}: file not listed in {MANIFEST}")
    for relative in sorted(set(listed) - actual):
        errors.append(f"{relative}: listed in {MANIFEST} but missing")
    for relative, digest in sorted(listed.items()):
        path = out_dir / relative
        if not path.is_file():
            continue
        if _sha256(path) != digest:
            errors.append(f"{relative}: SHA-256 mismatch")
    return errors


def self_check() -> list[str]:
    failures: list[str] = []
    product = "metering/idis_single"
    try:
        with tempfile.TemporaryDirectory(prefix="evidence-pack-self-") as tmp:
            out_dir = Path(tmp) / "pack"
            generate_pack(ROOT, product, out_dir)
            errors = verify_pack(out_dir)
            if errors:
                failures.append(f"generated pack failed verify: {errors}")
                return failures
            target = out_dir / "SUMMARY.md"
            target.write_text(target.read_text(encoding="utf-8") + "x",
                              encoding="utf-8")
            if not verify_pack(out_dir):
                failures.append("one-byte pack tamper was not detected")
            # Fail closed when welmec L/N reports an L -> N violation.
            bad_root = Path(tmp) / "bad-welmec"
            _write(bad_root / "modules/nd-test/module.cmake",
                   "hfp_module_unit(domain.legal_l domain)\n"
                   "hfp_module_source(domain.legal_l domains/legal/l.c)\n"
                   "hfp_module_source(domain.legal_l domains/legal/l.h)\n"
                   "hfp_module_uses(domain.legal_l domain.n_private)\n"
                   "hfp_module_unit(domain.n_private domain)\n"
                   "hfp_module_source(domain.n_private domains/other/n.c)\n"
                   "hfp_module_source(domain.n_private domains/other/n.h)\n")
            _write(bad_root / "domains/legal/l.c", "int l = 1;\n")
            _write(bad_root / "domains/legal/l.h", "int l;\n")
            _write(bad_root / "domains/other/n.c", "int n = 1;\n")
            _write(bad_root / "domains/other/n.h", "int n;\n")
            _write(bad_root / "targets/line/eu/product.toml",
                   'schema_version = 2\nname = "line_eu"\nversion = "0.1.0"\n'
                   'line = "line"\ntarget = "eu"\n[platform]\nsoc = "v/s"\n'
                   'runtimes = ["baremetal"]\n[selection]\n'
                   'domains = ["domain.legal_l"]\nprofiles = []\ncomponents = []\n'
                   '[safety]\ntier = "L1"\nmarket = "eu"\n'
                   'welmec_l_units = ["domain.legal_l"]\n'
                   '[budgets.img]\nrom_bytes = 100\nram_bytes = 200\n'
                   'stack_bytes = 10\nwcet_us = 1000\n')
            _write(bad_root / "tools/elf_budgets.toml",
                   '[settings]\n[[target]]\nname = "img"\nrom_limit = 100\n'
                   'ram_tolerance = 0\nram_bytes = 200\n')
            for relative in DOC_COPIES:
                _write(bad_root / relative, "evidence\n")
            _write(bad_root / "status.json", "{}\n")
            rejected = False
            try:
                generate_pack(bad_root, "line/eu", Path(tmp) / "bad-pack")
            except RuntimeError as error:
                rejected = "WELMEC" in str(error)
            if not rejected:
                failures.append("WELMEC L->N violation did not fail closed")
    except RuntimeError as error:
        failures.append(f"generation failed: {error}")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--product", help="<line>/<product>")
    parser.add_argument("--out-dir", type=Path)
    parser.add_argument("--verify", type=Path, metavar="DIR")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    if args.check:
        failures = self_check()
        if failures:
            for failure in failures:
                print(f"evidence-pack self-check: {failure}", file=sys.stderr)
            return 1
        print("evidence-pack self-check ok: temp pack generated, verify passes, "
              "one-byte tamper rejected (no repo-root artifacts)")
        return 0
    if args.verify:
        errors = verify_pack(args.verify)
        for error in errors:
            print(f"evidence-pack verify: {error}", file=sys.stderr)
        if errors:
            return 1
        print(f"evidence-pack verify ok: {args.verify}")
        return 0
    if not args.product:
        parser.error("provide --product, --verify or --check")
    out_dir = args.out_dir or Path(tempfile.mkdtemp(prefix="evidence-pack-"))
    try:
        manifest = generate_pack(args.root.resolve(), args.product, out_dir)
    except RuntimeError as error:
        print(f"evidence-pack: {error}", file=sys.stderr)
        return 1
    print(f"evidence pack written: {out_dir} ({manifest.name})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
