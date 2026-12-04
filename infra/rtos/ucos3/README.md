# infra/rtos/ucos3

uC/OS-III 原生静态入口。`entry_ucos3.c` 用调用方 `OS_TCB` + 静态
`CPU_STK` 调 `OSTaskCreate`，`OSSemCreate` 建信号量，在
`active_mask == 0 && rings empty` 时 `OSSemPend`，否则
`OSTimeDlyHMSM`，只驱动 `app_poll_once()`。

状态：契约编译（`tests/platform/stubs/include/os.h`）。live 构建为
CI-only / pending fetch。
