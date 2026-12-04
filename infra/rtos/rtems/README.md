# infra/rtos/rtems

RTEMS Classic API 入口。`entry_rtems.c` 用 `rtems_task_create` /
`rtems_semaphore_create` 创建任务和信号量，在 `active_mask == 0 &&
rings empty` 时 `rtems_semaphore_obtain`，然后
`rtems_task_wake_after`，只驱动 `app_poll_once()`。

状态：契约编译（`tests/platform/stubs/include/rtems.h`）。RTEMS 没有逐任务
静态栈创建 API；产品 target 需在 `CONFIGURE_TASK_STACK_ALLOCATOR` 中给出
静态栈分配器。live 构建为 CI-only / pending fetch。
