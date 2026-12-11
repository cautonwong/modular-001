# 终态

状态：2026-12-07（v0.7 全领域组件化大型 Monorepo 理想终态）。规范文档，与 `ARCHITECTURE.md` 同级。

> 2026-12-10 ADR-0009 已接受：目标架构为 module-only，`component` 是迁移前术语；开发期保持单仓，物理拆仓按 ADR-0009 的触发条件推进。本文中的 `components/` 路径指迁移前现状，目标 module 映射见 ADR-0009。

本文定义 `modular-001`（hfp-3.0）的理想终态形状、七堵承重墙的零成本硬件实现、多 SoC（含双核异构与片上 NPU）、六大 RTOS 与裸机、分层模块加载（Profile S 固定地址双分区加 Profile M 动态隔离模块）、低功耗唤醒与时钟管理约束以及完成判据。本文不记录历史过渡债务，不写迁移任务列表，也不复制 `AGENTS.md` 中的流程规则。

三份根文档分工如下：

- `ENDSTATE.md` 定义全领域组件化 Monorepo 终态目标、核心铁律、资源/功耗/安全硬预算与完成判据。
- `ARCHITECTURE.md` 定义四平面静态装配结构、依赖方向、双核 AMP、片上 NPU、Profile S/M 分层加载、时钟与电源管理机制及代码归属。
- `AGENTS.md` 定义工程协作规则、门禁执行者与角色分工。

一条事实只写在一处。三份文档冲突时先修文档，不按任意一份继续。

## 1. 目标

`modular-001` 是面向全嵌入式领域的可复用组件化大型 C11 Monorepo，覆盖智能计量（国网表、IDIS 表、水气表、法制核分离物联表）、工业能源控制（BMS、PCS、FTU/DTU）、智能边缘诊断（带 NPU 的电弧/非侵入式负荷/振动识别终端）与通信模组等多条产品线。产品线通过声明式配方、Schema 与组件组合扩展，不修改、不复制共享领域与组件层。

终态必须同时满足六条目标：

1. **硬件物理指标绝对优先。** 执行性能（单步 WCET）、低功耗/唤醒与时钟稳定性、掉电安全三项物理指标排在软件抽象之前，直接编码进数据结构、状态机与编译期静态断言。
2. **全领域多产品线、多 SoC（含双核与 NPU）、六大 RTOS 并存，零抽象膨胀。** 支持单核与双核异构（AMP）SoC、带片上 NPU 的智能 MCU，支持裸机以及 **FreeRTOS、ThreadX、Zephyr、RTEMS、uC/OS-III、RT-Thread** 六大 RTOS。一块 PCB 永久对应一个产品目录，严禁 `device_ops`、驱动注册表、`nd_os_port_t` 与共享 `infra/boards/`。
3. **分层部署支持独立升级与法制/安全核隔离。** 无 MPU 的 100 KiB 低端芯片采用 **Profile S**（全静态单镜像，或零 PIC 代价的固定绝对地址双分区）；带 MPU/PMP 的高配芯片采用 **Profile M**（常驻安全核加静态槽位硬件隔离动态模块，原生对接 ThreadX Modules、Zephyr Userspace+LLEXT 与 RT-Thread `dlmodule`）。
4. **承重墙零成本落地。** 完整守住七堵承重墙的架构意图，彻底废除运行时 `nd_allocator_t` 与全员虚表，全部以标准 C11 编译期静态不透明存储、按基数分流的消费者端口与 SoA 10 字节自然对齐 Schema 只读表实现。
5. **一等公民低功耗、唤醒与时钟治理，兼顾存量逐字节兼容。** 休眠投票、局部快速唤醒、多电源域门控（含副核与 NPU 断电）、跨深睡免疫单调时基与存量电表逐字节偏移锁均为平台内建不变量。
6. **可信闭环无断链。** 形式化模型通过 Trace 回放与真实 C 代码闭合，指令级仿真补齐 Host 到 HIL 之间的验证缺口，核心治理脚本收敛在 10 个以内。

受限 MCU 产品线（如 Cortex-M0 智能电表）的 ROM 硬上限为 100 KiB，不靠砍功能换空间；双核、NPU 或 Profile M 产品线按各核闪存、SRAM/TCM 与静态模块槽容量在各自 `product.toml` 声明独立硬预算并执行同等链接期与静态栈门禁。

## 2. 七堵承重墙的零成本嵌入式落地规则

终态完整保留七堵承重墙的架构精神，并结合受限 MCU 与异构多核硬件固化为七条无运行时浪费的确定性规则：

1. **聚合与聚合根。** 领域聚合通过单一事务方法维护不变量，禁止贫血 Setter 与内部子实体引用逃逸。
2. **静态不透明封装。** 公开头导出定长对齐的不透明占位结构体（如 `typedef struct { uint64_t _opaque[N]; } nd_demand_storage_t;`），真实结构体完整藏在 `.c` 内并用 `_Static_assert(sizeof && _Alignof)` 锁死一致。标准 C11 编译器原生阻止外部访问任何内部字段，同时完全掌握编译期尺寸。
3. **编译期静态 User Alloc。** 共享层零 `malloc`、零运行时分配器虚表、零上电 `NULL` 分配失败路径。全部聚合存储、变长缓冲、NPU Tensor Arena 与 Profile M 动态模块槽均在目标端静态声明于 `.bss`、指定 TCM/SRAM 段或链接脚本预留槽中，链接器 `.map` 精确呈现逐子系统 RAM 占用。
4. **消费者定义端口（按实例基数与隔离边界分流）。**
   - **单实例系统/平台能力（基数 = 1，常驻镜像内）。** 采用链接期静态消费者端口：消费者声明纯 `.h` 原型，固件 target 提供 `.c`（LTO 内联，`-fstack-usage` 静态调用图 100% 闭合），Host 单测链接 `fake_*.c`。
   - **真多实例异构能力（基数 >= 2，如多总线、双存储介质、多通信链路）。** 采用极简 Flash `const` 函数指针表加 `void *ctx`（单端口 1 到 4 个语义方法）。
   - **跨分区/跨动态模块边界（Profile S 固定分区与 Profile M 隔离模块）。** 统一收口到 Schema 生成的只追加版本化纯 POD 服务 ABI 表（`nd_mod_abi_v1_t`），常驻核内部指针永不逃逸到扩展模块。
5. **组合根唯一连线与极薄边界。** 只有 `targets/<product_line>/<product>/` 能看见全部层并完成实例化与连线，单核装配代码不超过 1,500 LOC；严禁把可复用协议对象模型或业务规则囤积进 target。
6. **共享层零可变全局，组合根模块化静态 `.bss`。** `domains/` 与 `components/` 严格保持 0 可变全局、100% 可重入与多实例安全。顶层组合根内部按子域拆分为独立 `wiring_*.c`，以文件私有 `static` 声明 `.bss` 存储并按指针注入组件。
7. **有界上下文与 SoA 10 字节自然对齐 Schema 表。** `domains/<domain>/` 严格隔离限界上下文。所有协议对象键（OAD、DI、OBIS、Modbus、CANopen）、核间 IPC POD、模块 ABI 与持久化块统一在按 module 拆分的 `modules/*/schemas/` 单源声明。构建期生成并列 SoA 只读表（4 字节对齐 `uint32_t` 升序键数组加 6 字节 2B 对齐 `nd_obj_meta_t` 元数据数组，合计精确 10 字节/项，0 Cortex-M0 非对齐惩罚、0 裸指针地址），经单一 8 到 12 大类调度引擎调用强类型领域聚合接口，复杂状态对象走显式 `ND_KIND_CUSTOM` 小表。

## 3. 多核、NPU、六大 RTOS、分层模块加载与低功耗/时钟约束

### 3.1 分层部署与模块加载（Profile S 与 Profile M）

- **Profile S（全静态，支持可选固定绝对地址双分区）。** 面向 100 KiB 无 MPU 低端芯片，不做地址无关 PIC 重定位，零 GOT 寄存器损耗。需要法制计量核与应用分离升级时，由链接脚本按固定绝对地址切分常驻分区 A（在钉死地址 `.resident_abi_table` 导出只读服务表）与可升级分区 B（按绝对地址编译链接、带 Ed25519 签名与防回滚头直接 XIP 运行）。无 MPU 芯片明确声明仅提供签名与链接期边界，不声称运行时硬件内存故障隔离。
- **Profile M（常驻核加硬件 MPU/PMP 隔离动态模块）。** 面向带 MPU/PMP 的 Cortex-M4/M7/M33/M55 与 RISC-V 芯片，原生对接 **ThreadX Modules**（PIC/PID + MPU + `txm_module_kernel_call_dispatcher`）、**Zephyr Userspace + LLEXT**（MPU + `k_syscall` + 可加载扩展）与 **RT-Thread `dlmodule`**。模块经 Ed25519、ABI 版本与防回滚验签后装入 `product.toml` 预留的 MPU 对齐静态槽位；跨系统调用强制校指针区间与 Capability ACL，单模块越界或崩溃仅重启该模块，常驻计量与保护核零受累。

### 3.2 双核异构 SoC（AMP）架构规则

- **一核一镜像，独立预算。** 双核 SoC 在同一个 PCB target 下拆分为 `core0/`（通信、复杂协议、NPU 或 Profile M 动态模块）与 `core1/`（硬实时计量、保护跳闸与低功耗守护），各自拥有独立链接脚本、独立 `.elf`、独立 ROM/RAM/栈预算，两核可运行不同 RTOS 或裸机。
- **核间零共享可变领域对象。** 跨核交互一律经 `components/ipc/` 的静态 POD 无锁共享 SRAM SPSC 环加硬件 Mailbox/IPCC 门铃中断完成；Schema 生成缓存行对齐消息结构，带 D-Cache 的核显式执行 `DMB`/`DSB` 与 Cache 清理/失效。

### 3.3 片上 NPU 协同规则

- **模型即签名静态资产。** 量化模型附带 Ed25519 签名、防回滚计数与张量 Schema 哈希，驻留 Flash `.rodata` 或独立 A/B 模型分区。
- **静态 Tensor Arena 与非阻塞异步推理。** Tensor 工作区在 `wiring_ai.c` 中按 16 字节对齐静态声明于 SRAM/TCM（零动态堆）。推理经 `components/ai/` 与 `infra/drivers/npu/<npu>/` 按非阻塞状态机执行（`IDLE -> PREPROCESS -> DMA_SUBMIT -> WAIT_NPU_IRQ -> POSTPROCESS`），`domains/` 只消费强类型推理事件并保持 fail-safe 硬保护兜底。

### 3.4 六大 RTOS 并存规则（零 `nd_os_port_t`）

- 终态原生支持裸机以及 **FreeRTOS、ThreadX、Zephyr、RTEMS、uC/OS-III、RT-Thread** 六大 RTOS。
- `app_core.c` 保持零 OS 头文件侵入，只暴露 `app_init()` 与 `app_poll_once()`。各 target（或双核中的各核）按需编写 30 到 50 行原生静态入口 `entry_{baremetal,freertos,threadx,zephyr,rtems,ucos3,rtthread}.c`，由 `product.toml` 在构建期选定，零 `nd_os_port_t` 抽象层、零目录复制。

### 3.5 低功耗、唤醒与时钟管理规则

- **四态 `power_fsm` 与 `active_mask` 休眠投票。** 顶层 `power_fsm` 统一管理 `RUN_FULL`、`RUN_LOW_POWER`、`BROWNOUT_SAVING`（LVD 掉电瞬间立即关断 NPU、副核、射频与背光时钟，仅原子追加写入 `<= 128 B` `brownout_delta_t`，编译期 `_Static_assert` 锁定耗时 `<= 50% BOARD_HOLDUP_MS`）与 `SLEEP / DEEP_SLEEP / STANDBY`。各异步状态机与活跃动态模块在 `app_core` 维护 32 位 `active_mask`，仅当 `active_mask == 0` 且事件环为空时允许进入深睡或 RTOS Tickless Idle。
- **确定性唤醒与局部快速唤醒。** 唤醒源锁存为 `wakeup_reason_t`。电池态周期事件走局部唤醒路径（保持 PLL 与 NPU 关闭，低速内部时钟下 `<= 1 ms` 完成校验回睡）。
- **时钟树与免疫跳变的单调时基。** `board/clock_power.c` 静配高频/低频/电池三档时钟与 Flash 等待周期；全部超时依赖 32.768 kHz LSE 驱动的 LPTIM 单调时基（免疫深睡、DFS 动态调频与校时跳变）；CSS/LSE 失振自动回退内部 RC 并上报 `EVT_CLOCK_FAULT`。

## 4. 终态目录（全领域组件化大型 Monorepo）

```text
modular-001/
  ARCHITECTURE.md
  AGENTS.md
  ENDSTATE.md
  README.md
  ci.sh
  cmake/
  domains/                         # 平面 1：跨产品线纯 C11 领域上下文（Static Opaque + 0 全局）
    common/                        # 定点数、日历、CRC、SPSC 环、power_fsm、clock_timebase 契约
    metering/                      # 计量领域：电能账本、滑窗需量、费率、冻结、水气累积
    power_control/                 # 能源与控制：继电器负控、保护联锁、BMS/PCS 控制、AI 决策策略
    telemetry/                     # 通用遥测：事件去抖、告警、历史采样环、时钟/电源故障事件
  components/                      # 平面 2：跨领域协议、对象族、IPC、AI 壳、模块 ABI 与异步存储（0 全局）
    protocol/
      schemas/                     # OAD / DI / OBIS / Modbus / CANopen / IPC / 模块 ABI / 持久化唯一源
      dl698/  dl645/  dlms/        # 计量协议引擎（零 IO、SoA 10B 表、全量 libFuzzer）
      modbus/ iec104/ canopen/     # 工业控制与能源协议组件
    profiles/                      # 可复用行业对象模型（stategrid_single、idis_pack3、bms_j1939 等）
    ipc/                           # 双核 AMP 静态 POD 无锁共享内存 SPSC 环与 Mailbox 契约
    ai/                            # 非阻塞 NPU 推理调度壳与模型签名头校验（零 SDK 侵入）
    mod_abi/                       # Profile S 固定分区向量表与 Profile M 动态模块验签/Capability/POD ABI
    storage/                       # 异步非阻塞 byte/sector/journal/snapshot 引擎
    security/                      # 协议安全状态机、防重放与 Ed25519 验签策略
    services/                      # 跨领域服务（push、mbus、maintenance、ota_block）
  infra/                           # 平面 3：静态硬件与六大 RTOS 具体胶水（零 device_ops、零 boards/）
    soc/<vendor>/<soc>/            # 单/双核/NPU SoC 原语（时钟/DFS、电源域、MPU/PMP、IPCC、DMA、WDT、LVD）
    drivers/<class>/<chip>/        # 非阻塞器件驱动（rn8209、mx25、eeprom、esam、afe、npu/ethos_u 等）
    rtos/<rtos>/                   # 具体 RTOS 胶水：freertos、threadx(含 Modules)、zephyr(含 Userspace/LLEXT)、rtems、ucos3、rtthread(含 dlmodule)
    third_party/<vendor>/<lib>/    # 原样上游库（CMSIS、六大 RTOS 内核、TFLM/NPU 运行时、加密库）
  targets/                         # 平面 4：按产品线组织的组合根（1 PCB = 1 目录）
    host/                          # 主机全功能仿真与 fuzz 入口
    <product_line>/                # 例如 metering/、energy_control/、edge_ai/、comm/
      <product>/
        product.toml               # 唯一配方：Profile S/M、SoC、核配置、RTOS 入口、模块槽与硬预算
        board/                     # 该 PCB 专属引脚、时钟树/电源域、MPU/共享内存分区与 BOARD_HOLDUP_MS
        app/                       # 单核产品：wiring_*.c + app_core.c + entry_{baremetal,<rtos>}.c
        core0/  core1/             # 双核产品替代 app/：每核独立 wiring_*.c、app_core.c、entry_<mode>.c 与链接脚本
        modules/                   # Profile M 产品的独立动态模块源码与签名清单（可选）
        models/                    # 带 NPU 产品的版本化量化模型资产与签名清单（可选）
        legacy_compat/             # 仅存量产品保留的遗留字节兼容层
        acceptance/                # 产品级验收用例
  tests/                           # 单元测试、Schema 契约测试、libFuzzer 语料与 Renode 脚本
  formal/                          # CBMC 源码证明、TLA+ 模型与 C Trace 回放夹具
  tools/                           # 顶层 <=10 个入口；检查器在 tools/checks/，生成器在 tools/generators/，共享库在 tools/lib/
  docs/                            # ADR、设计记录与操作指南
```

终态不存在以下路径或形态：

- `application/`、`nidavellir/`、`infra/kernel/`、`infra/boards/`。
- `nd_allocator_t`、`device_ops`、驱动注册表、`nd_os_port_t`、跨核共享可变领域指针、无边界动态 `malloc` 模块加载。
- `nd_get`、`nd_set`、`nd_action`、`resource_map_698`、`CommTab` 等弱类型查找接口。
- 裸机与 RTOS 各自复制整套业务与 board 代码的孪生目录，以及脱离清单手工维护的 IAR/VS 工程。
- 80 个以上的零散正则检查脚本与历史债务白名单。

## 5. 终态产品线矩阵

终态按 `targets/<product_line>/<product>/` 管理真实可构建、可仿真、可验收的产品，支持 Profile S 与 Profile M 两档部署：

| 产品线 | 产品装配根 | 部署形态 / SoC / RTOS 组合 | 核心复用组件与硬预算 |
| --- | --- | --- | --- |
| 计量 (`metering`) | `targets/metering/stategrid_single/` | Profile S（支持固定地址双分区）/ V85xxP / 裸机 | `domains/metering` + `dl698`/`dl645`（SoA 10B 表）+ `profiles/stategrid_single`；ROM < 100 KiB，RAM+栈 <= 80% |
| 计量 (`metering`) | `targets/metering/idis_single/` | Profile S / V85xxP 或新 SoC / 单目录切裸机与 FreeRTOS | `domains/metering` + 完整 `dlms` + `profiles/idis_pack3`；四镜像 ROM < 100 KiB，零目录复制 |
| 能源控制 (`energy_control`) | `targets/energy_control/<prod>/` | Profile M 或双核 AMP / Core0 ThreadX(Modules) 或 Zephyr(Userspace) 或 RTEMS，Core1 裸机或 uC/OS-III | `domains/power_control`、`telemetry`、`components/ipc`、`mod_abi`、`storage`、`modbus`/`canopen` |
| 智能边缘 (`edge_ai`) | `targets/edge_ai/<prod>/` | Profile M + 双核 + 片上 NPU / Core0 RT-Thread(`dlmodule`) 或 Zephyr(LLEXT)，Core1 裸机 | `components/ai`、`ipc`、`mod_abi`、`domains/power_control`；静态 Tensor Arena 与模块槽，NPU 异步推理 |
| 通信模组 (`comm`) | `targets/comm/<prod>/` | Profile S 或 M / 通信专用 SoC / ThreadX 或 RT-Thread 或 FreeRTOS 或裸机 | `domains/common`、`components/protocol`、`security`、`services/ota_block` |

扩展约束：

- 终态至少验证 3 个不同 SoC 家族、多 RTOS 矩阵（支持裸机加 FreeRTOS、ThreadX、Zephyr、RTEMS、uC/OS-III、RT-Thread）以及 Profile S 固定地址分区与 Profile M MPU 隔离模块各一条真实路径。
- ESAM 完整双向认证与 DLMS 端到端接线必须在终态闭合。
- 仓库不保留无真实构建目标的空产品清单。

## 6. 终态资源、功耗、实时性与安全硬预算

| 指标类别 | 终态硬阈值 | 强制执行者 |
| --- | --- | --- |
| ROM 占用 | 100 KiB 级表计全镜像 load span < 100 KiB；双核/NPU/Profile M 逐核与逐模块槽严守 `product.toml` 上限 | 链接脚本断言加 `tools/check_elf_budgets.py` |
| RAM、静态栈、Arena 与模块槽 | 每核静态 `.data`/`.bss`（含 Tensor Arena 与静态模块 RAM 槽）加完整调用图最坏栈 <= RAM 80%，栈余量 >= 20% | `-fstack-usage` 加 `tools/check_elf_budgets.py` |
| 单步实时性（WCET） | RTC 单次事件最坏执行时间 <= 2 ms，禁止阻塞式 Flash 擦写或同步忙等 NPU | Renode 指令周期门禁 |
| 掉电保存窗口 | `brownout_delta_t` 最坏页写时间 <= `BOARD_HOLDUP_MS` 的 50%（掉电瞬间关停 NPU/副核/高耗外设） | 编译期 `_Static_assert` + Renode 断电回归 + HIL 实测 |
| 低功耗、唤醒与时钟 | 休眠微安电流、局部唤醒耗时（<= 1 ms 档位）与 LSE/LPTIM 跨深睡单调性达标 | Renode 时钟/休眠验证 + HIL 电流/示波器实测 |
| 封装与隔离 | 共享层 0 可变全局；0 动态堆分配；0 外部字段泄漏；0 跨核共享指针；Profile M 模块越界仅触发单模块隔离 | 标准 C11 不透明占位 + `-Werror=unused-result` + ELF 符号检查 + Renode MPU 负例 |
| 固件、模型与模块安全 | A/B 固件、NPU 模型与动态模块均做 Ed25519 验签加 ABI 版本与防回滚校验；硬件 ESAM 认证；零明文密钥 | Bootloader/模块验签测试 + CBMC + HIL ESAM 回归 |

## 7. 终态可信交付流水线

唯一入口为 `./ci.sh`，按五级串联门禁执行，核心工具总数不超过 10 个：

1. **G1 构建图、编译器与 Schema 原生门禁。** 构建系统 `PRIVATE` 可见性强制四平面单向依赖、产品线隔离与双核/模块边界；多架构严格 `-Werror` 拦截转换、遮蔽、未用返回值与死代码；`hx schema hfp-bundle verify` 锁死 SoA 10B 协议表、IPC POD、模块 ABI 与持久化偏移零漂移。
2. **G2 CBMC 源码符号验证加 libFuzzer 连续模糊测试。** CBMC 作为唯一 C 源码级有界证明引擎（覆盖 A-XDR、698/645 边界、异步存储、掉电头、核间 SPSC 与模块 ABI 指针区间校验），配自动化变异负例防假绿。libFuzzer 在 ASan/UBSan 下持续模糊测试全部协议解析器、ESAM、模型头、模块头与恢复器。
3. **G3 TLA+ 模型检验加 C Trace 回放。** TLC 穷举块传输、脉冲日志、双槽快照、并发 Profile、双核 IPC 握手与 `power_fsm` 休眠/掉电抢占，自动导出 Trace 驱动真实 C 实现逐状态比对，彻底闭合模型与代码断链。
4. **G4 全程序 ELF/栈预算门禁加 Renode 多核/MPU 指令级仿真。** `check_elf_budgets.py` 逐核、逐分区与逐模块槽强制 ROM、RAM、Tensor Arena 与完整调用图最坏栈预算；Renode 加载真实 `.elf` 验证目标对齐、WCET <= 2 ms、LPTIM 跨休眠单调性、WDT、Profile S 固定地址跳转、Profile M MPU 越界故障隔离与任意字节虚拟断电恢复。
5. **G5 自动化 HIL 真机台架（每夜与发布门禁）。** 实测真实断电保持电容余量、电池微安休眠电流、局部唤醒延时、时钟切换与 LSE 失振回退、真 ESAM 认证、NPU 真片推理耗时与硬件看门狗；未跑 HIL 的物理项永标 `pending`。

## 8. 语言演进路线

- **当前主线（零成本静态 C11）。** 100% 兼容 GCC、Clang 与 IAR 等多厂商嵌入式工具链，凭借 `nd_*_storage_t` 静态不透明占位、基数分流端口与 SoA 10B Schema 表实现零运行时开销。
- **下一代演进轨（Rust `no_std`）。** 新产品线允许统一 LLVM 工具链时，可平滑将 `domains/` 与 `components/` 演进至 Rust `no_std`（搭配 RTIC/Embassy），由编译器原生提供所有权、Trait 单态化、`Send`/`Sync` 中断与多核并发安全及 Kani 源码有界证明。

## 9. 完成判据

1. 干净检出执行 `./ci.sh` 退出码为 0，G1 至 G4 全部通过且零跳过。
2. 所有产品（含双核各核与模块槽）严守 `product.toml` 的 ROM、RAM、Tensor Arena 与静态栈预算（100 KiB 级表计 ROM < 100 KiB，RAM 加完整调用图最坏栈 <= 80%，栈余量 >= 20%）。
3. 单核 target 自身装配代码不超过 1,500 LOC，零裸机/RTOS 孪生目录复制，零 `nd_allocator_t`、零 `device_ops`、零 `nd_os_port_t`、零 `CommTab`/`nd_get` 残留。
4. 全部 SoA 10B 协议表、IPC 消息、模块 ABI 与持久化偏移由 `schemas/` 单一生成并通过 `hx schema hfp-bundle verify` 与 Golden 字节回归。
5. CBMC 含负例变异回归全绿；libFuzzer 覆盖协议、ESAM、模型头、模块头与恢复路径且零崩溃；TLA+ Trace 回放与真实 C 实现 100% 一致。
6. Renode 运行真实 `.elf` 通过单步 WCET <= 2 ms、WDT、休眠唤醒时基连续性、Profile S 固定地址跳转、Profile M MPU 越界拦截与任意字节虚拟断电恢复验收。
7. 至少 3 个 SoC 家族与多 RTOS（裸机及六大 RTOS 演进矩阵）具备可构建与冒烟证据；ESAM 认证与 DLMS 端到端接线闭合。
8. 发布前 HIL 真机台架出具完整物理证据包，涵盖掉电保持余量、微安休眠电流、局部唤醒、时钟容错、真 ESAM 与看门狗实测。
9. `tools/` 顶层可执行入口（`find tools -maxdepth 1 -type f \( -name '*.py' -o -name '*.sh' \)`）不超过 10 个：`ci_matrix.py`、`product_manifest.py`、`check_elf_budgets.py`、`check_legacy_symbols.py`、`check_formal.sh`、`check_formal_negatives.sh`、`run_renode.py`、`check_doc_evidence.py`、`generate_status_report.py`、`clean_clone_check.py`。其余检查器在 `tools/checks/`、生成器在 `tools/generators/`、共享库在 `tools/lib/`；Schema 生成与校验由 `.local/linux-x86_64/bin/hx` 承担。三份根文档与三张终态蓝图口径 100% 一致。

## 10. 明确不做

- 不做微服务或无隔离/无界堆动态插件加载。无 MPU 低端芯片（Profile S）不做 PIC 地址无关动态加载（仅允许固定绝对地址签名分区）；仅带 MPU/PMP 的高配芯片（Profile M）启用静态槽位硬件隔离动态模块。
- 不做 `device_ops`、驱动注册表、`nd_os_port_t` 或共享 `infra/boards/` 抽象层；一块 PCB 永久对应一个产品目录。
- 不在双核之间共享可变领域对象或跨核锁，不在硬实时路径中同步阻塞等待 Flash 擦写或 NPU 推理。
- 不为不透明封装而引入运行时 `nd_allocator_t` 或 `malloc`，也不通过复制整个 target 目录回避 RTOS 切换。
- 不把几十个单实例字段读写塞进运行时函数指针虚表，不手写数百分支巨型 `switch`，也不保留无类型 `CommTab`。
- 不维护脱离生产 C 代码的孤立数学证明或重复双引擎玩具验证，不靠 Host 仿真 pass 冒充硬件实时性与微安功耗达标。

## 11. 文档关系

- 四平面架构、双核/NPU、Profile S/M 模块加载、六大 RTOS 与低功耗时钟设计：`ARCHITECTURE.md`
- 工程协作规则与角色分工：`AGENTS.md`
- 架构蓝图（图 1）：`docs/architecture/diagrams/hfp_3_0_endstate_blueprint_v0_2_editable.svg`
- 运行时、掉电数据面、低功耗与安全全景（图 2）：`docs/architecture/diagrams/hfp_3_0_runtime_data_security_v0_2_editable.svg`
- 可信交付闭环与验证全景（图 3）：`docs/architecture/diagrams/hfp_3_0_trusted_delivery_pipeline_v0_2_editable.svg`
