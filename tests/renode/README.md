# Renode verification suites (W2-04, G4)

These suites load the real `arm-none-eabi` ELF images for
`stategrid_single` and `idis_single`, model the V85XXP/V8500 Cortex-M0 SoC,
and evaluate four assertions:

1. `wcet.robot` — one interrupt step executes at most 2 ms worth of Cortex-M0
   instructions: the SysTick timebase step on IDIS and the RTC IRQ step on a
   runnable stategrid image.
2. `lptim.robot` — the 32.768 kHz RTC wake counter (`RTC->WKUCNTR`) read by
   the firmware stays monotonic across WFI idle sleep and, when observed, a
   runtime DFS clock switch. PMU Deep Sleep is a separate explicit skip: only
   stategrid's `cpu_sleep_manage` enters it.
3. `watchdog.robot` — the interval between PMU watchdog kicks stays below the
   2 s watchdog period.
4. `power_cut.robot` — a virtual power cut lands on the second data byte of
   an SPI flash or EEPROM page write, and the firmware restarts afterwards.

`common.robot` creates the machine, loads the ELF and installs the hooks.
`v85xxp.repl` is the platform.

**These suites have not been executed in the development container.** Renode
is not runnable here (`dotnet` and `mono` are absent, and the local Renode
source tree is unbuilt). The first real execution is the manual
`.github/workflows/renode.yml` job. That job is expected to fail its strict
gate until a runnable stategrid ELF exists (today's GNU image is a link-check
image) and IDIS has an RTC-interrupt or PMU Deep Sleep path; every such gap is
an explicit Robot skip with a printed reason. Treat every assertion below as
unvalidated until a run reports `renode: ok`.

## Running

```sh
# Honest local result without Renode: SKIP (tool missing: ...), exit 0.
tools/checks/check_renode.sh

# Same check as a gate: missing tool or any skipped suite exits nonzero.
tools/checks/check_renode.sh --strict

# Explicit ELF directory. Default is $HFP_ELF_DIR, then <repo>/build.
tools/checks/check_renode.sh --strict --elf-dir build
```

`check_renode.sh` accepts `RENODE`, `HFP_ELF_DIR`, `HFP_IDIS_ELF` and
`HFP_STAGEGRID_ELF`. It looks for `build/ci-idis_single-baremetal-poll/
idis_baremetal_poll.elf` (or the first `idis_*.elf`) and
`build/stategrid_single-port-bindings.elf` (or the first `*stategrid*.elf`).
A suite that Robot skips is printed as `SKIP (suite skipped: ...)` and fails
the strict gate; it is never reported as green.

A single suite can be run directly:

```sh
renode-test --variable IDIS_ELF:<path> --variable STAGEGRID_ELF:<path> \
    tests/renode/wcet.robot
```

## Platform map sources

| Item | Source |
| --- | --- |
| FLASH 0x00000000 256 KiB, RAM 0x20000000 32 KiB | `targets/metering/stategrid_single/firmware/gnu/link.ld`, `targets/metering/stategrid_single/firmware/gnu/README.md` (map from `V85XX_flash.icf`) |
| ROM 0x00000000, RAM 0x20000000 64 KiB | `targets/metering/idis_single/build/idis.ld` |
| FLASH/SRAM alias, AHB/APB bases | `infra/soc/v85xxp/v8500/vendor/target.h` (`FLASH_BASE`, `SRAM_BASE`, `PERIPH_BASE`, `AHBPERIPH_BASE`, `APBPERIPH_BASE`) |
| GPIO, LCD, CRYPT, DMA, I2C, SPI1/2, UART0-5, ISO7816, TMR0-3, PWM, MISC/MISC2, PMU, GPIOA, U32K0/1, ANA, RETRAM, RTC | `target.h` `*_BASE` defines |
| Core/external exception numbers | `targets/metering/idis_single/app/startup.c` vector table (`RTC` = IRQ1, SysTick = exception 15) |
| Bit-band aliasing | `targets/metering/*/board/pin_ops.h` (`nd_pin_bitband_addr`) |
| SPI flash bit-bang pins and commands | `targets/metering/{idis_single,stategrid_single}/board/spi_pins.c`, `spi_driver.c`, `infra/drivers/storage/mx25l3206e/mx25l3206e.c` |
| EEPROM I2C bit-bang pins and protocol | `targets/metering/*/board/iic_pins.c`, `iic_driver.c`, `infra/drivers/storage/eeprom/eeprom.c` |
| Clock, sleep, WDT, RTC driver behavior | `infra/soc/v85xxp/v8500/v8500_for_single.c`, `clock_timebase.c`, `vendor/Lib_Driver/src/lib_{clk,pmu,wdt}.c` |
| Board input pins | `targets/metering/*/board/board_io.c` |

## Modeled registers

Everything not listed is a plain register store (reads return the last write,
reset value 0). Addresses are peripheral-relative.

### AHB window `ahb` @ 0x40000000, 64 KiB

| Registers | Behavior |
| --- | --- |
| GPIOB-F at 0x20/0x40/0x60/0x80/0xA0: OEN 0x00, IE 0x04, DAT 0x08, ATT 0x0C, STS 0x10 | Stored. STS is synthesized: GPIOB bit11 = SPI MISO, GPIOC bit5 = I2C SDA/ACK line, GPIOC bit8 = relay feedback "off" = 1, GPIOE bit5 = power present = 1. |
| SPI flash bit-bang: GPIOB CS bit9, SCK bit10, MISO bit11, MOSI bit12 | Full command decode: WREN 0x06, RDSR 0x05, READ 0x03, PP 0x02, SE 0x20, RDID 0x9F. RDID returns C2 20 16. 4 MiB, 256-byte page, 4 KiB sector. Program is AND-only; erase writes 0xFF to the sector. |
| EEPROM bit-bang: GPIOC SCL bit4, SDA bit5, power bit6 | 24C-style slave at 0xA0, two address bytes, 128-byte page write wrap, auto-increment reads, 64 KiB. |
| LCD @ 0x2000, CRYPT @ 0x6000 | Register storage only; no display, no crypto. |

### APB window `apb` @ 0x40010000, 64 KiB

| Registers | Behavior |
| --- | --- |
| PMU 0x4000: STS 0x0C | Reads `0x0100000C`: EXIST_32K (bit2), EXIST_6M (bit3), MODE (bit24). The firmware therefore selects LSE as the timebase source. |
| PMU WDT: WDTEN 0x44, WDTCLR 0x48 | WDTEN is stored and its bit0 is reported to the probe. WDTCLR writes with key `0x55AAAA55` are reported as kicks; reads return 0. Watchdog expiry is not modeled. |
| PMU DSLEEPEN 0x00 | Reads 0 (wake-up bit clear). The firmware sleeps through WFI, not this register. |
| ANA 0x4200: COMPOUT 0x54 | Reads `0x103`: LOCKH, LOCKL, VDCINDROP. LOCKL lets the PLL waits pass; VDCINDROP is required by `PMU_EnterSleep_LowPower` and makes `ac_power_off_monitor` report AC loss, which drives the low-power/WFI path and the per-second watchdog kick. Other ANA registers are stored. |
| MISC2 0x3E00: FLASHWC, CLKSEL 0x04, CLKDIVH, CLKDIVP, HCLKEN, PCLKEN | Stored. CLKSEL writes are reported as DFS events. |
| GPIOA 0x4010: OEN/IE/DAT/ATT/WKUEN stored; STS 0x4024 | STS reads `0x4004`: key released (bit2) and meter cover closed (bit14). |
| RTC 0x4800: SEC/MIN/HOUR 0x00-0x08 | Static BCD 2026-01-01: SEC=MIN=HOUR=0, DAY=1, WEEK=4, MON=1, YEAR=0x26. The firmware's two-pass calendar read is stable. |
| RTC CE 0x48 | Reads 0 (never busy). RTC write-enable keys are accepted and ignored. |
| RTC LOAD 0x4C | Reads 0. |
| RTC INTSTS 0x50 | Reads 1, so `RTC_IRQHandler` dispatches on every modeled second. |
| RTC INTEN 0x54 | Stored; not consulted. |
| RTC WKUCNTR 0xCC | Not stored: the `SetHookAfterPeripheralRead` hook returns `int(virtual_ms * 32.768) & 0xFFFFFF`, i.e. a free-running 24-bit 32.768 kHz counter derived from virtual time. |
| UART0-5 0x1800-0x18A0 | Register stores. Firmware writes to STATE set TX-done; RX is never ready, so RN8209/HIL serial traffic is absent. |
| SPI1/SPI2, I2C, TMR0-3, PWM0-3, DMA, ISO7816, U32K0/1, RETRAM, MISC | Register stores; no interrupts or DMA. |

### Test scaffolding (not SoC address space)

| Peripheral | Purpose |
| --- | --- |
| `rtcTick` @ 0x41000000, IRQ1 | `Timers.PeriodicInterruptTimer` at 66 MHz. The suite sets limit 66,000,000 and enables it, giving one RTC second interrupt per virtual second. The IRQ1 begin hook clears the timer flag (offset 0x10C) so the level IRQ re-arms for the next second. |
| `probe` @ 0x41001000 | Assertion counters, written by hooks through `ControlWrite` and read by the suites through `ReadDoubleWord`. |
| `bitband` @ 0x42000000-0x43FFFFFF | `Miscellaneous.BitBanding` with `peripheralBase: 0x40000000`, used by `pin_ops.h`. |
| `flashsfr` @ 0x000FFFBC, `nvr` @ 0x00040D80 | Flash controller SFR (reads 0) and the vendor NVR calibration window (reads an invalid 0xFF pattern so the vendor checksum fails closed instead of faulting on an unmapped access). |

Probe registers (word offsets):

| Offset | Meaning |
| --- | --- |
| 0x00 | RTC counter samples |
| 0x04 | monotonicity violations |
| 0x08 | rate errors outside 10 % + 4 ticks |
| 0x0C | samples that span a WFI interval |
| 0x10 / 0x14 | WFI enter / exit count |
| 0x18 | MISC2 CLKSEL writes |
| 0x1C | WDTEN enable bit observed |
| 0x20 | watchdog kicks while enabled |
| 0x24 | maximum kick gap in virtual ms |
| 0x28 | worst RTC ISR instruction count |
| 0x2C | RTC ISR samples |
| 0x30 | RTC ISR samples over 52429 instructions |
| 0x40 | watchdog kicks after the modeled power cut |
| 0x44 | RTC/SysTick samples after the modeled power cut |
| 0x58 | CLKSEL writes after the first RTC sample |
| 0x5C | modeled power-cut resets |
| 0x60 | worst SysTick timebase-step instruction count |
| 0x64 | SysTick timebase-step samples |
| 0x68 | SysTick steps over 52429 instructions |

## Assertion implementation and honesty limits

### WCET (`wcet.robot`)

`cpu AddHookAtInterruptBegin/End` record `cpu.ExecutedInstructions` and compute
the delta for two steps, both against the same budget
`2 ms * 26.2144 MHz = 52429` instructions at one cycle per instruction
(Cortex-M0 core, ignoring flash wait states and multi-cycle branches):

- SysTick (exception 15) on IDIS. IDIS never calls `init_v85xxp_rtc`, so NVIC
  IRQ1 and RTC INTEN stay disabled; the executable per-tick budget on this
  product is the SysTick timebase step.
- RTC IRQ1 (exception 17) on stategrid, when a runnable stategrid ELF exists.

The IDIS RTC-interrupt test is an explicit `SKIP` with that firmware reason;
the stategrid test is skipped while its GNU ELF is a link-check image.

Limits: Renode is not cycle-accurate, so this is an instruction-count budget,
not a measured cycle count. The hooks measure the interrupt handler itself, not
the main-loop work triggered by the event, because the linked images have no
stable symbol that marks the end of one run-to-completion step. Each test fails
if no interrupt of its kind is observed, so an inert platform cannot pass.

### LPTIM (`lptim.robot`)

Every firmware read of `RTC->WKUCNTR` is sampled with virtual time. The probe
checks that consecutive samples are non-decreasing (modulo the 24-bit wrap)
and advance at 32.768 kHz within 10 % + 4 ticks. WFI enter/exit hooks prove
idle sleep happened, and a sample that spans a WFI interval is required. IDIS
bare-metal uses plain `wfi`, not `PMU_EnterSleep_LowPower`, so the PMU Deep
Sleep sub-assertion is an explicit `SKIP`; the only firmware path that enters
PMU Deep Sleep is stategrid's `cpu_sleep_manage`, whose GNU ELF is a link-check
image. The second test requires a CLKSEL write after the first sample; IDIS
switches clocks only inside `mcu_init`, before SysTick starts, so that test
skips with an explicit reason instead of pretending DFS was covered.

Limits: the counter is derived from virtual time, so the suite tests that the
firmware reads a continuous LSE counter and does not reset/switch it, not that
a physical crystal is accurate. Renode's `PerformanceInMips` does not change on
a clock switch, so scheduling latency across DFS is not measured.

### Watchdog (`watchdog.robot`)

Writes to `PMU->WDTEN` set an enabled flag; writes of `0x55AAAA55` to
`PMU->WDTCLR` are stamped with virtual time. The suite requires at least four
kicks, a measurable gap, and `max_gap < 2000 ms`.

Limits: watchdog expiry is not modeled, so a real missed kick would show up as
a missing observation and a test failure rather than a simulated reset. The
firmware can disable the watchdog before sleep; only kicks while enabled are
counted.

### Power cut (`power_cut.robot`)

Arming writes `0x3000` with device 1 (SPI flash) or 2 (EEPROM). The device
model applies the first data byte of the next page write and, on the second
data byte, marks the page torn, drops that byte and every later device write,
and reports the cut. On the next SysTick (within 10 virtual ms) an interrupt
hook restores the device supply, marks the reset, and calls
`machine.RequestReset()`. The suite requires: the cut triggered, a torn page, at
least one byte programmed before the cut, a reset, at least one watchdog kick
after the reset, and at least one RTC/SysTick sample after the reset.

Limits: the CPU keeps executing for up to one 10 ms SysTick after the
device-level cut, so this is not an instantaneous power loss. The suite proves
that the cut lands inside a page write and that the firmware reboots and keeps
kicking; it does **not** compare the recovered energy book with the pre-cut
committed book. That data-equality test is an explicit `SKIP`.

### stategrid_single is not runnable

`targets/metering/stategrid_single/firmware/gnu/README.md` says the GNU image
is a link check, not a runtime. Its `startup.c` exports only reset plus the 16
core exception vectors; `RTC_IRQHandler`, `SysTick_Handler` and the device IRQ
handlers are garbage-collected. `arm-none-eabi-nm` on the linked image has no
`RTC_IRQHandler` or `SysTick_Handler`, so no RTC, WDT, LPTIM or power-cut
assertion can be honestly evaluated. Every stategrid test loads the ELF, checks
for those symbols, and calls `Skip` with that reason. The IAR project remains
the authoritative firmware build; a runnable GNU (or IAR-produced) ELF is
required before these suites can pass for stategrid.

## Other limitations

- The platform does not model ADC, LCD, ESAM, RN8209 serial responses, U32K,
  DMA, PWM, ISO7816, CRYPT, flash controller SFRs or any IRQ other than RTC
  (IRQ1) and the NVIC SysTick. Firmware paths that need them time out or fail
  closed; if one blocks boot, the assertion suites fail rather than pass.
- `PerformanceInMips` is 26, matching 26.2144 MHz truncated to an integer.
- The RTC calendar registers are static; only `WKUCNTR` advances.
- The modeled RTC second source is a free-running 1 Hz timer, independent of
  `RTC->INTEN`; the firmware enables the interrupt in `mcu_init`, but the
  platform would still tick if it did not.
- No suite has run in this container, so typos in the inline IronPython
  scripts or Renode monitor syntax are possible. The strict CI workflow is the
  intended proof; do not cite these suites as evidence before it passes.
