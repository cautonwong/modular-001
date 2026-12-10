# infra/rtos

RTOS 内核来自环境 checkout（`FREERTOS_KERNEL_DIR`、`THREADX_KERNEL_DIR`、
`UCOS3_KERNEL_DIR`），不放进版本库。本目录不提供 RTOS 入口、任务接线、
配置或 module loader；这些属于拥有它们的 target 或测试。

- 产品入口、静态任务存储和 runtime 选择放 `targets/<line>/<product>/`
  （例如 `targets/metering/idis_single/app/entry_freertos.c`）。
- 契约编译和 glue 测试放 `tests/platform/rtos/<rtos>/` 与
  `tests/unit/rtos/<rtos>/`。
- 需要给某个 RTOS 源码打补丁或覆盖时，放 `overrides/<rtos>/`，并在该目录
  README 写明来源、适用内核版本和理由；见 `overrides/README.md`。
- 本目录不定义共享 `nd_os_port_t`，不被 domains/components include。共享
  业务代码只使用消费者定义的端口；RTOS API 只出现在 targets 和 tests。

见 `docs/platform-layout.md`。
