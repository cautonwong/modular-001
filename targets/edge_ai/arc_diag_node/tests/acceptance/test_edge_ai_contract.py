from __future__ import annotations

import re
import shutil
import subprocess
from pathlib import Path

from cases import case

TARGET = "targets/edge_ai/arc_diag_node"


def target_root(ctx) -> Path:
    return Path(ctx.harness.root) / TARGET


def read(path: Path) -> str:
    assert path.is_file(), f"missing {path}"
    return path.read_text(encoding="utf-8")


@case(
    "arc_diag.dual-core-npu-contract",
    "two images, one shared mailbox, a static Tensor Arena and a signed model",
    ("edge_ai", "dual_core", "npu", "ai"),
)
def dual_core_npu_contract(ctx):
    root = target_root(ctx)
    repo = Path(ctx.harness.root)
    board = read(root / "board/board.h")
    core0_ld = read(root / "board/mcxn947_core0.ld")
    core1_ld = read(root / "board/mcxn947_core1.ld")
    wiring = read(root / "core0/wiring_ai.c")
    build = read(root / "build/CMakeLists.txt")

    module = read(root / "module.cmake")
    assert "arc_board.c" in module
    assert "board/board.c" not in module
    board_c = read(root / "board/arc_board.c")
    assert "board_shared_ipc" in board_c
    assert "nd_port_ipc_doorbell_ring" in board_c
    assert "nd_mcxn947_board_lvd_active" in board_c
    shared = read(
        repo / "infra/soc/nxp/mcxn947/nd_mcxn947_board.h"
    )
    assert "nd_mcxn947_board_monotonic_ticks" in shared
    assert "SOURCES ${BOARD}/arc_board.c" in build
    assert "SOURCES ${BOARD}/board.c" not in build

    address = re.search(r"#define BOARD_SHARED_IPC_ADDRESS (0x[0-9A-Fa-f]+)u",
                        board)
    assert address is not None, "board.h has no shared IPC address"
    for name, script in (("core0", core0_ld), ("core1", core1_ld)):
        assert ".shared_ipc_sram" in script, f"{name} linker has no shared section"
        origin = re.search(r"SHARED \(rw\)\s*:\s*ORIGIN = (0x[0-9A-Fa-f]+)",
                           script)
        assert origin is not None, f"{name} linker has no SHARED region"
        assert int(origin.group(1), 16) == int(address.group(1), 16)

    # One PCB, two independent flash and private RAM windows.
    assert "ORIGIN = 0x00000000" in core0_ld
    assert "ORIGIN = 0x00080000" in core1_ld
    assert "ORIGIN = 0x20000000" in core0_ld
    assert "ORIGIN = 0x20020000" in core1_ld

    # Core 0 is the only image with the AI runtime; Core 1 is bare-metal and
    # links domains + IPC only.
    assert "CORE1_COMPONENT_LIBS" in build
    assert 'component MATCHES "^(domain|ipc)\\\\.' in build, (
        "Core 1 must not link the AI runtime or the NPU driver")
    assert (root / "core0/FreeRTOSConfig.h").is_file()
    assert (root / "core1/entry_baremetal.c").is_file()
    for core, other in (("core0", "core1"), ("core1", "core0")):
        for path in (root / core).glob("*.[ch]"):
            text = read(path)
            assert f"arc_diag_node/{other}/" not in text, (
                f"{path} includes the {other} core private tree")
    for path in (root / "core1").glob("*.[ch]"):
        text = read(path)
        assert "components/ai/" not in text, f"{path} pulls AI into Core 1"
        assert "infra/drivers/npu/" not in text, f"{path} pulls the NPU into Core 1"

    # The only cross-core object is the generated POD mailbox: no pointer
    # field may ride in it.
    schema = read(repo / "components/ipc/amp/generated/amp_ipc_ipc.h")
    body = schema.split("typedef struct {", 1)[1].split("} nd_ipc_msg_t;", 1)[0]
    assert "*" not in body, "nd_ipc_msg_t must not contain a pointer field"

    # The Tensor Arena is a 16-byte aligned .bss object with no dynamic
    # allocation anywhere on the AI path.
    assert "s_npu_tensor_arena" in wiring
    assert "ND_AI_ARENA_ALIGN" in wiring
    assert "malloc(" not in wiring and "calloc(" not in wiring
    for path in (root / "core0").glob("*.[ch]"):
        assert "malloc(" not in read(path), f"{path} allocates"

    # The signed model asset: OTA1 header, exact payload anchor and the AIM1
    # model header with the arena size the runtime plans.
    model = (root / "models/arc_diag_v1.aim").read_bytes()
    assert len(model) == 224, f"model size {len(model)}"
    assert model[0:4] == b"OTA1", "signed header magic"
    assert int.from_bytes(model[4:8], "little") == 1
    assert int.from_bytes(model[8:12], "little") == 3, "anti-rollback counter"
    assert int.from_bytes(model[12:16], "little") == 112, "payload length"
    assert model[112:116] == b"AIM1", "model header magic"
    assert int.from_bytes(model[116:120], "little") == 1
    assert int.from_bytes(model[120:124], "little") == 80, "header bytes"
    assert int.from_bytes(model[124:128], "little") == 68, "arena bytes"

    # The committed C embedding must match the binary asset byte-for-byte.
    embedded = bytes(
        int(value, 16)
        for value in re.findall(r"0x([0-9A-Fa-f]{2})",
                                read(root / "core0/model_asset.c")))
    assert embedded == model, "model_asset.c drifted from models/arc_diag_v1.aim"
    assert "arc_diag_model_bytes = 224u" in read(root / "core0/model_asset.c")

    # Both images are registered with non-rising measured ceilings.
    budgets = read(repo / "tools/elf_budgets.toml")
    for name, rom in (("arc_diag_node_core0", 18944),
                      ("arc_diag_node_core1", 3180)):
        assert f'name = "{name}"' in budgets, f"{name} missing from elf_budgets"
        block = budgets.split(f'name = "{name}"', 1)[1].split("[[target]]", 1)[0]
        assert f"rom_limit = {rom}" in block
        assert "rom_tolerance = 0" in block
    assert "rom_bytes = 18944" in read(root / "product.toml")
    assert "rom_bytes = 3180" in read(root / "product.toml")

    # Per-slot MPU isolation: the composition root starts with every module
    # region disabled and the vector table installs a MemManage handler.
    main_c = read(root / "core0/main.c")
    assert "nd_mpu_disable_slots" in main_c
    startup = read(repo / "infra/soc/nxp/mcxn947/startup.c")
    assert "MemManage_Handler" in startup
    assert "ND_SHCSR_MEMFAULTENA" in read(
        repo / "infra/soc/nxp/mcxn947/mpu.c")

    # The linker map is the proof that the arena is a real .bss object.
    link_map = repo / "build/ci-arc_diag_node/core0.map"
    if link_map.is_file():
        text = link_map.read_text(encoding="utf-8", errors="replace")
        assert ".bss.s_npu_tensor_arena" in text
        assert "s_npu_tensor_arena" in text
        assert "MemManage_Handler" in text
        assert "nd_mpu_disable_slots" in text

    # No vendor NPU SDK may leak into the domain layer.
    for path in (repo / "domains").rglob("*.[ch]"):
        text = path.read_text(encoding="utf-8", errors="replace")
        for token in ("tensorflow", "ethosu", "ethos_u", "cmsis_nn", "tflm"):
            assert token not in text.lower(), f"{path} leaks {token}"


@case(
    "arc_diag.real-ed25519",
    "the model asset is verified by the real RFC 8032 component, not a stub",
    ("edge_ai", "security", "ed25519"),
)
def real_ed25519(ctx):
    root = target_root(ctx)
    repo = Path(ctx.harness.root)
    recipe = read(root / "product.toml")
    assert '"security.ed25519"' in recipe, (
        "product.toml does not select the real verifier")

    wiring = read(root / "core0/wiring_ai.c")
    assert "components/security/ed25519/include/nd_ed25519.h" in wiring
    assert "nd_ed25519_ota_verify(" in wiring
    assert "model_verify_stub" not in wiring, "the Ed25519 stub survived"

    fixture = read(repo / "tests/support/ai_model_fixture.c")
    assert "nd_ed25519_verify(" in fixture
    assert "memcmp(public_key" not in fixture, (
        "fixture still compares a recorded vector instead of verifying")

    component = read(repo / "modules/nd-core/module.cmake")
    assert "hfp_module_unit(security.ed25519 security)" in component

    tests = read(repo / "tests/unit/test_ed25519.c")
    assert "8032" in tests
    assert "nd_ed25519_verify" in tests


@case(
    "arc_diag.profile-m-mpu-slots",
    "the slot table, RBAR/RLAR pairs and ARMv8-M MPU are linked into core0",
    ("edge_ai", "profile_m", "mpu", "modules"),
)
def profile_m_mpu_slots(ctx):
    root = target_root(ctx)
    repo = Path(ctx.harness.root)
    recipe = read(root / "product.toml")
    build = read(root / "build/CMakeLists.txt")
    linker = read(root / "board/mcxn947_core0.ld")
    slots = read(root / "core0/module_slots.c")
    mpu = read(repo / "infra/soc/nxp/mcxn947/mpu.c")
    main = read(root / "core0/main.c")

    # product.toml is the single source for the slot spans and the component
    # selection that links the module ABI into core0.
    assert '"mod_abi"' in recipe
    assert "slot_flash_base = 0x00040000" in recipe
    assert "slot_ram_base = 0x20018000" in recipe
    assert "mpu_align_bytes = 32" in recipe

    # The target build links module_slots.c and passes the manifest values as
    # compile definitions; the linker script receives the same addresses.
    assert "${CORE0}/module_slots.c" in build
    assert "ND_MOD_MAX_MODULES=${PRODUCT_MODULES_MAX_MODULES}" in build
    assert "--defsym=ND_MOD_SLOT_FLASH_BASE" in build
    assert "--defsym=ND_MOD_SLOT_RAM_BASE" in build
    assert "deliberately not linked" not in build

    # The resident image and stack stay below the slot spans.
    assert "_estack = ND_MOD_SLOT_RAM_BASE;" in linker
    assert "ASSERT(_text_end <= ND_MOD_SLOT_FLASH_BASE" in linker
    assert "ASSERT(_ebss + _Min_Stack_Size <= _estack" in linker

    # The slot descriptors and MPU pairs are compile-time constants with the
    # alignment, containment and permission assertions.
    assert "_Static_assert" in slots
    assert "aligned(ND_MOD_MPU_ALIGN_BYTES)" in slots
    assert "ND_MPU_AP_RO_ANY" in slots
    assert "ND_MPU_AP_RW_ANY" in slots
    assert "ND_MPU_XN" in slots
    assert "ND_MPU_RLAR_EN" in slots

    # The hardware boundary writes RNR/RBAR/RLAR/CTRL and synchronises.
    for register in ("ND_MPU_WORD_RNR", "ND_MPU_WORD_RBAR",
                     "ND_MPU_WORD_RLAR", "ND_MPU_WORD_CTRL"):
        assert register in mpu
    assert 'dsb 0xf' in mpu
    assert 'isb 0xf' in mpu
    # Per-slot isolation: boot starts with no module region enabled, the
    # loader selects one slot at a time, and MemManage is unmasked.
    assert "ND_SHCSR_MEMFAULTENA" in mpu
    assert "nd_mpu_select_slot(" in mpu
    assert "nd_mpu_disable_slots(" in main

    # The linked ELF, when the build tree is beside the repository, carries
    # both symbols the W4-05 linkage proof names.
    elf = repo / "build/ci-arc_diag_node/core0.elf"
    nm = shutil.which("arm-none-eabi-nm")
    if elf.is_file() and nm is not None:
        symbols = subprocess.check_output(
            [nm, "--defined-only", str(elf)], text=True)
        assert "nd_mpu_disable_slots" in symbols
        assert "MemManage_Handler" in symbols
        assert "nd_edge_ai_module_slots" in symbols
        # P2-F4: the NPU completion event must reach the runner, or every
        # inference times out to AI_FAULT.
        assert "nd_ai_npu_done" in symbols
    # P2R-F1: the fault handler must return to privileged Thread mode before
    # parking, otherwise the next instruction fetch faults again forever.
    objdump = shutil.which("arm-none-eabi-objdump")
    if elf.is_file() and objdump is not None:
        disassembly = subprocess.check_output(
            [objdump, "-d", str(elf)], text=True)
        assert "<nd_mem_manage_fault>:" in disassembly
        fault = disassembly.split("<nd_mem_manage_fault>:")[1].split(
            "\n\n")[0].lower()
        assert "msr" in fault and "control" in fault, \
            "nd_mem_manage_fault must clear CONTROL.nPRIV"
        assert "mov" in fault or "msr" in fault  # disassembly is readable
