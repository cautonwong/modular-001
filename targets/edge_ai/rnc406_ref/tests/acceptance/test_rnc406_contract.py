from __future__ import annotations

import re
import shutil
import subprocess
from pathlib import Path

from cases import case

TARGET = "targets/edge_ai/rnc406_ref"
NAMES = (
    "rnc406_ref_core0_baremetal",
    "rnc406_ref_core0_freertos",
    "rnc406_ref_core0_threadx",
    "rnc406_ref_core1_baremetal",
)


def target_root(ctx) -> Path:
    return Path(ctx.harness.root) / TARGET


def read(path: Path) -> str:
    assert path.is_file(), f"missing {path}"
    return path.read_text(encoding="utf-8")


def budget_block(text: str, name: str) -> str:
    marker = f'[[target]]\nname = "{name}"'
    assert marker in text, f"{name} missing from elf_budgets"
    return text.split(marker, 1)[1].split("[[target]]", 1)[0]


@case(
    "rnc406.dual-core-contract",
    "one LQFP64 board, two images, one shared-SRAM mailbox and disjoint windows",
    ("edge_ai", "dual_core", "rnc406"),
)
def dual_core_contract(ctx):
    root = target_root(ctx)
    board = read(root / "board/board.h")
    core0_ld = read(root / "board/rnc406_core0.ld")
    core1_ld = read(root / "board/rnc406_core1.ld")
    schema = read(Path(ctx.harness.root)
                  / "components/ipc/amp/generated/amp_ipc_ipc.h")

    assert 'BOARD_KEY "rnc406-ref-v0-lqfp64"' in board
    # The shared IPC bank is one physical offset with one alias per core.
    offset = re.search(r"#define BOARD_SHARED_IPC_OFFSET\s+0x([0-9A-Fa-f]+)u",
                       board)
    assert offset is not None, "board.h has no shared IPC offset"
    assert "BOARD_CORE0_SRAM_BASE    ND_RNC406_CORE0_SRAM_BASE" in board
    assert "BOARD_CORE1_SRAM_BASE    ND_RNC406_CORE1_SRAM_BASE" in board
    assert ("BOARD_SHARED_IPC_CORE0   (ND_RNC406_CORE0_SRAM_NC_BASE"
            " + BOARD_SHARED_IPC_OFFSET)") in board
    assert ("BOARD_SHARED_IPC_CORE1   (ND_RNC406_CORE1_SRAM_NC_BASE"
            " + BOARD_SHARED_IPC_OFFSET)") in board
    for name, script, origin in (
            ("core0", core0_ld, "0x100FF000"),
            ("core1", core1_ld, "0x900FF000")):
        assert ".shared_ipc_sram" in script, f"{name} linker has no shared section"
        found = re.search(r"SHARED \(rw\)\s*:\s*ORIGIN = (0x[0-9A-Fa-f]+)",
                          script)
        assert found is not None, f"{name} linker has no SHARED region"
        assert found.group(1).lower() == origin.lower(), (
            f"{name} SHARED origin disagrees with the board alias")
    # Flash and private RAM windows belong to exactly one core each.
    assert "ORIGIN = 0x00200000" in core0_ld
    assert "ORIGIN = 0x80000000" in core1_ld
    assert "ORIGIN = 0x18000000" in core0_ld
    assert "ORIGIN = 0x98080000" in core1_ld
    # Both linker scripts enforce the 100 KiB hard ROM limit.
    assert "LENGTH = 100K" in core0_ld and "LENGTH = 100K" in core1_ld
    assert "below 100 KiB" in core0_ld and "below 100 KiB" in core1_ld
    # The mailbox message is fixed-size, cache-line aligned and pointer-free.
    assert "_Static_assert(sizeof(nd_ipc_msg_t) == 64u" in schema
    body = schema.split("typedef struct {", 1)[1].split("} nd_ipc_msg_t;", 1)[0]
    assert "*" not in body, "nd_ipc_msg_t must not contain a pointer field"
    # Neither core source includes the other core private tree.
    for core, other in (("core0", "core1"), ("core1", "core0")):
        for path in (root / core).glob("*.[ch]"):
            assert f"rnc406_ref/{other}/" not in read(path), (
                f"{path} includes the {other} core private tree")
    # The Core1 image links no RTOS, AI runtime or NPU driver.
    for path in (root / "core1").glob("*.[ch]"):
        text = read(path)
        for token in ("FreeRTOS.h", "tx_api.h", "components/ai/",
                      "infra/drivers/npu/"):
            assert token not in text, f"{path} pulls {token} into Core1"
    assert "BOARD_HOLDUP_MS" in board


@case(
    "rnc406.soc-register-facts",
    "clock, PMU release, GPIO/UART/timer and NPU boundary use derived registers",
    ("rnc406", "soc", "register_map"),
)
def soc_register_facts(ctx):
    root = target_root(ctx)
    soc = Path(ctx.harness.root) / "infra/soc/renergy/rnc406"
    header = read(soc / "soc.h")
    power = read(soc / "power.c")
    irq = read(soc / "irq.c")
    npu = read(soc / "npu.c")
    readme = read(soc / "README.md")

    # Memory and peripheral windows derived from manual ch06/ch07.
    for needle in ("0x00200000", "0x80000000", "0x18000000", "0x98000000",
                   "0x20118000", "0x20080000", "0x20000000", "0xB0080000",
                   "0x2009C000", "0x3001C000", "0x30030000"):
        assert needle in header, f"soc.h missing derived window {needle}"
    # PMU release sequence from ch07 4.11: password, PS, command, update.
    assert "ND_RNC406_PMU_PASSWORD        0x75u" in header
    assert "ND_RNC406_PMU_PS_CORE1        0xabc2u" in header
    assert "ND_RNC406_PMU_CMD_POWER_ON    0xa55au" in header
    assert "ND_RNC406_PMU_PS_UPDATE       0xdcbau" in header
    for step in ("PASSWORD_CFG", "PWR_CMD_UPD",
                 "ND_RNC406_PMU_PD_CORE1_CTRL"):
        assert step in power, f"power.c missing {step}"
    # Clock profiles select documented MAIN_CLK_SEL encodings only.
    assert "ND_RNC406_MAIN_CLK_SEL_RCH" in header
    assert "ND_RNC406_MAIN_CLK_SEL_RCL" in header
    clock = read(soc / "clock.c")
    assert "ND_RNC406_MAIN_CLK_SEL_PLL" not in clock, (
        "PLL programming is a board decision and must not be guessed")
    # Vector/IRQ: direct-mode trap entry and ECLIC pending dispatch.
    startup = read(soc / "startup.S")
    assert "nd_rnc406_trap_entry" in startup and "mret" in startup
    assert "mtvec" in read(soc / "startup.c")
    assert "nd_rnc406_irq_claim" in irq and "ND_RNC406_MCAUSE_MEI" in irq
    # NPU boundary: clock/reset/raw window only, no invented control bits.
    assert "MOD4_NPU_CKE" in header and "MOD4_NPU_RST_REQ" in header
    assert "nd_rnc406_npu_window" in npu
    assert "NACC_START" not in header and "NACC_DONE" not in header
    assert "G-RNC-016" in readme and "G-RNC-003" in readme
    assert "pending HIL" in readme


@case(
    "rnc406.runtime-matrix",
    "one target links bare-metal, FreeRTOS and ThreadX images from real kernels",
    ("rnc406", "rtos", "elf"),
)
def runtime_matrix(ctx):
    root = target_root(ctx)
    repo = Path(ctx.harness.root)
    recipe = read(root / "product.toml")
    for runtime in ('"baremetal"', '"freertos"', '"threadx"'):
        assert runtime in recipe, f"product.toml runtimes missing {runtime}"
    assert (root / "core0/entry_baremetal.c").is_file()
    assert (root / "core0/entry_freertos.c").is_file()
    assert (root / "core0/entry_threadx.c").is_file()
    assert (root / "core1/entry_baremetal.c").is_file()
    assert (root / "core0/FreeRTOSConfig.h").is_file()
    assert (root / "core0/tx_user.h").is_file()
    # Kernels stay external: nothing under the target looks like a kernel.
    for path in (root).rglob("*"):
        assert "FreeRTOS-Kernel" not in path.name
        assert path.name != "tx_initialize_kernel_enter.c"
    config = read(root / "core0/FreeRTOSConfig.h")
    assert "configSUPPORT_STATIC_ALLOCATION         1" in config
    assert "configSUPPORT_DYNAMIC_ALLOCATION        0" in config
    assert "configMTIME_BASE_ADDRESS" in config
    # Every image is registered with a measured, non-rising ceiling.
    budgets = read(repo / "tools/elf_budgets.toml")
    products = read(root / "product.toml")
    for name in NAMES:
        block = budget_block(budgets, name)
        rom = re.search(r"rom_limit = (\d+)", block)
        assert rom is not None, f"{name} has no rom_limit"
        assert int(rom.group(1)) < 100 * 1024, f"{name} ROM ceiling >= 100 KiB"
        assert 'objdump = "riscv64-unknown-elf-objdump"' in block
        assert "rom_tolerance = 0" in block
        assert f"rom_bytes = {rom.group(1)}" in products, (
            f"{name} product.toml ROM disagrees with elf_budgets")


@case(
    "rnc406.linked-images",
    "the four built ELFs carry their own kernel/RTOS symbols and fit the map",
    ("rnc406", "rtos", "elf"),
)
def linked_images(ctx):
    repo = Path(ctx.harness.root)
    build = repo / "build" / "ci-rnc406_ref"
    nm = shutil.which("riscv64-unknown-elf-nm")
    assert nm is not None, "riscv64-unknown-elf-nm is not on PATH"
    expected = {
        "core0_baremetal": ("main", "nd_rnc406_trap_entry"),
        "core0_freertos": ("xTaskCreateStatic", "vTaskStartScheduler",
                           "freertos_risc_v_trap_handler",
                           "nd_rnc406_freertos_port_init"),
        "core0_threadx": ("_tx_initialize_low_level", "_tx_thread_schedule",
                          "tx_application_define",
                          "nd_rnc406_threadx_trap_entry"),
        "core1_baremetal": ("main", "nd_amp_core1_ready"),
    }
    for image, symbols in expected.items():
        elf = build / f"{image}.elf"
        assert elf.is_file(), f"missing {elf}"
        text = subprocess.check_output([nm, "--defined-only", str(elf)],
                                       text=True)
        for symbol in symbols:
            assert re.search(rf"\b{re.escape(symbol)}$", text, re.MULTILINE), (
                f"{image}.elf has no {symbol}")
        assert (build / f"{image}.bin").is_file()
    # A ThreadX image that inlined the whole kernel would not expose these.
    threadx = subprocess.check_output(
        [nm, "--defined-only", str(build / "core0_threadx.elf")], text=True)
    assert "_tx_thread_create" in threadx
    # The shared IPC blob is a real 64-byte-aligned .shared_ipc_sram object.
    maps = (build / "core0_baremetal.map").read_text(errors="replace")
    assert ".shared_ipc_sram" in maps
    assert "s_shared_ipc" in maps

    objdump = shutil.which("riscv64-unknown-elf-objdump")
    assert objdump is not None, "riscv64-unknown-elf-objdump is not on PATH"

    def symbols_of(image):
        text = subprocess.check_output(
            [nm, "--defined-only", str(build / f"{image}.elf")], text=True)
        return {fields[2]: int(fields[0], 16)
                for fields in (line.split() for line in text.splitlines())
                if len(fields) == 3}

    def disassembly(image):
        return subprocess.check_output(
            [objdump, "-d", str(build / f"{image}.elf")], text=True)

    for image in expected:
        syms = symbols_of(image)
        if image.startswith("core0_"):
            assert "app_init" in syms, f"{image}.elf has no app_init"
        start = disassembly(image).split("<_start>:", 1)[1]
        start = start.split("\n\n", 1)[0]
        assert not re.search(r"\b(?:mv\s+gp,\s*gp|addi\s+gp,\s*gp,\s*0)\b",
                             start), f"{image}.elf: _start relaxed la gp"

    for image, handler in (("core0_baremetal", "nd_rnc406_trap_entry"),
                           ("core1_baremetal", "nd_rnc406_trap_entry"),
                           ("core0_threadx", "nd_rnc406_threadx_trap_entry"),
                           ("core0_freertos", "freertos_risc_v_trap_handler")):
        address = symbols_of(image).get(handler)
        assert address is not None, f"{image}.elf has no {handler}"
        assert address % 64 == 0, (
            f"{image}.elf: {handler} is not 64-byte aligned")

    body = disassembly("core0_threadx").split(
        "<_tx_initialize_low_level>:", 1)[1].split("\n\n", 1)[0]
    assert re.search(r"\b(?:sw|sd)\s+ra,", body), "threadx entry drops ra"
    assert re.search(r"\b(?:lw|ld)\s+ra,", body), "threadx entry never restores ra"
    assert re.search(r"csr[r]*ci\s+mstatus,\s*8", body), (
        "threadx entry does not mask mstatus.MIE")

    body = disassembly("core0_threadx").split(
        "<_tx_thread_no_preempt_restore>:", 1)[1].split("\n\n", 1)[0]
    assert re.search(r"\blw\s+t0,\s*120\(sp\)", body), (
        "threadx restore does not reload mepc from the RV32 slot")
    assert "240(sp)" not in body, "threadx restore still uses the RV64 mepc slot"

    body = disassembly("core0_freertos").split(
        "<nd_rnc406_freertos_port_init>:", 1)[1].split("\n\n", 1)[0]
    assert re.search(r"csr[r]*ci\s+mstatus,\s*8", body), (
        "freertos init does not mask mstatus.MIE")
    assert re.search(r"csrs\s+mie,", disassembly("core0_freertos")), (
        "freertos image never enables mie.MTIE")

    body = disassembly("core0_threadx").split(
        "<nd_rnc406_mtimer_irq_enable>:", 1)[1].split("\n\n", 1)[0]
    assert re.search(r"csrs\s+mie,", body), (
        "threadx timer enable does not set mie.MTIE")


@case(
    "rnc406.board-facts",
    "UART0 pins/AF and the mtime clock source are the manual values, not guesses",
    ("rnc406", "board", "uart", "timer"),
)
def board_facts(ctx):
    root = target_root(ctx)
    board = read(root / "board/board.h")
    soc = read(Path(ctx.harness.root) / "infra/soc/renergy/rnc406/soc.h")

    assert "#define BOARD_UART0_TX_PORT      BOARD_GPIOF_BASE" in board
    assert "#define BOARD_UART0_TX_PIN       9u" in board
    assert "#define BOARD_UART0_RX_PORT      BOARD_GPIOF_BASE" in board
    assert "#define BOARD_UART0_RX_PIN       10u" in board
    assert "#define BOARD_UART0_TX_AF        5u" in board
    assert "#define BOARD_UART0_RX_AF        5u" in board
    assert "AF_UNVERIFIED" not in board
    assert "#define BOARD_MTIMER_HZ          32768u" in board
    assert ("#define BOARD_MTIMER_CLKSRC      "
            "ND_RNC406_MTIMECTL_CLKSRC_RCL") in board
    assert "#define ND_RNC406_MTIMECTL_CLKSRC     (1u << 2)" in soc
    assert "#define ND_RNC406_MTIMECTL_CLKSRC_RCL 0u" in soc
