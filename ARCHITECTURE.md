# 架构

状态：2026-12-07（v0.7 全领域组件化大型 Monorepo 理想架构）。

> 2026-12-10 ADR-0009 已接受：目标架构为 module-only，`component` 是迁移前术语；开发期保持单仓，物理拆仓按 ADR-0009 的触发条件推进。本文中的 `components/` 路径指迁移前现状，目标 module 映射见 ADR-0009。
本文定义 `modular-001`（hfp-3.0）的四平面静态装配结构、依赖方向、静态不透明存储、基数分流消费者端口、SoA 10 字节自然对齐 Schema 表、Profile S 固定地址双分区与 Profile M 动态隔离模块、双核异构（AMP）与片上 NPU 边界、六大 RTOS 组织方式以及低功耗/唤醒与时钟管理机制。终态目标与完成判据见 `ENDSTATE.md`，流程规则与角色分工见 `AGENTS.md`。

## 1. 四平面静态装配与多产品线结构

仓库面向全嵌入式领域（计量、能源控制、智能边缘 AI、通信模组等多条产品线），按四个正交平面在编译期静态装配：

```text
product = domains (纯领域) + components (协议/SoA表/对象族/IPC/AI壳/模块ABI/存储) + infra (多SoC/双核/NPU驱动/六大RTOS胶水) + targets/<line>/<product> (1 PCB 唯一组合根)
```

四平面依赖严格单向无环，由构建系统（CMake `PRIVATE` 目标可见性或 Cargo Crate 依赖）原生强制，不依赖正则扫描脚本。

| 平面 | 目录 | 允许依赖 | 严格禁止依赖 |
| --- | --- | --- | --- |
| 平面 1：领域上下文 | `domains/` | `domains/`、C11 独立头文件 | `components/`、`infra/`、`targets/` |
| 平面 2：可复用组件 | `components/` | `domains/`、`components/` | `infra/`、`targets/` |
| 平面 3：静态基础设施 | `infra/` | `infra/`、`infra/third_party/` | `domains/`、`components/`、`targets/` |
| 平面 4：多产品线组合根 | `targets/<line>/<product>/` | `domains/`、`components/`、`infra/` | 任何其他产品 target |

```mermaid
flowchart TB
  TGT["targets/<product_line>/<product>/ (1 PCB = 1 目录 · Profile S 或 M · 单核 app/ 或双核 core0+1)"]
  COMP["components/ (protocol/schemas · profiles · ipc · ai · mod_abi · storage · security · services)"]
  DOM["domains/ (common · metering · power_control · telemetry · power_fsm)"]
  INFRA["infra/ (soc/<v>/<soc> · drivers/<cls>/<chip> · rtos/{freertos,threadx,zephyr,rtems,ucos3,rtthread})"]
  TP["infra/third_party/ (CMSIS · 六大 RTOS 内核 · NPU 运行时 · Crypto)"]

  TGT --> COMP
  TGT --> DOM
  TGT --> INFRA
  COMP --> DOM
  INFRA --> TP
```

关键边界规则：

- `infra/` 与 `domains/`、`components/` 完全正交，互不 include，彻底消灭传递循环依赖。
- **一块 PCB 永久对应一个产品。** 板级引脚、时钟树/电源域配置、MPU/共享内存分区与 `BOARD_HOLDUP_MS` 归属 `targets/<product_line>/<product>/board/`，不设共享 `infra/boards/`，不做 `board_ops`。
- **多 SoC、六大 RTOS 与多产品线隔离。** 不同产品线按 `targets/<product_line>/<product>/` 隔离，禁止跨产品互引；各 target 自由组合不同 SoC（单核、双核、带 NPU）与不同运行态（裸机、FreeRTOS、ThreadX、Zephyr、RTEMS、uC/OS-III、RT-Thread）。
- `components/profiles/` 承载跨芯片、跨 RTOS 复用的行业对象模型，绝不复制到具体产品目录。

## 2. 静态不透明存储与模块化组合根

### 2.1 静态不透明 User Alloc（零运行时 `nd_allocator_t`）

全部可复用领域聚合与组件通过定长不透明占位结构体对外暴露尺寸与对齐，将真实成员完全藏于 `.c` 中：

```c
/* 公开头 */
typedef struct nd_demand nd_demand_t;
typedef struct { uint64_t _opaque[ND_DEMAND_STORAGE_WORDS]; } nd_demand_storage_t;
nd_demand_t *nd_demand_init(nd_demand_storage_t *storage, const nd_demand_config_t *cfg);

/* .c 内部 */
_Static_assert(sizeof(struct nd_demand) <= sizeof(nd_demand_storage_t), "storage too small");
_Static_assert(_Alignof(struct nd_demand) <= _Alignof(nd_demand_storage_t), "align mismatch");
```

- 外部代码无法在 C 语法层面访问任何内部字段，无需外部语法扫描脚本即可 100% 满足墙 2。
- 调用方在 `.bss`（或指定 SRAM/TCM 段）编译期静态声明存储、变长缓冲、NPU Tensor Arena 与模块槽，彻底消灭运行时分配器与死代码 `destroy()`。

### 2.2 组合根模块化静态 `.bss`

`domains/` 与 `components/` 严格保持 0 可变全局。顶层组合根内部按子域拆分为独立装配单元（`wiring_metering.c`、`wiring_comm.c`、`wiring_storage.c`、`wiring_ai.c`、`wiring_ipc.c`、`wiring_mod.c`），保持链接器 `.map` 逐子系统内存分账清晰，并避免 Cortex-M0 大偏移寻址指令膨胀。

## 3. 消费者定义端口的分流规则

消费者拥有自己的端口头文件，依赖方向严格向内，按基数与隔离边界选择实现形态：

| 边界类型 | 典型场景 | 端口实现形态 | 工程收益 |
| --- | --- | --- | --- |
| 基数 = 1（常驻镜像内唯一） | LPTIM 单调时钟、WDT、单颗 ESAM、电源域与时钟切换、单颗 NPU 提交 | 链接期静态消费者端口：消费者声明纯 `.h` 原型，固件 target 提供 `.c`，Host 单测链接 `fake_*.c` | 零虚表 ROM、LTO 内联、`-fstack-usage` 静态调用图 100% 闭合 |
| 基数 >= 2（单核内异构多实例） | 多条 SPI/I2C/CAN 总线、EEPROM 加 NOR 双介质、UART/IR/PLC 多链路 | 极简 Flash `const` 操作表加 `void *ctx`（1 到 4 个语义方法） | 支持真实运行时多实例并发，严禁几十项字段读写的巨型虚表 |
| 跨独立分区 / 动态模块边界 | Profile S 固定地址扩展分区、Profile M MPU 隔离动态模块 | `components/mod_abi/` 声明的只追加版本化纯 POD 服务 ABI 表（固定地址表或 Syscall 派发） | 支撑独立编译升级与法制核冻结，零内部指针逃逸 |

## 4. Schema 驱动的 SoA 10 字节自然对齐只读表

`modules/*/schemas/` 是协议对象、持久化布局、核间 IPC POD 与模块 ABI 的编译期唯一事实源（按 module 拆根，不再有全局 schema 根）（芯片运行时绝不解析 YAML）。`hx schema hfp-bundle` 生成：

1. **SoA 10 字节自然对齐只读对象表（适配 Cortex-M0 无非对齐访存约束）。**
   - 并列双数组驻留 Flash `.rodata`：4 字节自然对齐升序键表 `static const uint32_t k_keys[N]`（4 B/项）加 2 字节自然对齐元数据表 `static const nd_obj_meta_t k_meta[N]`（6 B/项：`arg_or_fn` 2B、`wire_type` 1B、`perm_sec` 1B、`kind` 1B、`sub_id` 1B），合计严格 10 B/项，零 `packed` 惩罚、零 RAM 地址。
   - 统一调度引擎（约 1 到 1.5 KiB）集中完成 O(log N) 二分查找、权限与 ESAM 安全等级校验、按 8 到 12 个数据源大类（`ND_KIND_ENERGY`、`ND_KIND_DEMAND`、`ND_KIND_PARAM_U32` 等）调用强类型领域聚合接口，以及统一序列化编码；仅约 20% 的复杂状态对象（如 RSD 检索、多步 Action）走显式 `ND_KIND_CUSTOM` 小表。
2. **版本化持久化与 IPC/模块 ABI 布局。** 自动生成 `_Static_assert(sizeof && offsetof)`、版本迁移编解码与合规单测向量。

## 5. 分层模块加载（Profile S / Profile M）、双核 AMP 与片上 NPU

### 5.1 Profile S 固定绝对地址双分区与 Profile M 硬件隔离动态模块

- **Profile S（100 KiB 无 MPU 低端芯片，零 PIC 代价）。** 默认全静态单镜像；若产品需要法制计量核与应用独立升级，链接脚本划分固定绝对地址常驻分区 A（固定地址段 `.resident_abi_table` 导出 `nd_resident_abi_v1_t`）与绝对地址扩展分区 B（头部带 Ed25519 签名、ABI 版本与防回滚计数，启动验签后直接 XIP 运行）。
- **Profile M（带 MPU/PMP 的高配芯片，运行时硬件隔离）。** 常驻安全核负责 RTOS、驱动、法制计量、保护与模块管理；动态模块在 `targets/<line>/<prod>/modules/` 独立编译（ThreadX Modules `-fPIC -msingle-pic-base`、Zephyr LLEXT 可重定位 ELF 或 RT-Thread `dlmodule`）并经 Ed25519 与 ABI 验签后装入 `product.toml` 预留的静态 MPU 对齐槽位。跨边界调用经 `txm_module_kernel_call_dispatcher` 或 Zephyr `k_syscall` 执行模块 RAM 指针区间校验与 Capability ACL；模块触发 MemManage/BusFault 仅停止或重启单模块，常驻核零受累。

### 5.2 双核异构（AMP）拓扑

- 同一块双核 PCB 仍在唯一目录 `targets/<line>/<product>/` 下管理：`board/` 存共享引脚、时钟树、电源域与共享 SRAM 符号；`core0/` 与 `core1/` 各自产出独立 `.elf` 与独立 ROM/RAM/栈预算，可分别运行不同 RTOS 或裸机。
- 跨核通信走 `components/ipc/` 的静态 POD 无锁共享内存 SPSC 环加硬件 Mailbox/IPCC 门铃中断，显式执行 `DMB`/`DSB` 与 D-Cache 维护，严禁跨核共享可变领域指针。

### 5.3 片上 NPU 异步推理边界

- 量化模型放 `targets/<line>/<product>/models/`，附带 Ed25519 签名与张量 Schema 哈希；Tensor Arena 在 `wiring_ai.c` 中 16 字节对齐静态声明于 SRAM/TCM。
- 推理经 `components/ai/` 与 `infra/drivers/npu/<npu>/` 按非阻塞 DMA+IRQ 状态机推进，领域层仅收强类型推理结果并保持 fail-safe 保护兜底。

## 6. 六大 RTOS 极薄入口、低功耗唤醒与时钟管理

1. **六大 RTOS 与裸机无抽象层接入。** `app_core.c` 只暴露无 OS 依赖的 `app_init()`、`app_post_from_isr()` 与 `app_poll_once()`（单步 WCET <= 2 ms）。裸机及 **FreeRTOS、ThreadX、Zephyr、RTEMS、uC/OS-III、RT-Thread** 各自经 30 到 50 行原生静态 `entry_<mode>.c` 驱动；入口与配置放拥有它的 target，契约编译放 `tests/platform/rtos/<rtos>/`，`infra/rtos/` 只留 README 与可选的 `overrides/`，零 `nd_os_port_t`。
2. **四态 `power_fsm` 与 `active_mask` 休眠投票。** 异步存储、ESAM、通信、NPU、副核与活跃动态模块在 `app_core` 维护 32 位 `active_mask`；全零且环空时准许进入 WFI/Deep Sleep/Tickless Idle（双核与 NPU 先关断对应电源域）。
3. **局部快速唤醒与 LSE/LPTIM 单调时基。** 唤醒原因锁存为 `wakeup_reason_t`，电池周期唤醒不开 PLL/NPU 且 `<= 1 ms` 回睡；32.768 kHz LSE 驱动的 LPTIM 单调时基免疫深睡、DFS 动态调频与校时跳变，CSS/LSE 失振自动切内部 RC 并上报 `EVT_CLOCK_FAULT`。
4. **两层掉电安全存储。** LVD 低压中断触发 `power_fsm -> BROWNOUT_SAVING`，瞬间关断 NPU/副核/射频/背光，仅原子追加写入 `<= 128 B` `brownout_delta_t`（`_Static_assert <= 50% BOARD_HOLDUP_MS`）；双槽快照与 Profile Ring 仅在市电期异步落盘。

## 7. 新代码放哪

| 要加的东西 | 放哪 | 入口与约束 |
| --- | --- | --- |
| 跨产品业务规则、聚合、状态机、`power_fsm` | `domains/<domain>/` | Static Opaque 占位头加纯状态转移，0 全局 |
| 协议帧引擎、Schema（生成 SoA 10B 表）与行业对象族 | `components/protocol/`、`components/profiles/` | 零 IO、0 全局、配 libFuzzer 入口 |
| 双核 IPC、NPU 推理壳、模块 ABI、异步存储、安全 | `components/<ipc\|ai\|mod_abi\|storage\|security\|services>/` | Static Opaque + 0 全局，无阻塞调用 |
| 单/双核/NPU SoC 原语（含 MPU/PMP、时钟、电源域） | `infra/soc/<vendor>/<soc>/` | 最小寄存器与中断封装，不感知业务 |
| 外设与 NPU 器件驱动 | `infra/drivers/<class>/<chip>/` | 非阻塞状态机，零 `device_ops` 注册表 |
| 六大 RTOS 胶水（含 ThreadX Modules / Zephyr Userspace / dlmodule） | `targets/<line>/<product>/{app,core0}/`、`tests/`；内核 `infra/third_party/<rtos>/`；补丁 `infra/rtos/overrides/` | 具体胶水，绝不定义共享 `nd_os_port_t` |
| 产品专属 PCB 硬件、时钟树、电源域、MPU 分区与保持窗 | `targets/<line>/<product>/board/` | 1 PCB = 1 目录，绝不共享或复制 |
| 产品装配、多 RTOS 入口、可选动态模块与模型资产 | `targets/<line>/<product>/{app,core0,core1,modules,models}/` | `wiring_*.c`（静态 `.bss`/TCM/槽位）+ `entry_<mode>.c` |

## 8. 验证入口与文档索引

- 唯一验证入口为 `./ci.sh`（G1 至 G4 全自动执行，每夜与发布接入 G5 HIL 台架），详细门禁与完成判据见 `ENDSTATE.md` 第 6、7、9 节，协作规则见 `AGENTS.md`。
- 架构蓝图（图 1）：`docs/architecture/diagrams/hfp_3_0_endstate_blueprint_v0_2_editable.svg`
- 运行时、掉电数据面、低功耗与安全全景（图 2）：`docs/architecture/diagrams/hfp_3_0_runtime_data_security_v0_2_editable.svg`
- 可信交付闭环与验证全景（图 3）：`docs/architecture/diagrams/hfp_3_0_trusted_delivery_pipeline_v0_2_editable.svg`
- 架构决策记录：`docs/adr/`
