# infra/rtos/freertos

FreeRTOS 的具体实现/胶水目录，不是共享抽象层。

- 上游内核在外部 checkout，`FREERTOS_KERNEL_DIR` 指向它。
- `entry_freertos.c` 是 <= 60 行的原生静态入口模板：`xTaskCreateStatic`
  创建任务，`active_mask == 0 && rings empty` 时进入 WFI，随后
  `vTaskDelay` 让出 CPU，主循环只调用 `app_poll_once()`。
- `app_core.h` 由组合根提供（消费者定义接口）；本目录不定义
  `nd_os_port_t`，不提供通用 mutex/thread wrapper。
- 状态：`tests/platform` 用 MCXN947 + FreeRTOS 做 live 构建；
  `targets/metering/idis_single` 仍是 V8500 + FreeRTOS 的产品入口。
