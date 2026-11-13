# IDIS single-phase bring-up image

Bare-metal image for the V85xxP / stategrid single-phase board.

```bash
make -C targets/idis_ip_meter/app
```

Outputs:

- `build/idis.elf` with debug info
- `build/idis.bin` raw flash image
- `build/idis.map` linker map
- section totals printed after every build

Current scope: startup, SoC clock/SysTick, board GPIO, IDIS clock, energy accumulator, one billing profile, one-second loop. Measurement is simulated; RN8209 and EEPROM adapters are the next wiring step.
