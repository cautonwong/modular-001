# infra/third_party/ucos3

Micrium uC/OS-III 3.08.02 upstream kernel, not committed. Extract the local
archive (for example `/tmp/ucos3`) and point `UCOS3_KERNEL_DIR` at the
`uC-OS3-3.08.02` directory containing `Source/`, `Ports/` and `Cfg/`.
`tests/platform` then builds the live `stm32u5_ucos3.elf`; without the
checkout the image is skipped and the contract compile of the entry still
runs.
