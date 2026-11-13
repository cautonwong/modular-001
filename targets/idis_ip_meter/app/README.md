# IDIS single-phase product image

Bare-metal image for the V85xxP / stategrid single-phase board.

```bash
cmake -S targets/idis_ip_meter/app -B build/idis -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/toolchains/arm-none-eabi.cmake"
cmake --build build/idis
python3 tools/check_idis_firmware.py build/idis/idis.elf

# Host tests and firmware in one run.
./tools/check-idis-prep.sh /tmp/idis-host /tmp/idis-fw
```

The app target adds `infra/boards/stategrid_single_phase` as a subdirectory,
builds the board object library, and links it into `idis.elf`. The board's own
`board.elf` is produced by the same build.

Outputs:

- `build/idis/idis.elf` with debug info
- `build/idis/idis.bin` raw flash image
- `build/idis/idis.map` linker map
- section totals printed after every build

Scope: startup, SoC clock/SysTick/RTC, full board driver set (EEPROM, NOR
flash, RN8209, ESAM, SPI/UART/IIC, relays, GPIO, ADC), all 22 IDIS profiles,
and the complete one-second service loop (average, PQ, events, calendars,
scheduler, single action, monitors, limiter, M-Bus clients, demand, energy,
profiles, push state machine).

Persistence is split by device. Runtime state (clock, energy, demand,
disconnects, PQ, calendars, scripts, push, monitors, limiter, image metadata,
setup, events) lives in the board EEPROM through `board_store_port()`.
Profile records and image blocks live in the external NOR flash through
`board_flash_port()`; the sector store erases only when a written sector
actually changes.

The interrupt vector table covers all 32 peripheral IRQs and dispatches
through `Isr_handle_regsit()`. UART0 to UART5, RTC, PMU, timer and DMA
handlers are present. The PMU handler owns the key input, and SysTick drives
the software timer list used by UART timeouts and relay pulses. The firmware
also initializes the RS485, IR and module UART channels, the LCD, and the ESAM
power/SPI path. The watchdog is fed from the one-second service loop.

RN8209 scaling reads a calibration record from EEPROM offset `0xE000` when
the record magic and all three factors are valid. Blank EEPROM falls back to
the `REAL_K_*_INIT` constants. The legacy `nd_get_index()` resource lookup is
still a stub, so factory calibration parameters beyond the three scale
factors are not read.
