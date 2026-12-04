# infra/soc/st/stm32u5

Minimal register-level STM32U5 (Cortex-M33) primitives: clock tree and DFS,
power-domain gating, ARMv8-M MPU, LPTIM1 monotonic timebase, IWDG, LVD,
GPDMA1 one-shot copy, and startup/linker. Register addresses follow the
STM32U575 CMSIS non-secure aliases.

Status: compile and link verified by the platform matrix (`tests/platform`)
for `-mcpu=cortex-m33`. No STM32U5 board is attached in this environment, so
hardware behaviour (PLL lock, LPTIM counting, IWDG timing) is **pending HIL**;
the Renode smoke also skips until a Renode board model and `dotnet` exist.
Do not claim physical measurements.
