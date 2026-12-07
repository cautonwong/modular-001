# infra/rtos/threadx

ThreadX 原生静态入口。`entry_threadx.c` 在 `tx_application_define()` 中
`tx_semaphore_create` + `tx_thread_create`（调用方静态栈），线程循环在
`active_mask == 0 && rings empty` 时 `tx_semaphore_get`，然后
`tx_thread_sleep`，只驱动 `app_poll_once()`。

状态：`tests/platform` 用 STM32U5 + 外部 ThreadX 6.4.3 checkout 做 live
构建。`TX_KERNEL_ENTER` 走 `_tx_initialize_kernel_enter`。
