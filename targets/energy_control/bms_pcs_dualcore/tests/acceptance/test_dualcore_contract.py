from __future__ import annotations

import re
from pathlib import Path

from cases import case

TARGET = "targets/energy_control/bms_pcs_dualcore"


def target_root(ctx) -> Path:
    return Path(ctx.harness.root) / TARGET


def read(path: Path) -> str:
    assert path.is_file(), f"missing {path}"
    return path.read_text(encoding="utf-8")


@case(
    "bms_pcs.dual-core-contract",
    "one PCB, two images, one shared-SRAM mailbox and no cross-core object",
    ("energy_control", "dual_core", "ipc"),
)
def dual_core_contract(ctx):
    root = target_root(ctx)
    board = read(root / "board/board.h")
    core0_ld = read(root / "board/mcxn947_core0.ld")
    core1_ld = read(root / "board/mcxn947_core1.ld")
    schema = read(
        Path(ctx.harness.root)
        / "components/ipc/amp/generated/amp_ipc_ipc.h"
    )

    # The shared blob address is one board decision, used by both images.
    address = re.search(r"#define BOARD_SHARED_IPC_ADDRESS (0x[0-9A-Fa-f]+)u",
                        board)
    assert address is not None, "board.h has no shared IPC address"
    for name, script in (("core0", core0_ld), ("core1", core1_ld)):
        assert ".shared_ipc_sram" in script, f"{name} linker has no shared section"
        origin = re.search(r"SHARED \(rw\)\s*:\s*ORIGIN = (0x[0-9A-Fa-f]+)",
                            script)
        assert origin is not None, f"{name} linker has no SHARED region"
        assert int(origin.group(1), 16) == int(address.group(1), 16), (
            f"{name} SHARED origin disagrees with board.h")

    # Each core image has its own flash and private RAM window.
    assert "ORIGIN = 0x00000000" in core0_ld
    assert "ORIGIN = 0x00080000" in core1_ld
    assert "ORIGIN = 0x20000000" in core0_ld
    assert "ORIGIN = 0x20020000" in core1_ld

    # The generated message is fixed-size, cache-line aligned and pointer-free.
    assert "_Static_assert(sizeof(nd_ipc_msg_t) == 64u" in schema
    assert "_Static_assert(_Alignof(nd_ipc_msg_t) == 4u" in schema
    body = schema.split("typedef struct {", 1)[1].split("} nd_ipc_msg_t;", 1)[0]
    assert "*" not in body, "nd_ipc_msg_t must not contain a pointer field"

    # Neither core source includes the other core's private header.
    for core, other in (("core0", "core1"), ("core1", "core0")):
        for path in (root / core).glob("*.[ch]"):
            text = read(path)
            assert f"bms_pcs_dualcore/{other}/" not in text, (
                f"{path} includes the {other} core private tree")

    # Both images are registered in the ELF budget gate with measured limits.
    budgets = read(Path(ctx.harness.root) / "tools/elf_budgets.toml")
    for name in ("bms_pcs_dualcore_core0", "bms_pcs_dualcore_core1",
                 "bms_pcs_dualcore_core0_rtthread"):
        assert f'name = "{name}"' in budgets, f"{name} missing from elf_budgets"
    assert 'rom_tolerance = 0' in budgets
    recipe = read(root / "product.toml")
    for runtime in ('"freertos"', '"baremetal"', '"rtthread"'):
        assert runtime in recipe, f"product.toml runtimes missing {runtime}"
    for path in ("core0/entry_rtthread.c", "core0/main_rtthread.c",
                 "core0/rtthread_port.c", "core0/rtthread_entry.h",
                 "core0/rtconfig.h", "core0/board_clock.h"):
        assert (root / path).is_file(), f"missing RT-Thread target file {path}"

    hold = re.search(r"#define BOARD_HOLDUP_MS (\d+)u", board)
    assert hold is not None and int(hold.group(1)) >= 1, (
        "BOARD_HOLDUP_MS must be a positive power-fail budget")

    module = read(root / "module.cmake")
    assert "bms_board.c" in module
    assert "board/board.c" not in module
    board_c = read(root / "board/bms_board.c")
    assert "board_shared_ipc" in board_c
    assert "nd_port_ipc_doorbell_ring" in board_c
    assert "nd_mcxn947_board_lvd_active" in board_c
    shared = read(
        Path(ctx.harness.root) / "infra/soc/nxp/mcxn947/nd_mcxn947_board.h"
    )
    assert "nd_mcxn947_board_monotonic_ticks" in shared
    build = read(root / "build/CMakeLists.txt")
    assert "SOURCES ${BOARD}/bms_board.c" in build
    assert "SOURCES ${BOARD}/board.c" not in build


@case(
    "bms_pcs.modbus-schema",
    "table-driven Modbus component replaces the target-local RTU codec",
    ("energy_control", "protocol", "modbus"),
)
def modbus_schema(ctx):
    root = Path(ctx.harness.root)
    target = target_root(ctx)
    recipe = read(target / "product.toml")
    assert '"protocol.modbus"' in recipe, "product.toml does not select modbus"

    app = read(target / "core0/app_core.c")
    assert "components/protocol/modbus/include/nd_modbus.h" in app, (
        "app_core.c does not include the shared Modbus component")
    assert "nd_modbus_init(" in app and "nd_modbus_handle(" in app, (
        "app_core.c does not drive nd_modbus")
    assert "modbus_rtu" not in app, "app_core.c still references modbus_rtu"
    assert not (target / "core0/modbus_rtu.c").exists(), (
        "target-local modbus_rtu.c survived the migration")
    assert not (target / "core0/modbus_rtu.h").exists(), (
        "target-local modbus_rtu.h survived the migration")

    manifest = read(root / "modules/nd-proto-modbus/module.cmake")
    assert "hfp_module_unit(protocol.modbus protocol)" in manifest

    generated = read(
        root / "components/protocol/modbus/generated/bms_mb_mapping_gen.h")
    assert "BMS_MB_POINT_COUNT    (16u)" in generated
    assert "k_bms_mb_proto_keys" in generated
    assert "k_bms_mb_entries" in generated

    fuzz = read(root / "tests/fuzz/fuzz_modbus.c")
    assert "nd_modbus_handle" in fuzz
