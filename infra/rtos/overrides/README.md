# infra/rtos/overrides

可选的 RTOS 源码覆盖/补丁目录。每个 RTOS 一个子目录，只放 patch 或替换
文件；不放 RTOS 入口、任务接线、配置或 module loader。

补丁必须注明来源、适用内核版本和理由。默认内核仍来自
`FREERTOS_KERNEL_DIR`、`THREADX_KERNEL_DIR`、`UCOS3_KERNEL_DIR` 等外部
checkout。除 README 外没有覆盖文件时保持本目录为空。
