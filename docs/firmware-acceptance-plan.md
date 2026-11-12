# 整机固件孪生 acceptance 测试方案

日期：2026-11-12
状态：调研中，方案会随证据更新。

## 目标

在 `modular-001` 内建立一组 acceptance 测试，以 Linux 上的整机固件孪生
`firmware_sim` 为被测对象，从外部观察启动、调度、业务周期和持久化结果。
测试要能在本机重复运行，不依赖 IAR、真实表计或硬件在环设备。

## 完成谓词

- 一条命令能构建 `firmware_sim` 并跑完整 acceptance 套件。
- 用例只通过外部契约观察被测系统：进程退出码、trace、EEPROM/flash 镜像、
  以及后续要补的 LCD/继电器/通信捕获文件。
- 至少覆盖：冷启动与复位计数、RTC 秒推进、跨重启持久化、一次业务周期。
- 每个用例有独立的镜像目录，不共享 `backupfiles/` 状态。
- 方案、场景表、失败注入和已知盲区落盘到本文件及 `docs/firmware-sim.md`。

## 当前资产

- `tests/sim/sim_main.c`：MAP_32BIT 低 4 GiB 内存、真实 `create_instance`、
  真实 `baremetal_instance_entry_main`、文件后端 EEPROM/flash。
- `tests/sim/sim_trace.c`：每周期时间/trace、报文、filter、应用阶段日志。
- `tests/sim/sim_devices.c`：EEPROM 65535 字节、flash 8388607 字节，擦除值 0xFF。
- `tests/sim/sim_stubs.c`：MCU/板级入口的空实现，计量芯片返回零值。
- `tools/firmware_sim_manifest.py`：从 IAR `.ewp` 派生 172 个可移植源文件。
- `tests/CMakeLists.txt`：`firmware_sim` 目标和 3 周期 ctest 冒烟。

## 已知边界

- 没有 UART/PLC/红外报文注入，DL698/645 组帧和 mapper 请求路径未覆盖。
- 存储 pipeline `pl_resource_manager` 没有记录消息可消费。
- 停电/上电状态机、ESAM、LCD 段码、继电器反馈、计量脉冲都没有真实模型。
- 主机 `struct tm` 布局与 ARM newlib 不同，mbase 持久化字节不能当作 ARM 镜像。
- `instance->ms` 由孪生注入，固件自身没有推进它。

## 待调研

- `/home/edge/test-platform` 的 acceptance 组织方式、夹具、报告和 CI 约定。
- 可复用的场景 DSL、数据驱动格式和失败产物约定。
- 本仓库最小可断言的场景集合，以及需要先补的孪生观测面。

## 过程记录

- 2026-11-12：整机孪生已可启动并跑完 3600 个模拟秒；开始 acceptance 方案调研。
