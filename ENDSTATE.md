# 终态

状态：2026-12-21（v0.8 全领域模块化 C11 Monorepo 终态）。规范文档，与 `ARCHITECTURE.md` 同级。

本文定义 `modular-001`（hfp-3.0）的终态形状、七堵承重墙的零成本嵌入式落地规则、多 SoC 与五种主流 RTOS 并存结构、分层部署（Profile S 与可选 Profile M）、低功耗与掉电安全硬约束以及完成判据。本文不记录历史过渡债务，不写迁移任务列表，也不复制 `AGENTS.md` 中的协作流程。

仓库按 `module-only` 模型组织逻辑边界，由 `modules/*/module.cmake` 声明全部模块与单元。当前物理目录中的 `components/` 保留为共享模块承载目录，逻辑边界与依赖规则以模块描述符为准。

三份根文档分工如下：

- `ENDSTATE.md` 定义终态目标、核心铁律、资源与安全硬预算、可选能力档位及完成判据。
- `ARCHITECTURE.md` 定义四平面静态装配结构、两层静态分发、双核 AMP、低功耗与时钟机制及代码归属。
- `AGENTS.md` 定义工程协作规则与提交约束。

一条事实只写在一处。三份文档冲突时先修文档，不按任意一份继续。

## 1. 目标

`modular-001` 是面向智能计量、工业能源控制与边缘 AI 的可复用模块化 C11 Monorepo。产品通过声明式 `product.toml`、C11 编译期常量表与共享模块组合扩展，不复制共享领域与协议层。

终态必须同时满足六条目标：

1. **硬件物理指标绝对优先。** 执行性能（单步 WCET）、低功耗唤醒与时钟稳定性、掉电安全三项物理指标排在软件抽象之前，直接编码进数据结构、状态机与编译期静态断言。
2. **受限表计 100 KiB 硬红线不妥协。** 包括国网单相表（DL/T 645 与 DL/T 698 双协议）与 IDIS 单相表（DLMS/COSEM）在内的 100 KiB 级 Cortex-M0 计量产品，全镜像 ROM load span 必须严格低于 `100 KiB`（`102,400 B`），静态 RAM 加最坏调用图栈不超过 `80%`，不靠妥协预算或保留冗余遗留代码换空间。
3. **多 SoC 与五大主流 RTOS 并存，零抽象膨胀。** 支持单核与双核异构（AMP）SoC，支持裸机以及 **FreeRTOS、ThreadX、uC/OS-III、RT-Thread、Zephyr** 五种主流 RTOS。一块 PCB 永久对应一个产品目录，严禁 `device_ops`、驱动注册表、`nd_os_port_t` 与共享 `infra/boards/`。
4. **承重墙零成本落地，且不绑定外部代码生成器。** 完整守住七堵承重墙的架构意图，彻底废除运行时 `nd_allocator_t` 与全员虚表。常规对象映射直接使用标准 C11 `static const` 紧凑结构体数组或 X-宏，有序性、唯一性与边界由 `_Static_assert` 和 C 单元测试锁死，不强依赖外部 Rust `hx` 工具链。
5. **业务语义等价加存量字节兼容，取代历史文件冻结。** 存量产品不以“锁定旧文件不许改”为目标，而以“业务验收矩阵全绿、存量 EEPROM/Flash 逐字节兼容、ROM 向 `< 100 KiB` 收敛”为唯一契约。
6. **核心终态与可选能力档位分离，验证闭环诚实无断链。** 验证统一收敛为 `G1` 到 `G5` 五级门禁，不再要求指令级模拟器 Renode。Profile M 动态隔离模块、片上真 NPU 驱动与通信模组产品线作为可选能力档位，按真实硬件与产品立项激活，不阻塞计量平台终态签收。

双核、NPU 或 Profile M 产品线按各核闪存、SRAM/TCM 与静态模块槽容量在各自 `product.toml` 声明独立硬预算，并执行同等链接期与静态栈门禁。

## 2. 七堵承重墙的零成本嵌入式落地规则

1. **聚合与聚合根。** 领域聚合通过单一事务方法维护不变量，禁止贫血 Setter 与内部子实体引用逃逸。
2. **静态不透明封装。** 公开头导出定长对齐的不透明占位联合体或结构体（如 `nd_demand_storage_t`），真实结构体完整藏在 `.c` 内并用 `_Static_assert(sizeof && _Alignof)` 锁死一致。C11 编译器原生阻止外部访问任何内部字段，同时完全掌握编译期尺寸。
3. **编译期静态 User Alloc。** 共享层零 `malloc`、零运行时分配器虚表、零上电 `NULL` 分配失败路径。全部聚合存储、变长缓冲、Tensor Arena 与模块槽均在目标端静态声明于 `.bss`、指定 SRAM/TCM 段或链接脚本预留槽中，链接器 `.map` 精确呈现逐子系统 RAM 占用。
4. **消费者定义端口按基数与隔离边界分流。**
   - 单实例系统或平台能力（基数等于 1，常驻镜像内）采用链接期静态消费者端口。消费者声明纯 `.h` 原型，固件 target 提供 `.c` 实现（LTO 内联，`-fstack-usage` 静态调用图闭合），Host 单测链接 `fake_*.c`。
   - 真多实例异构能力（基数大于等于 2，如多总线、双存储介质、多通信链路）采用极简 Flash `const` 函数指针表加 `void *ctx`（单端口 1 到 4 个语义方法）。
   - 跨分区或跨动态模块边界（Profile S 固定分区与可选 Profile M 隔离模块）收口到只追加版本化纯 POD 服务 ABI 表（`nd_mod_abi_v1_t`），常驻核内部指针永不逃逸。
5. **组合根唯一连线与极薄边界。** 只有 `targets/<product_line>/<product>/` 能看见全部层并完成实例化与连线，单核产品 `app/` 装配代码不超过 `1,500 LOC`。严禁把可复用协议对象模型或业务规则囤积进 target。
6. **共享层零可变全局，组合根模块化静态 `.bss`。** `domains/` 与 `components/` 严格保持 0 可变全局、100% 可重入与多实例安全。顶层组合根内部按子域拆分为独立 `wiring_*.c`，以文件私有 `static` 声明 `.bss` 存储并按指针注入组件。
7. **有界上下文与两层静态分发（C11 常量表加显式领域编排）。** `domains/<domain>/` 严格隔离限界上下文。协议对象映射分为两层且零函数指针：
   - **常规 80% 走直接 C11 `static const` 紧凑只读表或 X-宏。** 键（OAD、DI、OBIS、Modbus）映射到紧凑 `const` 元数据行（具体布局按 Cortex-M0 对齐与 ROM 实测选择 SoA 10B 或按类紧凑结构），由 8 到 12 个通用族处理器完成权限校验、字段读写与编解码。严格升序、键唯一性、Flash 偏移不重叠与容量边界由 `_Static_assert` 和 C 单元测试在 `ctest` 中强制校验，无需外部代码生成器。
   - **特殊 20% 目标态走显式编排操作码 `ND_KIND_OP` 与 `op_id`（当前尚未施工）。** `a13f39d3` 实测 `ND_KIND_OP` / `nd_svc_*` 代码 0 命中，仅按需启用，不宣称已实现；现行跨聚合编排位于 `components/services/`（如 `metering`、`time_format`、`block_transfer`、`push`、`maintenance`）与组合根 `wiring_*.c`。未来启用时，跨聚合事务编排的协议读写执行在表项中填写紧凑 `uint8_t`/`uint16_t` `op_id`，由直接 `switch (op_id)` 调用 `components/services/` 中协议无关的领域编排用例函数，才可同时服务 DL/T 645、DL/T 698 与 DLMS；口径见 `docs/design/context-map.md`。

仅当同一数据确实存在非 C 外部消费者（如产测二进制 `NDRG` 注册表导出或客户 Markdown API 文档生成）时，才使用仓库内轻量 Python 导出脚本，不引入外部二进制代码编译器。

## 3. 多核、RTOS、部署档位与低功耗/时钟约束

### 3.1 核心平台与可选能力档位

- **核心必达部署（Profile S，全静态与可选固定绝对地址双分区）。** 面向 100 KiB 级无 MPU 芯片，不做 PIC 重定位，零 GOT 损耗。需要法制计量核与应用分离升级时，由链接脚本按固定绝对地址切分常驻分区 A（固定地址段 `.resident_abi_table` 导出只读服务表）与可升级分区 B（带 Ed25519 签名与防回滚头直接 XIP 运行）。无 MPU 芯片明确声明仅提供签名与链接期边界，不声称运行时硬件内存故障隔离。
- **可选能力档位（按真实硬件与产品立项激活）。**
  - **Profile M（MPU/PMP 硬件隔离动态模块）**：面向带 MPU/PMP 的 Cortex-M33/M55 与 RV32 芯片，在有真实模块加载业务立项时对接 ThreadX Modules、Zephyr Userspace+LLEXT 或 RT-Thread `dlmodule`。
  - **片上真 NPU 协同**：量化模型附带 Ed25519 签名、防回滚计数与张量校验哈希，静态 16 字节对齐 Tensor Arena 位于 SRAM/TCM，非阻塞 DMA+IRQ 状态机推进，`domains/` 保持 fail-safe 硬保护兜底。
  - **双核异构（AMP）**：一核一镜像、独立链接脚本与独立预算，核间零共享可变领域对象，一律经 `components/ipc/` 静态 POD 无锁共享 SRAM SPSC 环加硬件 Mailbox/IPCC 门铃中断交互。

### 3.2 五大主流 RTOS 与裸机并存规则（零 `nd_os_port_t`）

- 终态必选矩阵覆盖裸机以及 **FreeRTOS、ThreadX、uC/OS-III、RT-Thread、Zephyr** 五大主流嵌入式 RTOS。其余 RTOS 仅按真实产品需求以薄入口形式接入，不作为全仓必选构建项。
- `app_core.c` 保持零 OS 头文件侵入，只暴露 `app_init()`、`app_post_from_isr()`、`app_core_tick_from_isr()` 与 `app_poll_once()`。各 target 按需编写 30 到 50 行原生静态入口 `entry_<runtime>.c`，由 `product.toml` 在构建期选定，零 `nd_os_port_t`、零目录复制。

### 3.3 低功耗、唤醒与时钟管理规则

- **四态 `power_fsm` 与 `active_mask` 休眠投票。** 顶层 `power_fsm` 管理 `RUN_FULL`、`RUN_LOW_POWER`、`BROWNOUT_SAVING` 与 `DEEP_SLEEP`。LVD 掉电瞬间立即关断高耗外设，仅原子追加写入 `<= 128 B` `brownout_delta_t`，编译期 `_Static_assert` 锁定耗时 `<= 50% BOARD_HOLDUP_MS`。仅当 `active_mask == 0` 且事件环为空时允许进入 WFI 或 Tickless Idle。
- **确定性唤醒与单调时基。** 唤醒源锁存为 `wakeup_reason_t`。电池周期唤醒走局部快速路径（`<= 1 ms` 完成校验回睡）。超时统一依赖 32.768 kHz LSE 驱动的 LPTIM 单调时基，免疫深睡、DFS 动态调频与校时跳变；CSS/LSE 失振自动回退内部 RC 并上报 `EVT_CLOCK_FAULT`。

## 4. 终态目录

```text
modular-001/
  ARCHITECTURE.md
  AGENTS.md
  ENDSTATE.md
  README.md
  ci.sh
  cmake/
  domains/                         # 平面 1：跨产品纯 C11 领域上下文（静态不透明 + 0 全局）
    common/                        # 定点数、日历、CRC、SPSC 环、power_fsm、单调时基、brownout_delta
    metering/                      # 计量领域：电能账本、滑窗需量、瞬时量、脉冲存储契约
    power_control/                 # 能源与控制：费率日历、继电器负控、保护联锁、控制策略
    telemetry/                     # 遥测：事件去抖、冻结计划、时钟与电源故障事件
  components/                      # 平面 2：共享模块（协议、对象表、编排服务、IPC、AI、ABI、存储、安全）
    core/                          # 基础类型、缓冲、FIFO、总线与消费者端口头
    protocol/
      dl698/  dl645/  dlms/        # 计量协议引擎（零 IO、全量 libFuzzer）
      modbus/                      # 工业控制协议组件
    profiles/                      # 行业对象模型与 C11 紧凑只读表（stategrid_single、idis_pack3 等）
    services/                      # 协议无关领域编排用例（供 645/698/DLMS 共享调用）
    ipc/                           # 双核 AMP 静态 POD 无锁 SPSC 环与 Mailbox 契约
    ai/                            # 非阻塞 NPU 推理调度壳与签名校验
    mod_abi/                       # Profile S 固定分区向量表与可选 Profile M POD ABI
    storage/                       # 异步非阻塞 byte/sector/journal/snapshot 存储引擎
    security/                      # 协议安全状态机、防重放与 Ed25519 验签
  modules/<name>/module.cmake      # ADR-0009 模块与单元边界声明（module-only 逻辑边界唯一源）
  infra/                           # 平面 3：静态硬件与外部 RTOS 补丁（零 device_ops、零 boards/）
    soc/<vendor>/<soc>/            # 单/双核 SoC 原语（时钟、电源域、MPU/PMP、IPCC、DMA、WDT、LVD）
    drivers/<class>/<chip>/        # 非阻塞板外器件驱动（rn8209、mx25、eeprom、esam 等）
    rtos/overrides/                # 仅 RTOS 源码补丁；内核来自外部 checkout，不复制进仓库
    third_party/<vendor>/<lib>/    # 受控最小上游头文件（如 CMSIS）
  targets/                         # 平面 4：按产品线组织的组合根（1 PCB = 1 目录）
    <product_line>/<product>/
      product.toml                 # 配方：SoC、运行时、组件闭包与 ROM/RAM/栈硬预算
      board/                       # 该 PCB 专属引脚、时钟树、存储几何与 BOARD_HOLDUP_MS
      app/                         # 单核产品：wiring_*.c + app_core.c + entry_<runtime>.c（<= 1,500 LOC）
      core0/  core1/               # 双核产品替代 app/：每核独立装配与预算
      legacy_compat/               # 仅存量产品保留的遗留字节 golden 语料
      tests/                       # 产品级单元测试与验收用例
  tests/                           # 共享单元测试、平台矩阵、整机仿真与 libFuzzer 目标
  formal/                          # CBMC 源码证明、TLA+ 模型与 C Trace 回放
  tools/                           # 顶层 <= 10 个编排入口；检查器在 tools/checks/，工具在 tools/generators/
  docs/                            # ADR、设计规格、SDK 文档与操作指南
```

终态不存在以下形态：

- `application/`、`nidavellir/`、`infra/kernel/`、`infra/boards/`。
- `nd_allocator_t`、`device_ops`、驱动注册表、`nd_os_port_t`、跨核共享可变领域指针、无界动态堆模块加载。
- 外部强绑定的 `hx` Rust 代码生成器二进制、`schema.lock` 与手写无法追溯的多层 YAML 间接链。
- 裸机与 RTOS 各自复制整套业务与 board 代码的孪生目录。
- 脱离真实验证的 `deferred` 长期债务或假装通过的模拟器占位门禁。

## 5. 终态产品线矩阵

| 产品线 | 档位 | 产品装配根 | 部署与运行时 | 硬预算与核心要求 |
| --- | --- | --- | --- | --- |
| 计量 (`metering`) | 核心必达 | `targets/metering/stategrid_single/` | Profile S / V85xxP / 裸机 | `domains/` + `dl698` + `dl645` + 两层 C11 表与共享 `services/`；**ROM < 100 KiB**、RAM+栈 `<= 80%`、`app <= 1,500 LOC`、169 行验收全绿、172 B EEPROM 逐字节兼容 |
| 计量 (`metering`) | 核心必达 | `targets/metering/idis_single/` | Profile S / V85xxP / 单目录切裸机与 FreeRTOS | `domains/` + 完整 `dlms` + ESAM 端到端 + 两层 C11 表；四镜像 **ROM < 100 KiB**、RAM+栈 `<= 80%`、`app <= 1,500 LOC`、17 例验收全绿 |
| 能源控制 (`energy_control`) | 参考验证（按立项升级） | `targets/energy_control/bms_pcs_dualcore/`、`rn8615_dualcore/` | 双核 AMP / MCXN947、RN8615 / 裸机、FreeRTOS、ThreadX、RT-Thread | 严守逐核 `product.toml` 预算，验证跨核 IPC 与多 RTOS 薄入口 |
| 智能边缘 (`edge_ai`) | 参考验证（按立项升级） | `targets/edge_ai/arc_diag_node/`、`rnc406_ref/` | 双核 + 可选 Profile M / MCXN947、RNC406 / 裸机、FreeRTOS、ThreadX | 严守逐核预算；真 NPU 驱动与动态模块按真实板卡立项激活 |
| 通信模组 (`comm`) | 可选档位 | 按立项新增 `targets/comm/<prod>/` | Profile S 或 M | 无真实产品立项前不建空清单 |

## 6. 终态资源、功耗、实时性与安全硬预算

| 指标类别 | 终态硬阈值 | 强制执行者 |
| --- | --- | --- |
| ROM 占用 | 100 KiB 级表计（国网与 IDIS）全镜像 load span `< 100 KiB`（`102,400 B`）；其余产品逐核严守 `product.toml` 上限 | 链接脚本断言加 `tools/check_elf_budgets.py` |
| RAM 与静态栈 | 每核静态 `.data`/`.bss` 加完整调用图最坏栈 `<= RAM 80%`，任务栈余量 `>= 20%` | `-fcallgraph-info=su` 加 `tools/check_elf_budgets.py` |
| 单步实时性（WCET） | 事件单步目标 `<= 2 ms`，禁止阻塞式 Flash 擦写或同步忙等慢速外设 | Host 预算测试加 G5 HIL 示波器实测 |
| 掉电保存窗口 | `brownout_delta_t` 最坏页写时间 `<= BOARD_HOLDUP_MS` 的 50% | 编译期 `_Static_assert` 加 G5 HIL 断电实测 |
| 低功耗、唤醒与时钟 | 休眠微安电流、局部唤醒耗时（`<= 1 ms` 档位）与 LSE/LPTIM 跨深睡单调性达标 | Host 状态机测试加 G5 HIL 实测 |
| 封装与隔离 | `domains/` 与 `components/` 0 可变全局；0 动态堆分配；0 外部字段泄漏；0 跨核共享指针 | C11 不透明存储、`-Werror`、`check_mutable_globals.py` 与 ELF 符号检查 |
| 安全与完整性 | 固件/模块升级经 Ed25519 验签加防回滚校验；国网与 IDIS 的 ESAM 认证与协议加密/MAC 端到端闭合；零明文硬编码密钥 | 协议验收测试、CBMC 与 G5 HIL ESAM 实测 |

## 7. 终态可信交付流水线（与 `status.json` 严格一致）

唯一入口为 `./ci.sh`，按 `G1` 到 `G5` 五级门禁执行，编号与 `status.json` 完全对齐：

1. **G1 构建图、编译器、分层与 C11 常量表门禁。** 构建可见性、`check_modules`、`check_units`、`check_layers`、`check_mutable_globals`、多架构严格 `-Werror`、持久化偏移与 C11 紧凑表不变式校验（有序、唯一、偏移不重叠、字节兼容）。
2. **G2 Host 构建、Sanitizer、整机验收与存量兼容。** `host:test`、`host:strict`（ASan/UBSan）、`host:analyzer`（`-fanalyzer`）、`host:sim-san`、国网 169 行验收矩阵、IDIS 验收及 `check_legacy_compat.py`。
3. **G3 ARM 与 RISC-V 交叉构建、全镜像 ELF/栈预算与 Profile S 链接证明。** 覆盖全部固件 ELF、多 SoC 与五大 RTOS 平台矩阵、`tools/check_elf_budgets.py` 与 Profile S 分区 A/B 固定地址链接证明。
4. **G4 形式化证明、C Trace 回放与模糊测试。** CBMC 源码有界证明加自动化变异负例防假绿、TLA+ 模型检验加真实 C Trace 回放、libFuzzer 持续模糊测试全部协议与恢复路径。
5. **G5 自动化 HIL 真机台架（每夜与发布门禁）。** 实测真实断电保持电容余量、深睡微安电流、局部唤醒延时、LSE/CSS 失振回退、真 ESAM 硅片时序、真实外设与计量台架精度；未连台架时永标 `pending_hil`。

## 8. 语言演进路线

- **当前主线（零成本静态 C11）。** 100% 兼容 GCC、Clang 与 IAR 等嵌入式工具链，依靠静态不透明存储、基数分流端口与直接 C11 `static const` 两层分发实现零运行时开销与零外部生成器依赖。
- **下一代演进轨（Rust `no_std`）。** 新产品线允许统一 LLVM 工具链时，可将 `domains/` 与共享模块演进至 Rust `no_std`（搭配 RTIC/Embassy），由编译器原生提供所有权、零成本泛型与并发安全。

## 9. 完成判据

1. 干净检出执行 `./ci.sh` 退出码为 0，`G1` 到 `G4` 全部为 `pass`，`status.json` 中 0 条 `deferred`、0 条 `pending_tool`。
2. 全部产品严守 `product.toml` 的 ROM、RAM 与静态栈预算；国网单相表与 IDIS 单相表全镜像 ROM 均严格低于 `100 KiB`（`102,400 B`），RAM 加完整调用图最坏栈不超过 `80%`，任务栈余量不少于 `20%`。
3. 单核计量 target 自身 `app/` 装配代码不超过 `1,500 LOC`，零裸机/RTOS 孪生目录复制，零 `nd_allocator_t`、零 `device_ops`、零 `nd_os_port_t`，`domains/` 与 `components/` 保持 0 可变全局。
4. 协议对象映射与持久化布局采用两层静态 C11 常量表加 `op_id` 领域编排，不依赖外部 `hx` 二进制，有序性、唯一性、Flash 区间与存量 172 B EEPROM 字节兼容均由 `_Static_assert` 与 C 单元测试锁死。
5. 国网 169 行验收矩阵与 IDIS 验收全绿，国网与 IDIS 的 ESAM 认证及安全传输链路均完成端到端闭合。
6. CBMC 含变异负例回归全绿，libFuzzer 零崩溃，TLA+ Trace 回放与真实 C 实现 100% 一致。
7. 覆盖至少 3 个 SoC 家族（ARM Cortex-M0、Cortex-M33、RISC-V RV32）与裸机加五大主流 RTOS（FreeRTOS、ThreadX、uC/OS-III、RT-Thread、Zephyr）实构建验证，Profile S 固定地址分区链接通过。
8. 发布前 G5 HIL 真机台架出具完整物理证据包，涵盖掉电保持余量、微安休眠电流、局部唤醒、时钟容错、真 ESAM 与看门狗实测。
9. `tools/` 顶层编排入口不超过 10 个，所有 `tools/checks/` 检查器自带 `--self-check` 负例测试并登记在 `ci_matrix.py`。三份根文档口径 100% 一致。

## 10. 明确不做

- 不做微服务或无隔离动态堆插件加载。无 MPU 芯片不做 PIC 动态加载，仅允许固定绝对地址签名分区。
- 不做 `device_ops`、驱动注册表、`nd_os_port_t` 或共享 `infra/boards/`；一块 PCB 永久对应一个产品目录。
- 不为纯 C 内部常量表引入外部自定义编译器（如 `hx`）或复杂 YAML DSL。
- 不为缺少上游芯片模型的国产闭源电表 SoC 从零编写和维护 Renode 外设模拟器，不维护无产品消费者的 RTEMS 工具链。
- 不为了“保住历史文件不改”而牺牲 100 KiB 硬红线或长期留存几十千字节重复代码。
- 不靠 Host 仿真 pass 冒充硬件实时性、掉电保持窗与微安功耗达标。

## 11. 文档关系

- 四平面架构、两层静态分发与运行时机制：[ARCHITECTURE.md](ARCHITECTURE.md)
- 工程协作规则：[AGENTS.md](AGENTS.md)
- 终态 v0.8 架构决策记录：[ADR-0011](docs/adr/0011-endstate-v08-100k-c11-tables.md)
- 终态 v0.8 全量执行规格：[endstate-v08-master-execution-spec.md](docs/design/endstate-v08-master-execution-spec.md)
- 演进路线与实时基线：[ROADMAP.md](docs/ROADMAP.md)
