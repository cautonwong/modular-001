# infra/soc/nxp/mcxn947

Minimal register-level NXP MCXN947 (Cortex-M33) primitives: AHB/slow clock
tree and DFS, SPC power/retention gating, ARMv8-M MPU, LPTMR0 monotonic
timebase, WWDT0, LVD, eDMA0 one-shot copy, and startup/linker. Addresses are
the MCXN947 CMSIS non-secure aliases.

Status: compile and link verified by the platform matrix (`tests/platform`)
for `-mcpu=cortex-m33`. No MCXN947 board is attached in this environment, so
hardware behaviour is **pending HIL**. LPTMR is clocked by the on-chip 32 kHz
LPO in this minimal package; a product board with an external crystal
overrides `nd_mcxn947_lptim_is_lse`. Renode has no MCXN947 model here.
Do not claim physical measurements.
