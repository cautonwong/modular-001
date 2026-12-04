# infra/rtos/rtthread

RT-Thread 原生静态入口。`entry_rtthread.c` 用 `rt_thread_init`（调用方
静态栈 + TCB）和 `rt_sem_init`，在 `active_mask == 0 && rings empty` 时
`rt_sem_take`，否则 `rt_thread_mdelay`，只驱动 `app_poll_once()`。

状态：契约编译（`tests/platform/stubs/include/rtthread.h`）。live 构建与
`dlmodule` 路径为 CI-only / pending fetch。
