# modular-001

`modular-001` 是面向智能电表、能源控制与边缘 AI 多 SoC、多 RTOS 产品的组件化 C11 单体仓库。仓库采用领域驱动分层、消费者定义端口与 target 组合根装配，覆盖 Cortex-M0、Cortex-M33 与 RISC-V RV32 平台，并保持存量电表 EEPROM 与 Flash 持久化字节兼容。

## 当前状态

- 主语言为 C11，辅以 Python、Assembly、CMake、C++ 与 Go（工具链脚本）。
- 固件覆盖 6 个产品 target：`stategrid_single`、`idis_single`、`bms_pcs_dualcore`、`rn8615_dualcore`、`arc_diag_node` 与 `rnc406_ref`。
- 产品通过 `targets/<line>/<product>/product.toml` 声明平台、组件闭包与资源预算。当前覆盖裸机以及 FreeRTOS、ThreadX、uC/OS-III、RT-Thread、Zephyr 五大主流 RTOS 实构建，host 作为主机仿真 target。
- 分层依赖、模块归属、持久化兼容、板级受控复制契约、可变全局、Cortex-M0/M33/RV32 交叉编译与 18 个固件 ELF 预算均由自动化门禁约束。

## 仓库布局

| 路径 | 职责 |
| --- | --- |
| `domains/` | 纯领域规则：计量、费率、冻结、事件、负荷控制、安全策略与语义状态 |
| `components/` | 可复用组件：`core/`、`protocol/`、`profiles/`、`services/`、`security/`、`storage/`、`ipc/`、`mod_abi/`、`ai/` |
| `modules/` | ADR-0009 模块清单（`module.cmake`）与各模块独占的 `schemas/` 和 `schema.lock` |
| `infra/` | SoC HAL、板外器件驱动、外部 RTOS 覆盖与第三方库 |
| `targets/` | 产品组合根、board 包、应用入口、参数配置、构建脚本与产品测试 |
| `targets/<line>/<product>/product.toml` | 产品描述：平台选择、组件闭包与 ROM/RAM 预算 |
| `tests/` | 主机单元测试、验收用例、协议语料、libFuzzer 目标与仿真测试 |
| `formal/` | CBMC 证明、TLA+ 模型与 C Trace 回放 |
| `tools/` | 架构门禁、代码生成器、固件预算检查与状态报告工具 |
| `docs/` | 架构蓝图、设计记录、ADR、平台指南与演进路线 |

## 按任务找指南

查阅规范或执行日常工程任务时，按具体目标进入对应文档，避免在多份文档中重复维护同一套规则。

| 你想做什么 | 看哪份文档 |
| --- | --- |
| 快速上手 SDK、查 7 运行时矩阵、API 清单或打包发布 | [SDK 门户](docs/sdk/README.md)、[SDK 编程指南](docs/sdk/api-programming-guide.md)、[仓库清单](docs/sdk/repo-inventory.md) |
| 查看样板工程说明与自动生成的全量测试报告 | [样板工程测试报告](docs/sdk/sample-projects-test-report.md)、[IDIS 样板](targets/metering/idis_single/README.md)、[国网样板](targets/metering/stategrid_single/README.md) |
| 搭建本地环境、跑全量 `./ci.sh` 或单条门禁 lane | [搭建本地环境并运行 CI](docs/guides/how-to-setup-and-run-ci.md) |
| 排查 ROM/RAM/栈预算并重钉 `status.json` | [排查并重钉 ROM/RAM/栈预算](docs/guides/how-to-update-budgets-and-status.md) |
| 在 D2 冻结目录与 D5 板级契约内维护国网单相表 | [在冻结边界内维护国网单相表](docs/guides/how-to-maintain-stategrid-within-frozen-boundary.md) |
| 定制 IDIS Pack3 订单对象与紧凑 C11 表 | [定制 IDIS 订单对象表](docs/guides/how-to-customize-idis-order.md) |
| 新增单测、固件验收用例、CBMC、TLA+ 或 libFuzzer | [新增单测、验收与形式化验证](docs/guides/how-to-add-tests-acceptance-and-formal.md) |
| 安全演进 Flash / EEPROM 持久化布局与掉电恢复 | [安全演进持久化布局与掉电恢复](docs/guides/how-to-change-persistence-safely.md) |
| 新增 SoC、board、RTOS、Domain、Protocol 或产品 Target | [产品线平台扩展指南](docs/guides/product-platform-extension.md) |
| 定义消费者端口或排查 `*_bind` 绑定门禁 | [端口绑定模板](docs/guides/port-binding.md) |
| 编写 `infra/drivers/` 板外器件驱动 | [器件驱动规范](docs/guides/device-driver.md) |
| 了解验证分层、形式化证明与编译期约束 | [验证与约束](docs/guides/verification.md) |
| 查看 Domain / Target 边界、国网冻结清单与 D1–D6 台账 | [Domain vs Target 边界台账](docs/design/domain-target-boundary.md) |
| 了解 IDIS Pack3 数据驱动紧凑表架构与止损门 | [ADR-0010](docs/adr/0010-idis-profile-data-driven.md) |
| 查看终态 v0.8 修订决策与全量执行规格（国网 < 100 KiB / 退役 hx / 退役 RTEMS 与 Renode） | [ADR-0011](docs/adr/0011-endstate-v08-100k-c11-tables.md)、[v0.8 主执行规格](docs/design/endstate-v08-master-execution-spec.md) |
| 查看系统架构规则、终态判据与演进路线 | [ARCHITECTURE.md](ARCHITECTURE.md)、[ENDSTATE.md](ENDSTATE.md)、[ROADMAP.md](docs/ROADMAP.md) |

## 架构约束

- `domains/` 不依赖平台、协议或具体 target，不调用宿主 `malloc`，不读取可变全局状态。
- 依赖方向固定为 `domains/` -> `components/` -> `infra/` -> `targets/`；用例编排在 `components/services/`，协议编解码在 `components/protocol/`，产品对象配置在 `components/profiles/`。
- `components/` 不得依赖 SoC、board、RTOS 或任何 `targets/` 目录。
- `targets/<line>/<product>/` 是唯一装配点：创建静态聚合对象、注入端口并启动调度器或主循环。
- 平台差异仅存在于 `infra/soc/`、`infra/drivers/`、产品 target 的 RTOS 入口与 `board/` 目录；`infra/rtos/` 只保留 README 与可选 `overrides/`。
- 存量电表持久化布局必须逐字节兼容，偏移由编译期 `_Static_assert`、schema 锚点与 golden 回归测试锁定。

## 变化频率与层的位置

架构分层把高频变化收敛到边缘，把低频不变量留在中心。

| 变化频率（由低到高） | 本仓库落点 |
| --- | --- |
| 核心业务不变量 | `domains/` 中的纯计算、状态机与持久化兼容布局 |
| 契约与端口接口 | `domains/common/`、`components/core/ports/` 与各消费者组件公开头 |
| 领域模型 | `domains/` 的值对象、实体与领域服务 |
| 通用用例与协议引擎 | `components/services/` 与 `components/protocol/` |
| 产品对象与订单配置 | `modules/nd-profiles-*/schemas/` 生成表与 `components/profiles/` |
| 工程门禁与工具脚本 | `tools/`，不进入产品固件 |
| 客户定制与板级接线 | `targets/<line>/<product>/` 与产品 `board/` |
| 人机交互与显示 | `targets/` 内的显示适配与页面逻辑 |

判断新增代码归属时，先看变化频率，再看依赖方向。`check:layers`、`check:modules`、`check:units` 与 `check:product-callers` 负责机械防漂移，变化频率负责语义边界。

## C4 模型

下面七张图按 C4 四个抽象层及关键运行视图展示仓库结构。

### 1. 系统上下文

```mermaid
flowchart LR
    Operator["开发 / 运维人员"] --> Repo["modular-001<br/>组件化嵌入式固件仓库"]
    Field["现场工程师"] --> Meter["智能电表"]
    Meter --> Repo
    Meter -->|DL/T 698 / 645 / DLMS| Headend["主站 / 采集系统"]
    Comm["PLC / RF 通信模块"] --> Headend
    Repo --> CI["CI 与验收环境"]
    Repo --> Hardware["SoC / board / HIL"]
```

### 2. 容器视图

```mermaid
flowchart TB
    subgraph Repo["modular-001 仓库"]
        Domain["Domains 容器<br/>计量、费率、冻结、事件、安全"]
        Components["Components 容器<br/>core / protocol / profiles / services"]
        Infra["Infra 容器<br/>SoC / drivers / RTOS / third_party"]
        Target["Targets 容器<br/>host 与产品固件组合根"]
        Tools["Tools 与 Tests<br/>门禁、单元、验收、形式化"]
    end

    Target --> Domain
    Target --> Components
    Target --> Infra
    Components --> Domain
    Infra -->|实现端口| Components
    Tools --> Domain
    Tools --> Components
    Tools --> Target
```

### 3. 组件视图：领域、服务与协议

```mermaid
flowchart LR
    subgraph Domain["domains/"]
        Metering["metering<br/>能量、需量、瞬时量"]
        Tariff["power_control/tariff<br/>费率、阶梯、日历"]
        Freeze["telemetry/freeze<br/>冻结计划与序号"]
        Events["telemetry/events<br/>去抖、记录、告警"]
        Control["power_control/load_control<br/>继电器与负荷控制"]
        Security["common/security<br/>权限与认证结果"]
    end

    subgraph Components["components/"]
        Services["services<br/>用例编排与通用服务"]
        Protocols["protocol<br/>698 / 645 / DLMS"]
        Profiles["profiles<br/>产品对象映射与生成表"]
        Ports["core/ports<br/>消费者定义端口"]
    end

    Services --> Metering
    Services --> Freeze
    Profiles --> Protocols
    Profiles --> Metering
    Profiles --> Tariff
    Profiles --> Events
    Profiles --> Security
    Profiles --> Control
    Protocols --> Ports
    Services --> Ports
```

### 4. 组件视图：可复用组件与基础设施

```mermaid
flowchart TB
    subgraph Core["components/core"]
        Types["types / bytes"]
        Buf["buf / fifo"]
        Bus["bus / ports"]
    end

    subgraph Protocol["components/protocol"]
        DL698["dl698"]
        DL645["dl645"]
        DLMS["dlms"]
    end

    subgraph Profiles["components/profiles"]
        StateGrid["stategrid_single"]
        Idis["idis_pack3"]
    end

    subgraph Services["components/services"]
        TimeFormat["time_format"]
        Security["security"]
        Push["push / mbus"]
        IpMaintenance["ip / maintenance"]
    end

    subgraph Infra["infra/"]
        SOC["soc HAL"]
        Drivers["drivers"]
        RTOS["rtos / third_party"]
    end

    Target["targets 组合根与 board"]

    Target --> Core
    Target --> Protocol
    Target --> Profiles
    Target --> Services
    Target --> Infra
    Profiles --> Protocol
    Profiles --> Services
    Profiles --> Core
    Protocol --> Core
    Services --> Core
    Infra -->|实现端口| Protocol
```

### 5. 产品装配视图

```mermaid
flowchart LR
    Manifest["targets/<line>/<product>/product.toml"] --> Resolver["module / unit 闭包解析"]
    Resolver --> DomainSet["domains"]
    Resolver --> ComponentSet["components（protocol / profiles / services）"]
    Resolver --> PlatformSet["SoC / drivers / RTOS"]

    subgraph Target["targets/<line>/<product>"]
        Main["app 入口与端口接线"]
        Board["board 引脚与器件实例"]
        Config["config 产品参数"]
        Build["CMake / IAR / linker"]
    end

    DomainSet --> Main
    ComponentSet --> Main
    PlatformSet --> Main
    Board --> Main
    Config --> Main
    Main --> Firmware["固件产物与 ELF 预算报告"]
```

### 6. 运行时交互：协议帧到领域用例

```mermaid
sequenceDiagram
    participant RX as 通道 / UART / PLC
    participant P as Protocol & Profile
    participant D as Domain Use Case
    participant S as Storage / Metering
    participant TX as Channel / Radio / UART

    RX->>P: 接收字节帧
    P->>P: 校验、解析、分帧
    P->>D: 参数化领域请求
    D->>S: 读取或更新领域状态
    S-->>D: 值对象 / 结果
    D-->>P: 响应语义
    P->>P: 编码响应
    P->>TX: 输出帧
```

### 7. 验证与交付流水线

```mermaid
flowchart LR
    Source["源码与 schema 变更"] --> Static["层依赖 / 模块 / 漂移 / 可变全局"]
    Source --> Host["host test / strict / analyzer / sim-san"]
    Source --> Cross["Cortex-M0 / M33 / RV32 交叉编译"]
    Source --> Link["18 镜像链接与 ELF 预算"]
    Source --> Accept["国网与 IDIS 验收矩阵"]
    Source --> Formal["CBMC / TLA+ / libFuzzer"]

    Static --> Verdict["门禁结论"]
    Host --> Verdict
    Cross --> Verdict
    Link --> Verdict
    Accept --> Verdict
    Formal --> Verdict

    Verdict -->|全绿| Artifact["固件、status.json 与验收证据"]
    Verdict -->|失败| Fix["修复并重跑门禁"]
```

## 构建与验证

统一验证入口：

```bash
./ci.sh
```

完整固件矩阵按需传入外部内核路径（例如 `FREERTOS_KERNEL_DIR` 与 `RTTHREAD_KERNEL_DIR`）。主要覆盖以下内容。

- `host:test`、`host:strict`（ASan/UBSan）、`host:analyzer`（`-fanalyzer`）与 `host:sim-san`。
- Cortex-M0、Cortex-M33 与 RISC-V RV32 严格编译及 18 镜像 ROM/RAM/栈预算检查。
- 分层、模块、板级受控复制契约、冻结目录、产品闭包、可变全局与 schema 确定性检查。
- 国网 169 行验收矩阵与 IDIS 17 用例验收。
- CBMC 正例与变异负例、TLA+ 模型与 C Trace 回放、libFuzzer。

相关核心文档：

- [终态与完成判据](ENDSTATE.md)
- [架构与依赖规则](ARCHITECTURE.md)
- [设备模型与 target 边界](docs/device-model.md)
- [Domain vs Target 边界台账](docs/design/domain-target-boundary.md)
- [产品线平台扩展指南](docs/guides/product-platform-extension.md)
- [端口绑定模板](docs/guides/port-binding.md)
- [器件驱动规范](docs/guides/device-driver.md)
- [验证与约束](docs/guides/verification.md)
- [ROADMAP](docs/ROADMAP.md)
