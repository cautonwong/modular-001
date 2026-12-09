# infra/rtos/ucos3

uC/OS-III 3.08.02 native static entry. `entry_ucos3.c` calls `OSInit`, creates
the caller-owned `OS_TCB` + static `CPU_STK` with `OSTaskCreate`, creates the
wake semaphore with `OSSemCreate`, pends on it when `active_mask == 0` and the
rings are empty, and otherwise calls `OSTimeDlyHMSM`; it only drives
`app_poll_once()`.

## Live kernel

The kernel itself is a checkout outside git. Extract the local archive and
point the platform matrix at it:

```
tar -xzf uC-OS3-3.08.02.tar.gz -C /tmp/ucos3
UCOS3_KERNEL_DIR=/tmp/ucos3/uC-OS3-3.08.02 \
    python3 tools/generators/build_soc_matrix.py --strict
```

`tests/platform` builds `stm32u5_ucos3.elf` from `Source/*.c`, the ARMv7-M GNU
port (`Ports/ARM-Cortex-M/ARMv7-M`, valid on the Cortex-M33) and this
directory. The image links the real `OSInit`, `OSStart`, `OSTaskCreate`,
`OSSemCreate` and `OSSemPend`, which `tools/checks/check_soc_elf.py` checks
with `--rtos ucos3`; the native-API stub under `tests/platform/stubs` is not on
its include path.

## Port shim

uC/OS-III expects uC/CPU to provide `cpu_core.h`. `cpu_core.h` here is the
whole replacement: scalar types, `CPU_SR_Save`/`CPU_SR_Restore` over PRIMASK,
the critical-section macros, the DWT timestamp read and the SysTick/SCB
register aliases. `port_shim.c` adds `CPU_CntLeadZeros`. `os_cfg.h` and
`app_cfg/os_cfg_app.h` select tasks, idle task and semaphores only.

No vendor source is committed: point `UCOS3_KERNEL_DIR` at a checkout, the
same external-source pattern as `FREERTOS_KERNEL_DIR` / `THREADX_KERNEL_DIR`.
