#!/usr/bin/env python3
"""Gate for the State Grid object metadata tables.

Runs the generator's self-check and byte-identical `--check`, then exercises
the synthetic second-order overlay by generating tables into
`build/sg698-object-overlay`, compiling the five real `nd_obj_*.c` sources with
the overlay include directory first, and running a host assertion executable.
Source hashes are captured before/after to prove the overlay path changes no
hand-written `nd_obj_*.c` source file.
"""
from __future__ import annotations

import hashlib
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GENERATOR = ROOT / "tools/generators/gen_sg698_object_tables.py"
FIXTURE = ROOT / "tests/fixtures/sg698_order_overlay_synthetic.yaml"
OBJECT_DIR = ROOT / "components/profiles/stategrid_single/object"
META_DIR = OBJECT_DIR / "generated/meta"
SOURCES = (
    OBJECT_DIR / "nd_obj_variable.c",
    OBJECT_DIR / "nd_obj_meter_type.c",
    OBJECT_DIR / "nd_obj_event.c",
    OBJECT_DIR / "nd_obj_record.c",
    OBJECT_DIR / "nd_obj_parameter.c",
)

HARNESS = r'''
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/object/nd_obj_meter_type.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

static union {
    uint64_t align;
    uint8_t bytes[4096];
} fake_mb;

struct mbase_control_block_t *nd_mb_mbase(void *instance)
{
    (void)instance;
    return (struct mbase_control_block_t *)fake_mb.bytes;
}

int nd_mb_valid(void *instance)
{
    (void)instance;
    return 1;
}

int16_t nd_get_index_port(void *ctx, uint32_t index, uint8_t *buf, uint16_t size)
{
    (void)ctx;
    (void)index;
    if (buf != NULL && size > 0u) {
        /* Event 3320 report flags read one byte and must be non-zero. */
        memset(buf, size == 1u ? 1 : 0, size);
    }
    return (int16_t)size;
}

int16_t nd_log_output_port(void *ctx, uint32_t index, uint8_t *buf,
                           uint16_t buf_size, struct circular_info_t *info)
{
    (void)ctx;
    (void)index;
    (void)buf;
    (void)buf_size;
    (void)info;
    return -1;
}

void mem_swap_cpy(void *dest, void *src, unsigned short length)
{
    uint8_t *out = (uint8_t *)dest;
    const uint8_t *in = (const uint8_t *)src;
    unsigned short i;

    for (i = 0; i < length; i++) {
        out[i] = in[length - 1u - i];
    }
}

void ndv_memcopy(void *tb, void *sb, uint16_t length)
{
    if (length > 0u) {
        memcpy(tb, sb, length);
    }
}

uint32_t buf_to_uint32_msb(uint8_t *buf)
{
    return ((uint32_t)buf[0] << 24) | ((uint32_t)buf[1] << 16)
           | ((uint32_t)buf[2] << 8) | (uint32_t)buf[3];
}

uint8_t uint16_to_buf_msb(uint16_t data, uint8_t *buf)
{
    buf[0] = (uint8_t)(data >> 8);
    buf[1] = (uint8_t)data;
    return 2;
}

uint8_t uint32_to_buf_msb(uint32_t data, uint8_t *buf)
{
    buf[0] = (uint8_t)(data >> 24);
    buf[1] = (uint8_t)(data >> 16);
    buf[2] = (uint8_t)(data >> 8);
    buf[3] = (uint8_t)data;
    return 4;
}

const nd_dl698_report_port_t *dl698_report_port(void)
{
    return NULL;
}

const struct tm *nd_sg_profile_time(const stategrid_context_t *ctx)
{
    (void)ctx;
    return NULL;
}

void *nd_sg_profile_report_ctx(const stategrid_context_t *ctx)
{
    (void)ctx;
    return NULL;
}

stg698_connect_t nd_sg_profile_connect(const stategrid_context_t *ctx)
{
    stg698_connect_t out;
    (void)ctx;
    memset(&out, 0, sizeof(out));
    return out;
}

stg698_connect_t stategrid_698_default_connect(uint8_t channel)
{
    stg698_connect_t out;
    (void)channel;
    memset(&out, 0, sizeof(out));
    return out;
}

void rtc_localtime(uint32_t time, struct tm *t)
{
    (void)time;
    if (t != NULL) {
        memset(t, 0, sizeof(*t));
    }
}

void rtc_get_from_tm(void *instance, uint8_t *p)
{
    (void)instance;
    if (p != NULL) {
        memset(p, 0, 7u);
    }
}

int general_get_4_para(void *ctx, uint32_t id, uint8_t *buf)
{
    (void)ctx;
    (void)id;
    (void)buf;
    return -1;
}

static int event_list_has(const uint8_t *data, uint8_t count, uint16_t oi)
{
    uint8_t i;

    for (i = 0; i < count; i++) {
        const uint8_t *p = data + 2u + (uint32_t)i * 3u;
        uint16_t seen = (uint16_t)(((uint16_t)p[1] << 8) | p[2]);
        if (seen == oi) {
            return 1;
        }
    }
    return 0;
}

int main(void)
{
    static uint8_t ctx_storage;
    void *ctx = &ctx_storage;
    uint8_t buf[256];
    int ret;

    /* 1. variable_scalers: 0x2000 convert/unit override, 0x2001 unchanged. */
    nd_obj_row_t row = {0};
    row.attr = 3u;
    row.index = 0u;
    row.dar = DAR_OBJECT_UNDEF;
    nd_dl698_object_req_t req = {0};
    req.oid = 0x2000u;
    req.oad = 0x20000300u;
    nd_dl698_object_rsp_t rsp = {0};
    rsp.data = buf;
    rsp.capacity = sizeof(buf);
    ret = nd_obj_get_variable(ctx, &row, &req, &rsp);
    if (ret != 3 || buf[0] != TYPE_Scaler_Unit || buf[1] != 0xFEu
        || buf[2] != unit_Hz) {
        return 1;
    }
    req.oid = 0x2001u;
    req.oad = 0x20010300u;
    memset(buf, 0, sizeof(buf));
    ret = nd_obj_get_variable(ctx, &row, &req, &rsp);
    if (ret != 3 || buf[0] != TYPE_Scaler_Unit || buf[1] != 0xFDu
        || buf[2] != unit_A) {
        return 2;
    }

    /* 2. prepaid_oi: 0x201A removed, 0x2099 added. */
    if (nd_obj_oi_meter_type_valid(ctx, 0x201Au) <= 0
        || nd_obj_oi_meter_type_valid(ctx, 0x2099u) >= 0
        || nd_obj_oi_meter_type_valid(ctx, 0x2000u) <= 0) {
        return 3;
    }

    /* 3. event_oad_list: 0x30400200 pruned, 21 reportable OIs remain. */
    memset(&row, 0, sizeof(row));
    row.attr = 3u;
    memset(&req, 0, sizeof(req));
    req.oad = 0x33200300u;
    memset(buf, 0, sizeof(buf));
    ret = nd_obj_get_event(ctx, &row, &req, &rsp);
    if (ret != 2 + 21 * 3 || buf[0] != TYPE_array || buf[1] != 21u
        || event_list_has(buf, buf[1], 0x3040u)
        || !event_list_has(buf, buf[1], 0x303Cu)
        || !event_list_has(buf, buf[1], 0x3005u)) {
        return 4;
    }

    /* 4. record_heads: head_freez gains 0x33000200; head_t0 unchanged. */
    const nd_obj_record_t *freez = nd_obj_record_find(0x50020000u);
    if (freez == NULL || freez->record_head == NULL
        || freez->record_head[0] != 3u
        || freez->record_head[1] != 0x20230200u
        || freez->record_head[2] != 0x20210200u
        || freez->record_head[3] != 0x33000200u) {
        return 5;
    }
    const nd_obj_record_t *report_mode = nd_obj_record_find(0x20150000u);
    if (report_mode == NULL || report_mode->record_head == NULL
        || report_mode->record_head[0] != 5u) {
        return 6;
    }

    /* 5. parameter_4300_items: 0x0301 length 5; parameter_items unchanged. */
    memset(&row, 0, sizeof(row));
    row.src_a = ND_OBJ_SRC_GET4300_PARA;
    row.dar = DAR_OBJECT_UNDEF;
    memset(&req, 0, sizeof(req));
    req.oad = 0x43000301u;
    memset(buf, 0, sizeof(buf));
    ret = nd_obj_get_parameter(ctx, &row, &req, &rsp);
    if (ret != 7 || buf[0] != TYPE_visible_string || buf[1] != 5u) {
        return 7;
    }
    memset(&row, 0, sizeof(row));
    row.src_a = ND_OBJ_SRC_PARAM_4013_22;
    row.dar = DAR_OBJECT_UNDEF;
    memset(&req, 0, sizeof(req));
    memset(buf, 0xEE, sizeof(buf));
    ret = nd_obj_get_parameter(ctx, &row, &req, &rsp);
    if (ret != 2 || buf[0] != 0u || buf[1] != 0u) {
        return 8;
    }
    return 0;
}
'''


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def source_snapshot() -> dict[str, str]:
    return {str(path.relative_to(ROOT)): sha256(path) for path in SOURCES}


def check_overlay_outputs(overlay_dir: Path) -> None:
    variable = (overlay_dir / "nd_obj_variable_scalers.inc").read_text(
        encoding="utf-8")
    if "{ 0x2000, -2, unit_Hz }" not in variable:
        raise SystemExit("overlay variable scaler override missing")
    prepaid = (overlay_dir / "nd_obj_prepaid_oi.inc").read_text(encoding="utf-8")
    if ("ND_OBJ_PREPAID_OI_COUNT 27u" not in prepaid
            or "0x2099u" not in prepaid or "0x201Au" in prepaid):
        raise SystemExit("overlay prepaid OI add/delete missing")
    event = (overlay_dir / "nd_obj_event_oad_list.inc").read_text(
        encoding="utf-8")
    if ("ND_OBJ_EVENT_OAD_COUNT 22u" not in event
            or "0x30400200u" in event):
        raise SystemExit("overlay event OAD list prune missing")
    heads = (overlay_dir / "nd_obj_record_heads.inc").read_text(
        encoding="utf-8")
    if ("head_freez[] = { 3u, 0x20230200u, 0x20210200u, 0x33000200u };"
            not in heads):
        raise SystemExit("overlay record head edit missing")
    params = (overlay_dir / "nd_obj_parameter_tables.inc").read_text(
        encoding="utf-8")
    if ("{ 0x0301u, TYPE_visible_string, 5u, Factory_No },"
            not in params):
        raise SystemExit("overlay 0x4300 parameter edit missing")


def compile_overlay(overlay_dir: Path) -> None:
    cc = os.environ.get("CC", "cc")
    harness_path = overlay_dir / "overlay_check.c"
    harness_path.write_text(HARNESS, encoding="utf-8")
    includes = [
        "-I", str(overlay_dir),
        "-I", str(ROOT),
        "-I", str(META_DIR),
    ]
    objects = []
    for source in SOURCES:
        obj = overlay_dir / (source.stem + ".o")
        subprocess.run([cc, "-std=gnu11", *includes, "-c", str(source),
                        "-o", str(obj)], check=True)
        objects.append(obj)
    harness_obj = overlay_dir / "overlay_check.o"
    subprocess.run([cc, "-std=gnu11", "-I", str(ROOT), "-I", str(META_DIR),
                    "-c", str(harness_path), "-o", str(harness_obj)],
                   check=True)
    exe = overlay_dir / "overlay_check"
    subprocess.run([cc, str(harness_obj), *[str(obj) for obj in objects],
                    "-o", str(exe)], check=True)
    result = subprocess.run([str(exe)])
    if result.returncode != 0:
        raise SystemExit(
            f"overlay host executable failed with {result.returncode}")


def main(argv: list[str]) -> int:
    del argv
    snapshot = source_snapshot()
    subprocess.run([sys.executable, str(GENERATOR), "--self-check"], check=True)
    subprocess.run([sys.executable, str(GENERATOR), "--check"], check=True)
    overlay_dir = ROOT / "build/sg698-object-overlay"
    try:
        shutil.rmtree(overlay_dir, ignore_errors=True)
        subprocess.run([sys.executable, str(GENERATOR), "--overlay",
                        str(FIXTURE), "--out-dir", str(overlay_dir)],
                       check=True)
        check_overlay_outputs(overlay_dir)
        compile_overlay(overlay_dir)
        if source_snapshot() != snapshot:
            raise SystemExit(
                "overlay path modified one of the five nd_obj_*.c sources")
    finally:
        shutil.rmtree(overlay_dir, ignore_errors=True)
    print("sg698 object tables ok (self-check, --check, synthetic overlay "
          "host run)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
