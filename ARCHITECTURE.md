# 架构

状态：2026-12-21（v0.8 全领域模块化 C11 Monorepo 架构）。与 `ENDSTATE.md` 同级。

本文定义 `modular-001`（hfp-3.0）的四平面静态装配结构、静态不透明存储、基数分流消费者端口、两层静态分发（直接 C11 `static const` 紧凑表加显式领域编排）、部署档位（Profile S 与可选 Profile M）、双核 AMP、五大 RTOS 与裸机薄入口以及低功耗与掉电安全机制。终态目标与完成判据见 `ENDSTATE.md`，工程协作规则见 `AGENTS.md`。

仓库采用 `module-only` 逻辑边界，由 `modules/*/module.cmake` 定义全部模块、单元与依赖。物理目录中的 `components/` 承载共享协议、服务、存储与安全模块，依赖检查统一以模块描述符为准。

## 1. 四平面静态装配与多产品线结构

仓库按四个正交平面在编译期静态装配：

```text
product = domains (纯领域) + components (协议/C11常量表/领域编排服务/IPC/存储/安全) + infra (多SoC/板外驱动/RTOS补丁) + targets/<line>/<product> (1 PCB 唯一组合根)
```

四平面依赖严格单向无环，由构建可见性与模块边界门禁共同强制：

| 平面 | 目录 | 允许依赖 | 严格禁止依赖 |
| --- | --- | --- | --- |
| 平面 1：领域上下文 | `domains/` | `domains/`、C11 独立头文件 | `components/`、`infra/`、`targets/` |
| 平面 2：共享模块 | `components/` | `domains/`、`components/` | `infra/`、`targets/` |
| 平面 3：静态基础设施 | `infra/` | `infra/`、`infra/third_party/` | `domains/`、`components/`、`targets/` |
| 平面 4：产品组合根 | `targets/<line>/<product>/` | `domains/`、`components/`、`infra/` | 任何其他产品 target |

```mermaid
flowchart TB
  TGT["targets/<product_line>/<product>/ (1 PCB = 1 目录 · 单核 app/ 或双核 core0+1)"]
  COMP["components/ (protocol · profiles · services · storage · security · ipc · ai · mod_abi)"]
  DOM["domains/ (common · metering · power_control · telemetry · power_fsm)"]
  INFRA["infra/ (soc/<v>/<soc> · drivers/<cls>/<chip> · rtos/overrides)"]
  TP["infra/third_party/ (CMSIS · 外部五种主流 RTOS 内核 checkout)"]

  TGT --> COMP
  TGT --> DOM
  TGT --> INFRA
  COMP --> DOM
  INFRA --> TP
```

关键边界规则：

- `infra/` 与 `domains/`、`components/` 完全正交，互不 include，消除传递循环依赖。
- **一块 PCB 永久对应一个产品。** 板级引脚、时钟树、存储几何与 `BOARD_HOLDUP_MS` 归属 `targets/<product_line>/<product>/board/`，不设共享 `infra/boards/`，不做 `board_ops`。
- **多 SoC 与五大 RTOS 隔离。** 不同产品线按 `targets/<product_line>/<product>/` 隔离，禁止跨产品互引；各 target 自由组合不同 SoC（Cortex-M0、Cortex-M33、RV32）与不同运行态（裸机、FreeRTOS、ThreadX、uC/OS-III、RT-Thread、Zephyr）。
- `components/profiles/` 与 `components/services/` 承载跨芯片、跨 RTOS 复用的行业对象模型与业务编排，不把协议对象模型囤积在产品 target 内。

## 2. 静态不透明存储与模块化组合根

### 2.1 静态不透明 User Alloc（零运行时 `nd_allocator_t`）

全部可复用领域聚合与组件通过定长不透明占位结构体对外暴露尺寸与对齐，将真实成员完全藏于 `.c` 中：

```c
/* 公开头 */
typedef struct nd_demand nd_demand_t;
typedef union {
    uint64_t align;
    uint8_t bytes[ND_DEMAND_STORAGE_BYTES];
} nd_demand_storage_t;
nd_demand_t *nd_demand_init(nd_demand_storage_t *storage, const nd_demand_config_t *cfg);

/* .c 内部 */
_Static_assert(sizeof(struct nd_demand) <= sizeof(nd_demand_storage_t), "storage too small");
_Static_assert(_Alignof(struct nd_demand) <= _Alignof(nd_demand_storage_t), "align mismatch");
```

- 外部代码无法在 C 语法层面访问任何内部字段，由编译器原生守住封装边界。
- 调用方在 `.bss` 或指定 SRAM/TCM 段静态声明全部存储与缓冲，彻底消灭运行时分配器与 `destroy()`。

### 2.2 组合根模块化静态 `.bss`

`domains/` 与 `components/` 严格保持 0 可变全局。顶层组合根内部按子域拆分为独立装配单元（`wiring_metering.c`、`wiring_comm.c`、`wiring_storage.c`、`wiring_power.c`、`wiring_state.c` 等），保持单核 `app/` 不超过 `1,500 LOC`，并让链接器 `.map` 清晰呈现逐子系统内存分账。

## 3. 消费者定义端口的分流规则

消费者拥有自己的端口头文件，依赖方向严格向内，按实例基数与隔离边界选择实现形态：

| 边界类型 | 典型场景 | 端口实现形态 | 工程收益 |
| --- | --- | --- | --- |
| 基数 = 1（常驻镜像内唯一） | LPTIM 单调时钟、WDT、单颗 ESAM、电源域与时钟切换、唯一 COSEM 分发器 | 链接期静态消费者端口：消费者声明纯 `.h` 原型，固件 target 提供 `.c`，Host 单测链接 `fake_*.c` | 零虚表 ROM、LTO 内联、`-fcallgraph-info=su` 静态调用图 100% 闭合 |
| 基数 >= 2（单核内异构多实例） | 多条 SPI/I2C 总线、EEPROM 加 NOR 双介质、UART/IR/PLC 多链路 | 极简 Flash `const` 操作表加 `void *ctx`（1 到 4 个语义方法） | 支持多实例并发，禁止几十项字段读写的巨型虚表 |
| 跨独立分区或动态模块边界 | Profile S 固定地址扩展分区、可选 Profile M 隔离模块 | `components/mod_abi/` 声明的只追加版本化纯 POD 服务 ABI 表 | 支撑独立编译升级与法制核冻结，零内部指针逃逸 |

## 4. 两层静态分发（直接 C11 常量表加显式领域编排）

协议对象映射与持久化布局直接以标准 C11 代码为唯一事实源，不强依赖外部 Rust `hx` 编译器或复杂 YAML DSL。分发严格分为两层，且全程零函数指针：

### 4.1 第一层：常规 80% 走直接 C11 `static const` 紧凑表或 X-宏

- 键（OAD、DI、OBIS、Modbus）直接定义在紧凑 `static const` 结构体数组或单一 X-宏清单中（驻留 Flash `.rodata`，具体行宽按 Cortex-M0 对齐与 ROM 实测选择 8 到 16 B 紧凑结构或并列 SoA 10B 数组）。
- 8 到 12 个通用族处理器按二分查找或小表遍历完成权限校验、字段读写、scaler/unit 与 A-XDR/698/645 编解码。
- 有序性、键唯一性、Flash 区间不重叠、容量 envelope 与存量 172 B EEPROM 字节兼容，全部由编译期 `_Static_assert` 与毫秒级运行的 C 单元测试（`ctest`）强制校验，GCC、Clang 与 IAR 原生零依赖编译。

### 4.2 第二层：按需启用的显式编排（`ND_KIND_OP` / `nd_svc_*` 当前尚未施工）

- **正式定调（2026-12-28，基线 `a13f39d3`）**：`ND_KIND_OP` 与 `nd_svc_*` 当前**代码 0 命中、尚未施工**，仅保留为按需启用的目标态设计；不得在文档或验收中宣称已实现。现行跨聚合编排位于 `components/services/`（`metering`、`time_format`、`block_transfer`、`push`、`maintenance`、`mbus`、`ota_verify`）与各 target 组合根 `wiring_*.c` / `app_core.c`。口径详见 [docs/design/context-map.md](docs/design/context-map.md)。
- 未来只有在出现真实可复用的跨协议编排用例（例如校时回滚、结算捕获、继电器联锁同时服务 645/698/DLMS）时，才按需启用 `uint8_t`/`uint16_t` `op_id` 加直接 `switch (op_id)` 的静态编排，不在常量表里塞函数指针，也不在配置里造脚本解释器。
- 启用时必须同步补齐 `components/services/` 领域编排函数、静态调用图闭合证据与门禁绑定，并更新本文、`ENDSTATE.md` 与上下文图。

仅当存在真实非 C 外部消费者（例如产测工具需要的二进制 `NDRG` 注册表，或离线 SDK Markdown API 文档）时，才在 `tools/generators/` 保留轻量 Python 导出脚本。

## 5. 部署档位、双核 AMP 与可选片上 NPU

### 5.1 Profile S（核心）与 Profile M（可选档位）

- **Profile S（100 KiB 无 MPU 芯片，零 PIC 代价）。** 默认全静态单镜像；需要法制计量核与应用独立升级时，链接脚本按固定绝对地址划分常驻分区 A（`.resident_abi_table` 导出 `nd_resident_abi_v1_t`）与绝对地址扩展分区 B（带 Ed25519 签名、ABI 版本与防回滚计数，验签后直接 XIP 运行）。
- **Profile M（可选档位，带 MPU/PMP 硬件隔离）。** 仅在带 MPU/PMP 的产品明确立项需要热插拔模块时启用，对接 ThreadX Modules、Zephyr LLEXT 或 RT-Thread `dlmodule`，装入 `product.toml` 预留的静态 MPU 对齐槽位，跨边界强制校验指针区间与 Capability ACL。

### 5.2 双核异构（AMP）拓扑

- 双核 PCB 仍在唯一目录 `targets/<line>/<product>/` 下管理：`board/` 存共享引脚、时钟树与共享 SRAM 符号；`core0/` 与 `core1/` 各自产出独立 `.elf` 与独立 ROM/RAM/栈预算，可分别运行不同 RTOS 或裸机。
- 跨核通信走 `components/ipc/` 的静态 POD 无锁共享内存 SPSC 环加硬件 Mailbox/IPCC 门铃中断，显式执行内存屏障与 Cache 维护，严禁跨核共享可变领域指针。

### 5.3 片上 NPU 异步推理边界（可选档位）

- 有真实片上 NPU 产品立项时，量化模型放 `targets/<line>/<product>/models/` 并附带 Ed25519 签名与校验哈希；16 字节对齐 Tensor Arena 静态声明于 SRAM/TCM。
- 推理经 `components/ai/` 与 `infra/drivers/npu/<npu>/` 按非阻塞 DMA+IRQ 状态机推进，领域层仅收强类型结果并保持 fail-safe 保护兜底。

## 6. 五大 RTOS 极薄入口、低功耗唤醒与掉电安全

1. **五大 RTOS 与裸机无抽象层接入。** `app_core.c` 只暴露无 OS 依赖的 `app_init()`、`app_core_tick_from_isr()`、`app_core_post_from_isr()`、`app_poll_once()` 与 `app_core_can_sleep()`。裸机及 **FreeRTOS、ThreadX、uC/OS-III、RT-Thread、Zephyr** 各自经 30 到 50 行原生静态 `entry_<runtime>.c` 驱动，入口与配置放 target，契约编译放 `tests/platform/rtos/<rtos>/`，`infra/rtos/` 只留 README 与可选 `overrides/`，零 `nd_os_port_t`。
2. **四态 `power_fsm` 与 `active_mask` 休眠投票。** 异步存储、ESAM、通信、IPC 等在 `app_core` 维护 32 位 `active_mask`，全零且事件环空时才允许进入 WFI、Deep Sleep 或 Tickless Idle。
3. **局部快速唤醒与 LSE/LPTIM 单调时基。** 唤醒原因锁存为 `wakeup_reason_t`，电池周期唤醒不开 PLL 且目标 `<= 1 ms` 回睡；32.768 kHz LSE 驱动的 LPTIM 单调时基免疫深睡、调频与校时跳变，CSS/LSE 失振自动切内部 RC 并上报 `EVT_CLOCK_FAULT`。
4. **两层掉电安全存储。** LVD 中断触发 `power_fsm -> BROWNOUT_SAVING`，瞬间关断高耗外设，仅原子追加写入 `<= 128 B` `brownout_delta_t`（`_Static_assert <= 50% BOARD_HOLDUP_MS`）；双槽快照与 Profile Ring 仅在市电期异步落盘。存量国网电表必须保持 EEPROM `0x450A+3`（172 B `legacy_energy_record_t`）与 `0xC000` 双槽快照逐字节兼容。

## 7. 新代码放哪

| 要加的东西 | 放哪 | 入口与约束 |
| --- | --- | --- |
| 跨产品业务规则、聚合、状态机、`power_fsm` | `domains/<domain>/` | 静态不透明头加纯状态转移，0 全局 |
| 协议帧引擎与行业对象族（直接 C11 紧凑表） | `components/protocol/`、`components/profiles/` | 零 IO、0 全局、配 C 表不变式单测与 libFuzzer |
| 跨聚合业务编排用例（供 645/698/DLMS 共享 `op_id` 调用） | `components/services/` | 协议无关、静态不透明、0 全局 |
| 双核 IPC、NPU 壳、模块 ABI、异步存储、安全 | `components/<ipc\|ai\|mod_abi\|storage\|security>/` | 静态不透明、0 全局、无阻塞调用 |
| 单/双核 SoC 原语（时钟、电源域、MPU/PMP、WDT、LVD） | `infra/soc/<vendor>/<soc>/` | 最小寄存器与中断封装，不感知业务 |
| 外设器件驱动 | `infra/drivers/<class>/<chip>/` | 非阻塞状态机，零 `device_ops` 注册表 |
| 五大 RTOS 入口与配置 | `targets/<line>/<product>/{app,core0}/`、`tests/platform/`；补丁 `infra/rtos/overrides/` | 具体原生胶水，绝不定义共享 `nd_os_port_t` |
| 产品专属 PCB 引脚、时钟树、存储几何与保持窗 | `targets/<line>/<product>/board/` | 1 PCB = 1 目录，绝不共享 `infra/boards/` |
| 产品装配与多 RTOS 入口 | `targets/<line>/<product>/{app,core0,core1}/` | `wiring_*.c` 加 `entry_<runtime>.c`，单核 `app <= 1,500 LOC` |

## 8. 验证入口与文档索引

- 唯一验证入口为 `./ci.sh`（`G1` 到 `G4` 全自动执行，发布与每夜接入 `G5` HIL 真机台架），完成判据见 [ENDSTATE.md](ENDSTATE.md)。
- 终态 v0.8 架构决策与执行规格：[ADR-0011](docs/adr/0011-endstate-v08-100k-c11-tables.md)、[endstate-v08-master-execution-spec.md](docs/design/endstate-v08-master-execution-spec.md)。
- SDK 入口与测试报告：[docs/sdk/README.md](docs/sdk/README.md)、[sample-projects-test-report.md](docs/sdk/sample-projects-test-report.md)。
