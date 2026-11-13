# IDIS single-phase product image

Bare-metal image for the V85xxP / stategrid single-phase board.

```bash
cmake -S targets/idis_ip_meter/app -B build/idis -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/toolchains/arm-none-eabi.cmake"
cmake --build build/idis
```

The app target adds `infra/boards/stategrid_single_phase` as a subdirectory,
builds the board object library, and links it into `idis.elf`. The board's own
`board.elf` is produced by the same build.

Outputs:

- `build/idis/idis.elf` with debug info
- `build/idis/idis.bin` raw flash image
- `build/idis/idis.map` linker map
- section totals printed after every build

Scope: startup, SoC clock/SysTick, full board driver set (EEPROM, RN8209,
ESAM, SPI/UART/IIC, relays), IDIS clock, energy accumulator, billing profile,
and the one-second loop. Profiles, scripts, and energy persist through the
board EEPROM (`board_store_port()`); metering reads the RN8209 through
`board_measurement_read()`.

Calibration is not stored yet: the RN8209 conversion uses the
`REAL_K_*_INIT` constants from `ndvh_rn8209.h`, and the board's
`nd_get_index()` calibration lookup is a stub until the resource store is
wired.
