# infra/rtos/zephyr

Zephyr 原生静态入口。`entry_zephyr.c` 用 `K_THREAD_DEFINE` 静态线程和
`K_SEM_DEFINE` 静态信号量；线程在 `active_mask == 0 && rings empty` 时
`k_sem_take`，否则 `k_sleep`，只驱动 `app_poll_once()`。

状态：本地无 Zephyr 构建环境，`tests/platform` 用
`tests/platform/stubs/include/zephyr/kernel.h` 做契约编译；live 构建为
CI-only / pending fetch。
