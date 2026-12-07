# libFuzzer targets (gate G2)

Eight ASan+UBSan libFuzzer targets cover the bounded host parsers. Each binary
runs the seed corpus at startup and then `RUNS` mutations (default 10000).
Sources, seeds and the runner are all text; binaries and raw corpora are built
under a directory outside the worktree.

| Target | Production code | Entry points |
| --- | --- | --- |
| `dl698` | `components/protocol/dl698/nd698_request.c`, `nd698_axdr.c`, `nd698_axdr_codec.c`, `nd698_time.c` (plus `core/utils/rtc.c`, `utils.c`, `services/time_format/time_format.c`, `domains/common/calendar.c` for the linked calls) | `nd698_request_parse` for every service, `nd698_axdr_record_len_get` + `nd698_rsd_decode`/`nd698_rcsd_decode` driven like `nd698_record.c`, `axdr_get_len`/`axdr_decode`/`axdr_len_encode`, the time-tag checks |
| `dl645` | `nd645_frame.c`, `nd645_request.c` | `nd645_frame_parse` from each preamble offset, then `nd645_request_decode`/`classify`/`route` only on an accepted frame and a mutable copy |
| `dlms` | `dlms/src/nd_axdr.c`, `nd_dlms_apdu.c` | reader get/skip/octets stepping, `nd_dlms_apdu_decode_aarq`, `decode_aare` |
| `esam` | `nd698_esam.c`, `nd698_axdr_codec.c`, `nd698_security.c`, `domains/common/secure_wipe.c`, `security_mode.c`, `security_request.c` | `nd698_esam_parse` for all four verification choices and offsets 0/4 |
| `ota_header` | `services/ota_verify/ota_verify.c` | `nd_ota_verify_image` with an injected signature check returning 1; input split at the 112-byte header so the payload is the rest |
| `mod_header` | `components/mod_abi/nd_mod_header.c`, `services/ota_verify/ota_verify.c` | `nd_mod_check_meta` on the first 20 input bytes plus `nd_mod_verify_image` on inputs at least 132 bytes, with an input-driven Ed25519 port |
| `recovery` | `storage/engine/pulse_store.c`, `pulse_snapshot.c` | journal and snapshot engines on memory-backed `nd_block_ops_t` media built from the input (padded 0xFF); init, base, replay, append, commit |

## Seeds

`seeds/<target>.txt` is hex, one input per line, `#` starts a comment. No
binary corpus is committed; `tools/checks/check_fuzz.sh` converts the lines into a
raw corpus directory under the build dir before each run.

- `dl645.txt`: short and long valid frames from
  `tests/unit/test_nd645_frame.c`.
- `dl698.txt`: valid request APDUs from `tests/unit/test_nd698_request.c`,
  the REPORT ACK from `test_nd698_security_wrap.c`, and an RSD/RCSD record
  slice from the record case.
- `dlms.txt`: Green Book AARQ/AARE byte arrays from
  `tests/unit/test_dlms_apdu.c` plus one A-XDR structure value.
- `esam.txt`: the four SID_MAC/RN/RN_MAC/SID field layouts from
  `tests/unit/test_nd698_esam.c`.
- `ota_header.txt`: the signed header + signature + `abc` payload vector from
  `tests/unit/test_ota_verify.c`.
- `mod_header.txt`: the valid signed module image from
  `tests/unit/test_mod_abi.c` (OTA1 envelope, 0x5A signature, MODM metadata).
- `recovery.txt`: media images composed from the `test_pulse_store.c`
  journal/base goldens and the `test_pulse_store_snapshot.c` generation-1
  record, on this harness's 1024-byte geometry.

## Local command

```sh
# Builds into /tmp/hfp-fuzz-build and runs seeds + 10000 mutations per target.
bash tools/checks/check_fuzz.sh --strict --runs 10000

# Same, with an explicit compiler and a custom build dir.
CLANG=/opt/clang-14/usr/bin/clang-14 FUZZ_BUILD_DIR=/tmp/fuzz-build \
    bash tools/checks/check_fuzz.sh --strict --runs 10000
```

`--runs 0` executes the seeds once and exits, which is the seed-only check.
Any nonzero exit, crash artifact or sanitizer line in a target log fails the
run. Missing compiler or libFuzzer runtime prints
`SKIP (tool missing: clang with libFuzzer)`; that is a skip by default and a
failure under `--strict`.

## Tool fallback

`tests/fuzz/build.sh` uses `$CLANG` when set, then `clang` on `PATH`, then
`/opt/clang-14/usr/bin/clang-14` with
`-resource-dir /usr/lib/llvm-14/lib/clang/14.0.0` (that build's own resource
directory is empty). GitHub's `ubuntu-latest` has a plain `clang` with its
runtime, so neither override is needed there. `CLANG_RESOURCE_DIR` overrides
the resource dir.

## Fixed findings
- W2-04 first run: `dl698` reached `axdr_decode` with a truncated 0x81/0x82
  length form (`05 02 01 81`), so `nd698_request_parse` read past the APDU
  (ASan heap-buffer-overflow). Root fix: `axdr_decode` now takes the caller's
  remaining byte count and rejects a form that does not fit; every caller
  passes its bound. Regression tests: `test_axdr_decode_rejects_truncated_forms`
  and `test_get_list_rejects_truncated_count_form`. Twenty fresh-corpus 10k
  runs of the repaired target then passed with no sanitizer report.

## Host note

The dev container runs kernel 6.6 with `vm.mmap_rnd_bits=32`, where clang-14's
ASan runtime intermittently SIGSEGVs during startup before libFuzzer prints
anything (a trivial `-fsanitize=address` hello-world shows the same rate).
`check_fuzz.sh` retries only a nonzero exit with a completely empty log; a
real finding always carries a sanitizer report and is never retried. Newer
clang in CI does not have this startup failure.
