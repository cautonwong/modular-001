# ADR-0011: 终态 v0.8 修订（守住国网 100 KiB 红线、两层 C11 常量表并退役 `hx` / RTEMS / Renode）

- 状态：Accepted
- 日期：2026-12-21
- 基线 HEAD：`f4e87a9c`
- 替代与修订：替代 ADR-0008（退役国网 191 KiB 妥协下限）；修订 [ENDSTATE.md](../../ENDSTATE.md)、[ARCHITECTURE.md](../../ARCHITECTURE.md) 与 [ADR-0010](0010-idis-profile-data-driven.md) 的代码生成依赖口径
- 执行规格：[endstate-v08-master-execution-spec.md](../design/endstate-v08-master-execution-spec.md)

## 1. 背景与实测证据

2026-12-21 对 `HEAD @ f4e87a9c` 的实测审计暴露出四项制约终态落地的根本问题：

1. **国网单相表 `191,652 B` ROM 并非物理不可压缩，而是被 D2 91 文件冻结墙锁住的遗留膨胀。**
   使用 `arm-none-eabi-nm` 与 `arm-none-eabi-addr2line` 拆解 `build/stategrid_single-port-bindings.elf`：
   - 全部干净架构层加上双协议引擎与运行库合计仅约 **`50 KiB`**（`domains/` `1,878 B`、`components/` 其他 `2,904 B`、`infra/` `5,364 B`、`components/protocol/` `13,632 B`、`components/profiles/stategrid_single/` `19,876 B`、`libc`/`libgcc` `6,978 B`）。
   - `targets/metering/stategrid_single/` 遗留代码独占 **`119,564 B`（61.0%）**，另有约 `25.8 KiB` 未归属 `.rodata`。最大项包括 `dl645_object_port.c`（`17,032 B`）、`stategrid_meter_entry.c`（`14,784 B`）、`map_698_set/`（`7,050 B`）、`map_698_action/`（`5,828 B`）、`ctl_11_read05.c` 等 645 读代码（约 `9,500 B`）、`event_engine.c`（`5,588 B`）、`display.c`（`5,156 B`）、`esam_pro.c`（`4,214 B`）、`resource_tool.c`（`3,852 B`）与 `nd698_core.c`（`3,744 B`）。
   - 同仓库对比：`idis_single_baremetal_poll` 完整承载 DLMS/COSEM、22 Profile、245 对象、日历、费率、需量、PQ、断合闸、限流、Push、M-Bus 与升级，仅需 **`88,352 B`（`86.3 KiB`）**。国网单相表通过合并 645/698 后端并替换遗留引擎，物理上完全可以压进 `< 100 KiB`（`102,400 B`）。
2. **D2 91 文件冻结原本只是防膨胀护栏，却被误当作业务约束。** 业务真正要求的是“语义等价（169 行验收矩阵全绿）+ 存量 EEPROM `0x450A+3`（172 B）与 `0xC000` 快照逐字节兼容”，从未要求保留 91 个遗留文件本身。
3. **外部 Rust 代码生成器 `hx` 成本高、覆盖窄且无非 C 消费方。**
   实测 `hx` 仅生成 10 个 C 头文件/常量表，消费者 100% 为本仓 C 代码与 C 单测；却引入了独立外部 `eureka` 仓库、`rustc 1.100.1`、二进制 SHA-256 锁定、`schema.lock` 与 6 条 CI 门禁，且无法覆盖 IDIS P0 到 P2 与国网元数据表，导致仓库同时维护 `hx` 与多套 Python 生成器。
4. **纯平铺数据表无法表达需要编排多个领域方法的特殊协议 ID，且 RTEMS / Renode 缺乏真实产品需求与芯片模型。**
   - 约 20% 的特殊协议 ID（校时回滚、结算捕获、安全联锁拉合闸）需要事务化编排多个领域方法，必须由显式强类型 C 编排函数承载，而非硬塞进配置表。
   - RTEMS 在本仓无产品消费者，V85xxP/RN8615/RNC406 在 Renode 上游无外设模型，长期导致 `status.json` 挂起 `pending_tool`。

## 2. 架构决策

1. **不妥协 100 KiB 硬红线。** 国网单相表与 IDIS 单相表统一执行 `< 100 KiB`（`102,400 B`）ROM 硬上限与 `<= 80%` RAM 加最坏栈上限，退役 ADR-0008 的 191 KiB 妥协下限。
2. **将 D2 从“91 文件静态冻结”改为“语义等价加单调减重”。** 只要 169 行验收矩阵（143 `@case`）与 172 B EEPROM 字节兼容全绿，允许自由重构、合并或整文件删除 `targets/metering/stategrid_single/` 下的遗留代码，只禁新增遗留文件或净增遗留行数。
3. **确立两层静态分发并退役外部 `hx` 强依赖。**
   - **常规 80%**：直接编写标准 C11 `static const` 紧凑结构体数组或 X-宏，以 `_Static_assert` 与 C 单元测试（`ctest`）强制校验升序、唯一性、Flash 偏移不重叠与 golden 字节，零外部生成器依赖。
   - **特殊 20%**：表项只填紧凑 `op_id` 枚举，经直接 `switch (op_id)` 调用 `components/services/` 中协议无关的领域编排用例函数，零函数指针，645、698 与 DLMS 共享编排实现。
   - 仅保留面向非 C 外部产物的仓库内轻量 Python 脚本（如产测 `NDRG` 注册表导出、SDK 文档与测试报告生成）。
4. **从终态与 CI 矩阵中移除 RTEMS 与 Renode。** RTOS 必选矩阵收敛为裸机加 5 个已实构建主流 RTOS（FreeRTOS、ThreadX、uC/OS-III、RT-Thread、Zephyr）；验证流水线统一对齐为 `G1` 到 `G5`，消除 `ENDSTATE.md` 与 `status.json` 的门禁编号错位。
5. **收口核心平台与可选能力档位边界。** Profile M 动态模块、片上真 NPU 与 `comm` 产品线定义为按真实立项激活的可选档位；IDIS 补齐 ESAM/DLMS 端到端接线并将 `app/` 压至 `<= 1,500 LOC`。

## 3. 后果与风险控制

- **正面后果**：国网与 IDIS 共享统一的 `< 100 KiB` 物理标准与两层静态分发模式；GCC/Clang/IAR 构建链彻底摆脱外部 Rust `hx` 二进制；`status.json` 在 G1 到 G4 达成零 `deferred`、零 `pending_tool`。
- **主要风险与防线**：拆除国网 91 个遗留文件期间若发生细微协议或持久化回退，可能破坏存量电表兼容性。防线是**分波推进 + 每波独立本地提交 + 每波全量回归 169 行验收矩阵、`check_legacy_compat.py`、ELF 预算（只降不升）与形式化证明**；任何一步破坏验收或 EEPROM 字节兼容立即回退该波并定位根因。
