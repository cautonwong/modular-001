# infra/third_party/threadx

ThreadX 6.4.3 upstream kernel, not committed. Point `THREADX_KERNEL_DIR` at a
checkout containing `common/`, `ports/cortex_m33/gnu/` and `LICENSE.txt`.
The platform matrix (`tests/platform`) builds the STM32U5 ThreadX image from
that checkout; a missing checkout skips the live image and the contract
compile of the other four RTOS entries still runs.
