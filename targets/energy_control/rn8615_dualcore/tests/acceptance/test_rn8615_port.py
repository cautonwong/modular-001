from __future__ import annotations

import re
import shutil
import subprocess
from pathlib import Path

try:
    import tomllib
except ModuleNotFoundError:  # Python 3.10
    import tomli as tomllib

from cases import case

TARGET = "targets/energy_control/rn8615_dualcore"


def target_root(ctx) -> Path:
    return Path(ctx.harness.root) / TARGET


def read(path: Path) -> str:
    assert path.is_file(), f"missing {path}"
    return path.read_text(encoding="utf-8")


def require(pattern: str, text: str, message: str) -> re.Match:
    match = re.search(pattern, text)
    assert match is not None, message
    return match


@case(
    "rn8615.board-pins",
    "RN8615 V2 100-pin board layer follows the traced schematic pins",
    ("energy_control", "board", "rn8615"),
)
def board_pins(ctx):
    board = read(target_root(ctx) / "board/board.h")

    assert 'BOARD_ID "rn8615-v2-100pin"' in board
    assert "96 KiB + 4 KiB" in board
    require(r"#define BOARD_HOLDUP_MS (\d+)u", board, "no hold-up budget")
    assert int(require(r"#define BOARD_HOLDUP_MS (\d+)u", board,
                       "no hold-up budget").group(1)) >= 1
    # Core 0 console: UART0 on PE01/PE02, AF6 (vendor rn8615_debug.c).
    assert "#define BOARD_CONSOLE_UART 0u" in board
    assert "#define BOARD_CONSOLE_RX_PIN 1u" in board
    assert "#define BOARD_CONSOLE_TX_PIN 2u" in board
    assert "#define BOARD_CONSOLE_AF 6u" in board
    # Core 1 console: UART1 on PE04/PE05, AF7.
    assert "#define BOARD_CONSOLE_UART 1u" in board
    assert "#define BOARD_CONSOLE_RX_PIN 4u" in board
    assert "#define BOARD_CONSOLE_TX_PIN 5u" in board
    assert "#define BOARD_CONSOLE_AF 7u" in board
    assert "BOARD_CONSOLE_PORT ND_RN8615_GPIOE" in board
    # cJTAG debug pins and the traced external devices.
    assert "BOARD_DEBUG_JTCK_PIN 14u" in board
    assert "BOARD_DEBUG_JTMS_PIN 15u" in board
    assert "BOARD_EEPROM_SCL_PIN 3u" in board
    assert "BOARD_EEPROM_SDA_PIN 4u" in board
    assert "BOARD_EEPROM_ADDRESS 0x50u" in board
    assert "BOARD_SPI_FLASH_CS_PIN 11u" in board
    assert "BOARD_SPI_FLASH_SCK_PIN 7u" in board
    assert "BOARD_SPI_FLASH_MISO_PIN 8u" in board
    assert "BOARD_SPI_FLASH_MOSI_PIN 9u" in board
    assert "BOARD_SPI_FLASH_AF 3u" in board

    board_c = read(target_root(ctx) / "board/board.c")
    assert "ND_RN8615_GPIO_ALT" in board_c
    assert "nd_rn8615_uart_init(BOARD_CONSOLE_UART" in board_c


@case(
    "rn8615.memory-map",
    "core images and the shared AMP blob use one documented address map",
    ("energy_control", "dual_core", "rn8615"),
)
def memory_map(ctx):
    root = Path(ctx.harness.root)
    board = read(target_root(ctx) / "board/board.h")
    core0 = read(target_root(ctx) / "board/rn8615_core0.ld")
    core1 = read(target_root(ctx) / "board/rn8615_core1.ld")

    address = require(r"#define BOARD_SHARED_IPC_ADDRESS (0x[0-9A-Fa-f]+)u",
                      board, "board.h has no shared IPC address")
    for name, script in (("core0", core0), ("core1", core1)):
        assert ".shared_ipc_sram" in script, f"{name} linker has no shared section"
        origin = require(r"SHARED \(rw\)\s*:\s*ORIGIN = (0x[0-9A-Fa-f]+)",
                         script, f"{name} linker has no SHARED region")
        assert int(origin.group(1), 16) == int(address.group(1), 16), (
            f"{name} SHARED origin disagrees with board.h")
        assert "100K" in script, f"{name} linker has no 100 KiB assert"

    assert "ORIGIN = 0x00000000" in core0
    assert "ORIGIN = 0x10000000" in core0
    assert "ORIGIN = 0x80000000" in core1
    assert "ORIGIN = 0x90000000" in core1

    soc = read(root / "infra/soc/renergy/rn8615/soc.h")
    assert "ND_RN8615_CORE0_FLASH_BASE 0x00000000u" in soc
    assert "ND_RN8615_CORE0_RAM_BASE   0x10000000u" in soc
    assert "ND_RN8615_CORE1_FLASH_BASE 0x80000000u" in soc
    assert "ND_RN8615_CORE1_RAM_BASE   0x90000000u" in soc


@case(
    "rn8615.pmp-ranges",
    "the PMP TOR map keeps every peripheral RW and no RX region on the bus",
    ("rn8615", "soc", "pmp", "security"),
)
def pmp_ranges(ctx):
    root = Path(ctx.harness.root)
    soc = read(root / "infra/soc/renergy/rn8615/soc.h")
    regs = read(root / "infra/soc/renergy/rn8615/rn8615_regs.h")
    mpu = read(root / "infra/soc/renergy/rn8615/mpu.c")

    def value(name):
        found = require(rf"#define {name}\s+(0x[0-9A-Fa-f]+)u", soc,
                        f"soc.h has no {name}")
        return int(found.group(1), 16)

    def window(prefix):
        return (value(f"ND_RN8615_{prefix}_BASE"),
                value(f"ND_RN8615_{prefix}_END"))

    # Decode the per-core peripheral bases from the register header. The
    # macro branches select the core-local aliases; GPIO and the device
    # window are common to both cores.
    bases = {0: [], 1: []}
    section = None
    for line in regs.splitlines():
        if line.startswith("#if defined(ND_RN8615_CORE1)"):
            section = 1
            continue
        if line.startswith("#else"):
            section = 0
            continue
        if line.startswith("#endif"):
            section = None
            continue
        found = re.match(r"#define (ND_RN8615_\w+_BASE)\s+(0x[0-9A-Fa-f]+)u",
                         line)
        if found is None:
            continue
        address = int(found.group(2), 16)
        if section is None:
            bases[0].append(address)
            bases[1].append(address)
        else:
            bases[section].append(address)

    def regions(core):
        prefix = "CORE1" if core else "CORE0"
        flash_base = value(f"ND_RN8615_{prefix}_FLASH_BASE")
        ram_base = value(f"ND_RN8615_{prefix}_RAM_BASE")
        flash = (flash_base,
                 flash_base + value(f"ND_RN8615_{prefix}_FLASH_BYTES"))
        ram = (ram_base, ram_base + value(f"ND_RN8615_{prefix}_RAM_BYTES"))
        periph = window(f"PERIPH_{prefix}")
        high = window("HIGH_CORE0" if core == 0 else "DEVICE")
        return flash, [ram, periph, high]

    for core in (0, 1):
        flash, rw = regions(core)
        for address in bases[core]:
            assert not (flash[0] <= address < flash[1]), (
                f"core{core}: peripheral {address:#x} inside the RX flash")
            assert any(lo <= address < hi for lo, hi in rw), (
                f"core{core}: peripheral {address:#x} is not in a RW region")

    core0_flash, core0_rw = regions(0)
    core1_flash, core1_rw = regions(1)
    for lo, hi in core0_rw:
        for other in (core1_flash, core1_rw[0]):
            assert hi <= other[0] or lo >= other[1], (
                "core0 PMP window overlaps Core1 memory")

    # The source programs four TOR pairs; only the flash entry is RX.
    assert "(0x0Du << 8)" in mpu and "(0x0Bu << 24)" in mpu
    for index in range(8):
        assert f"csrw pmpaddr{index}" in mpu, (
            f"mpu.c does not write pmpaddr{index}")
    assert "csrw pmpcfg0" in mpu and "csrw pmpcfg1" in mpu


@case(
    "rn8615.amp-contract",
    "the two images share only the POD AMP blob and a mailbox doorbell",
    ("energy_control", "dual_core", "ipc", "rn8615"),
)
def amp_contract(ctx):
    root = Path(ctx.harness.root)
    target = target_root(ctx)
    schema = read(root / "components/ipc/amp/generated/amp_ipc_ipc.h")
    board = read(target / "board/board.h")
    board_c = read(target / "board/board.c")
    recipe = read(target / "product.toml")

    assert '"ipc.amp"' in recipe
    assert '"soc.renergy_rn8615"' in recipe
    assert "_Static_assert(sizeof(nd_ipc_msg_t) == 64u" in schema
    body = schema.split("typedef struct {", 1)[1].split("} nd_ipc_msg_t;", 1)[0]
    assert "*" not in body, "nd_ipc_msg_t must not contain a pointer field"

    assert "nd_amp_ipc_storage_t board_shared_ipc" in board_c
    assert '__attribute__((section(".shared_ipc_sram"), aligned(64)))' in board_c
    assert "nd_port_ipc_doorbell_ring" in board_c
    assert "nd_rn8615_mailbox_core0_post" in board_c
    assert "nd_rn8615_mailbox_core1_post" in board_c
    assert "mailbox" in board_c.lower()

    for core, other in (("core0", "core1"), ("core1", "core0")):
        for path in (target / core).glob("*.[ch]"):
            text = read(path)
            assert f"rn8615_dualcore/{other}/" not in text, (
                f"{path} includes the {other} core private tree")

    hold = require(r"#define BOARD_HOLDUP_MS (\d+)u", board,
                   "BOARD_HOLDUP_MS missing")
    assert int(hold.group(1)) >= 1


@case(
    "rn8615.rtos-and-budgets",
    "FreeRTOS variants build statically and every image has a measured ceiling",
    ("energy_control", "rtos", "budget", "rn8615"),
)
def rtos_and_budgets(ctx):
    root = Path(ctx.harness.root)
    target = target_root(ctx)
    config = read(target / "core0/FreeRTOSConfig.h")
    glue = read(target / "core0/freertos_riscv.c")
    cmake = read(target / "build/CMakeLists.txt")
    recipe = tomllib.loads(read(target / "product.toml"))
    budgets = tomllib.loads(read(root / "tools/elf_budgets.toml"))
    entries = {entry["name"]: entry for entry in budgets.get("target", [])}

    assert "#define configSUPPORT_STATIC_ALLOCATION 1" in config
    assert "#define configSUPPORT_DYNAMIC_ALLOCATION 0" in config
    assert "#define configMTIME_BASE_ADDRESS 0" in config
    assert "vPortSetupTimerInterrupt" in glue
    assert "freertos_risc_v_trap_handler" in glue
    assert "core0_freertos" in cmake and "core0_baremetal" in cmake
    assert "core0_threadx" in cmake
    assert "${CORE0}/entry_freertos.c" in cmake
    assert "infra/rtos/freertos" not in cmake
    selection = recipe["selection"]
    assert "infra.rtos.freertos" not in selection["components"]
    assert "infra.rtos.freertos" not in selection.get("order", [])
    assert "threadx" in recipe["platform"]["runtimes"]

    images = recipe["budgets"]
    assert set(images) == {
        "rn8615_dualcore_core0_baremetal",
        "rn8615_dualcore_core0_freertos",
        "rn8615_dualcore_core0_threadx",
        "rn8615_dualcore_core1",
    }
    for name, image in images.items():
        entry = entries[name]
        assert entry["rom_limit"] + entry.get("rom_tolerance", 0) == image["rom_bytes"]
        assert entry["ram_bytes"] == image["ram_bytes"]
        assert entry["rom_limit"] < 102400, f"{name} is not under 100 KiB"
        assert entry.get("objdump") == "riscv64-unknown-elf-objdump"

    threadx = read(root / "tests/platform/rtos/threadx/entry_threadx.c")
    assert "tx_thread_create" in threadx and "tx_kernel_enter" in threadx
    assert len(threadx.splitlines()) <= 60
    entry = read(target / "core0/entry_threadx.c")
    assert "tx_thread_create" in entry and "app_init" in entry
    assert "tx_kernel_enter" in entry
    trap = read(target / "core0/threadx_trap.S")
    port = read(target / "core0/threadx_port.c")
    assert "_tx_initialize_low_level" in trap and "mtvec" in trap
    assert "_tx_timer_interrupt" in port and "ND_RN8615_CLIC_INTATTR" in port
    readme = read(target / "README.md")
    assert "THREADX_KERNEL_DIR" in readme and "ThreadX" in readme


@case(
    "rn8615.linked-images",
    "the four built ELFs carry their own kernel symbols",
    ("energy_control", "rtos", "elf", "rn8615"),
)
def linked_images(ctx):
    repo = Path(ctx.harness.root)
    build = repo / "build" / "ci-rn8615_dualcore"
    nm = shutil.which("riscv64-unknown-elf-nm")
    assert nm is not None, "riscv64-unknown-elf-nm is not on PATH"
    expected = {
        "core0_baremetal": ("main",),
        "core0_freertos": ("xTaskCreateStatic", "vTaskStartScheduler",
                           "freertos_risc_v_trap_handler"),
        "core0_threadx": ("_tx_initialize_low_level", "_tx_thread_schedule",
                          "tx_application_define"),
        "core1": ("main", "nd_amp_core1_ready"),
    }
    for image, symbols in expected.items():
        elf = build / f"{image}.elf"
        assert elf.is_file(), f"missing {elf}"
        text = subprocess.check_output([nm, "--defined-only", str(elf)],
                                       text=True)
        for symbol in symbols:
            assert re.search(rf"\b{re.escape(symbol)}$", text, re.MULTILINE), (
                f"{image}.elf has no {symbol}")

    objdump = shutil.which("riscv64-unknown-elf-objdump")
    assert objdump is not None, "riscv64-unknown-elf-objdump is not on PATH"

    def symbols_of(build, image):
        text = subprocess.check_output(
            [nm, "--defined-only", str(build / f"{image}.elf")], text=True)
        return {fields[2]: int(fields[0], 16)
                for fields in (line.split() for line in text.splitlines())
                if len(fields) == 3}

    def disassembly(build, image):
        return subprocess.check_output(
            [objdump, "-d", str(build / f"{image}.elf")], text=True)

    for image in expected:
        syms = symbols_of(build, image)
        assert syms.get("nd_rn8615_exception_entry", 1) % 64 == 0, (
            f"{image}.elf: ECLIC mtvec entry is not 64-byte aligned")
        if image.startswith("core0_"):
            assert "app_init" in syms, f"{image}.elf has no app_init"
        start = disassembly(build, image).split("<_start>:", 1)[1]
        start = start.split("\n\n", 1)[0]
        assert not re.search(r"\b(?:mv\s+gp,\s*gp|addi\s+gp,\s*gp,\s*0)\b",
                             start), f"{image}.elf: _start relaxed la gp"

    for image, handler in (("core0_freertos", "freertos_risc_v_trap_handler"),
                           ("core0_threadx", "nd_rn8615_threadx_trap_entry")):
        address = symbols_of(build, image).get(handler)
        assert address is not None, f"{image}.elf has no {handler}"
        assert address % 64 == 0, (
            f"{image}.elf: {handler} is not 64-byte aligned")

    body = disassembly(build, "core0_threadx").split(
        "<_tx_initialize_low_level>:", 1)[1].split("\n\n", 1)[0]
    assert re.search(r"\b(?:sw|sd)\s+ra,", body), "threadx entry drops ra"
    assert re.search(r"\b(?:lw|ld)\s+ra,", body), "threadx entry never restores ra"

    body = disassembly(build, "core0_threadx").split(
        "<_tx_thread_no_preempt_restore>:", 1)[1].split("\n\n", 1)[0]
    assert re.search(r"\blw\s+t0,\s*120\(sp\)", body), (
        "threadx restore does not reload mepc from the RV32 slot")
    assert "240(sp)" not in body, "threadx restore still uses the RV64 mepc slot"

    for image, function in (("core0_freertos", "nd_rn8615_freertos_init"),
                            ("core0_threadx", "_tx_initialize_low_level")):
        body = disassembly(build, image).split(
            f"<{function}>:", 1)[1].split("\n\n", 1)[0]
        assert re.search(r"csr[r]*ci\s+mstatus,\s*8", body), (
            f"{image}: {function} does not mask mstatus.MIE")

    for image, function in (("core0_freertos", "nd_rn8615_freertos_init"),
                            ("core0_threadx", "nd_rn8615_threadx_port_init")):
        body = disassembly(build, image).split(
            f"<{function}>:", 1)[1].split("\n\n", 1)[0]
        assert re.search(r"csrs\s+mie,", body), (
            f"{image}: {function} does not set mie.MTIE")
