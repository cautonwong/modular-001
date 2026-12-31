/* V85XXP link-check memory map, derived from V85XX_flash.icf. */
ENTRY(Reset_Handler)

/* W0-02 measured GNU link-check baseline. W1-04/W2-02/W4-01/W4-02/W5-01 lower
 * these ceilings against the original W0-02 numbers, and no change may raise
 * them above the original 191,736 B.
 * W4-02 replaced the three duplicated 698 engine arenas with three compact
 * per-link slots plus one owner-serialized shared APDU work area, now held by
 * the explicit nd698_lease_t FSM.
 * POLISH-5 (2026-12-09) retires the POLISH-4 ADR-0008 waiver: the init_*
 * dedup and the instance work-area stack rework measure ROM 190,060 B,
 * static RAM 24,788 B and worst-case .ci stack 1,396 B, so RAM+stack is
 * 26,184 B = 79.9% and the ENDSTATE bound (26,214 B) is the ceiling.
 * POLISH-3 measured 191,632 B, main 191,202 B and POLISH-4 191,782 B.
 * H9 (2026-12-15) wires REPORT-Response (0x08) and the deduplicated 3320
 * list, measuring ROM 190,312 B (limit raised minimally from 189,804 to
 * 190,184 + 128 B tolerance = 190,312 B); RAM+stack stays 26,184 B = 79.9%.
 * The 102,400 B ENDSTATE ROM target remains escalated. ADR-0008 records the
 * RAM closure and approves the 128 B LTO toolchain tolerance.
 * D4 batch 2 (2026-12-17): moving the energy ledger, 698/645 links and ISR
 * table into the context/board state measures ROM 191,652 B (limit 191,524 +
 * 128 B tolerance), static RAM 24,800 B, worst-case stack 1,412 B and
 * RAM+stack 26,212 B = 80.0%; the original 191,736 B ROM ceiling and 26,214 B
 * ENDSTATE RAM bound still hold (84 B and 2 B margin).
 * D-10/F0 (2026-12-22): the dead 645 row removal, unified frozen add, and
 * bounded SoC waits measure ROM 188,836 B (limit 188,708 + 128 B tolerance);
 * static RAM 24,800 B, worst-case stack 1,412 B, RAM+stack 26,212 B = 80.0%.
 * D1a (2026-12-22): full 698 SET/ACTION migration with data-driven tables and
 * unified frozen/event helpers measures ROM 185,576 B (limit 185,448 + 128 B
 * tolerance); static RAM 24,800 B, worst-case stack 1,412 B, RAM+stack
 * 26,212 B = 80.0%.
 * D1b (2026-12-22): table-driven 645 DI/record backend, shared 698/domain
 * record and field paths, compact dispatch key streams and RLE metadata
 * measure ROM 170,887 B (limit 170,759 + 128 B tolerance); static RAM
 * 24,800 B, worst-case stack 1,400 B, RAM+stack 26,200 B = 80.0%.
 * D2a (2026-12-23): compile-time static resource table replaces the runtime
 * block allocator, event/freeze/adapter glue is compacted and the protocol,
 * display, metering, security and SoC paths are slimmed; measure ROM
 * 154,164 B (limit 154,036 + 128 B tolerance); static RAM 24,176 B,
 * worst-case stack 1,296 B, RAM+stack 25,472 B = 77.7%.
 * D2b-1 (2026-12-24): the 698/645, dispatch, display, metering, security and
 * table paths are slimmed with pure C11 tables and out-of-line stack
 * barriers; measure ROM 141,800 B (limit 141,672 + 128 B tolerance);
 * static RAM 24,176 B, worst-case stack 1,288 B, RAM+stack 25,464 B = 77.7%.
 * D2b-2a (2026-12-26): Q24 metering calibration drops softfloat, table and
 * handler slimming plus shared scratch cut the ROM; measure ROM 140,399 B
 * (limit 140,271 + 128 B tolerance); static RAM 24,176 B, worst-case stack
 * 1,272 B, RAM+stack 25,448 B = 77.7%.
 * P10-M0-1 (2026-12-28): constant-time credential/MAC compares and the
 * all-0xFF unconfigured-password rejection add 108 B of measured ROM for
 * the security fixes.
 * P10-M0-4 (2026-12-28): the bounded EEPROM deadline and single-commit
 * power-off path measure 140,523 B; limit 140,395 + 128 B tolerance, at that
 * time under the 140,527 B brownout/security note. BUG-M0-4-1 fixup folds the
 * verify-chunk cost into the deadline and compacts the mirror loop, keeping
 * 140,523 B. P10-M2-1 baseline re-link measures 140,511 B; limit 140,383 +
 * 128 B tolerance. P10-M0-5 (2026-12-28): PR22 F100 length-underflow and
 * bounds safety checks add 100 B; fresh link-check measures 140,611 B; limit
 * 140,483 + 128 B tolerance (supersedes that earlier soft note).
 * P10-M0-3b-W2B + P10-M1-2b merge (2026-12-29): V8500 board dedup combined with
 * W2B measures 140,493 B (+42 B LTO partition variance vs W2B 140,451 B,
 * -110 B vs M1-2b 140,603 B); limit 140,365 + 128 B tolerance. */
/* P10-M0-3c-W1 (2026-12-30): direct sg_param ports, 4B GPIO ops, 0xA5 default
 * RLE and protocol/profile compaction measure 137,127 B (max of EWP 137,096 B
 * and --product 137,127 B); limit 136,999 + 128 B tolerance.
 * P10-M0-3c-W2 (2026-12-30): unified sg_esam_security.c, sg_report.c and
 * sg_adapters.c (19 legacy files deleted) plus devirtualization measure
 * 135,668 B on both EWP and --product link orders (-1,459 B vs W1); limit
 * 135,540 + 128 B tolerance, 55 indirect calls (down from 85), 0 recursion.
 * P10-M0-3c-W3 (2026-12-31): retired resource_tool.c, event_engine.c,
 * freeze_engine.c and dl698_record_port.c into unified app/sg_param_store.c
 * and app/sg_record_engine.c, compacted 645/698 record/access/set-action/
 * object/protocol paths; measured 132,050 B EWP / 132,035 B --product
 * (ceiling 132,050 B, -3,618 B vs W2); limit 131,922 + 128 B tolerance,
 * static RAM 24,144 B, stack 1,256 B, RAM+stack 25,400 B = 77.5%, 55 indirect
 * calls, 0 recursion. */
__w0_02_rom_budget = 131922;
__w0_02_rom_tolerance = 128;
/* Static RAM only: the 26,214 B ENDSTATE bound covers static RAM plus the
 * worst-case call-graph stack, which the linker cannot know. The measured
 * static ceiling is 24,176 B (stack 1,248 B, RAM+stack 25,424 B = 77.6%);
 * tools/check_elf_budgets.py owns RAM+stack. */
__w0_02_static_ram_budget = 24176;

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 256K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 32K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);
CSTACK$$Base = ORIGIN(RAM);
CSTACK$$Limit = _estack;

SECTIONS
{
    .vectors : {
        KEEP(*(.vectors))
    } > FLASH

    .text : {
        *(.text*)
        *(.rodata*)
    } > FLASH

    .data : {
        _sdata = .;
        *(.data*)
        _edata = .;
    } > RAM AT> FLASH
    _sidata = LOADADDR(.data);

    .bss : {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        _ebss = .;
    } > RAM
}

ASSERT(_sidata + SIZEOF(.data) <=
           __w0_02_rom_budget + __w0_02_rom_tolerance,
       "ROM budget exceeded: 131922 B ceiling + 128 B LTO tolerance (132050 B)")
ASSERT(_ebss <= ORIGIN(RAM) + __w0_02_static_ram_budget,
       "static RAM budget exceeded: measured ceiling is 24176 B")
