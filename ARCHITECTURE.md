# 架构

状态：2026-12-01。
本文写结构：分层、依赖方向、端口、新代码放哪、验证入口。规则和执行者只在
`AGENTS.md` 维护，本文不复制；细节见第 6 节索引。

## 1. 分层

产品 = domain profile + protocol adapters + platform（soc + board + rtos），
产品只做装配。平台不是一层，而是 SoC、驱动、board、RTOS 四类资产加第三方区。
一块 board 对应一个产品，共享时复制到各 target，不设 `infra/boards`。

| 层 | 目录 | 可以 include | 不能 include |
| --- | --- | --- | --- |
| core | `components/core/` | core | 其他全部 |
| domain | `domain/` | core, domain | services, protocol, infra, platform, product |
| services | `components/services/` | core, domain, services | protocol, infra, platform, product |
| protocol | `components/protocol/` | core, domain, services, protocol | infra, platform, product |
| infra | `infra/` | 除 product 外全部 | product |
| platform | `infra/soc/`、`infra/drivers/`、`infra/rtos/`、`infra/third_party/` | core, infra | domain, services, protocol, 其他 components, targets, product |
| product | `targets/<product>/` | 全部 | 其他 product target |

`application/` 层已删除：用例编排在 `components/services`，协议适配在
`components/protocol`，产品装配在 `targets/<product>/app/`。`check:components`
和 `check:layers` 对 `application/`、`application/ports`、`application/adapters`
的目录和 include 直接失败，没有例外登记。

协议层承载 `components/protocol/dl698`、`dl645`、`dlms` 三个协议组件；协议
需要的业务能力由协议定义端口，组合根在 `targets/<product>/app/` 实现。
components 不 include targets/platform；共享能力端口放
`components/core/ports/`，wire 时间编解码这类 645/698 共用能力放
`components/services/`。

```mermaid
flowchart TB
  CORE[components/core]
  DOM[domain]
  SVC[components/services]
  PROTO[components/protocol]
  INFRA[infra]
  PLAT[infra/soc · infra/drivers · infra/rtos]
  PROD[targets/<product>]

  DOM --> CORE
  SVC --> DOM
  SVC --> CORE
  PROTO --> SVC
  PROTO --> DOM
  PROTO --> CORE
  INFRA --> PROTO
  INFRA --> SVC
  INFRA --> DOM
  INFRA --> CORE
  PLAT --> INFRA
  PROD --> PLAT
  PROD --> INFRA
  PROD --> PROTO
  PROD --> SVC
  PROD --> DOM
  PROD --> CORE
```

`infra/third_party` 只能被 infra 适配层和 target include；domain、
components 一律禁止。`products/<product>/product.yaml` 只做选择，不写代码。
产品构建的 domain 源列表从 `product.yaml` 解析，CMake 不 GLOB 目录；清单里没有
的组件不会进固件。

## 2. 端口与组合根

限界上下文之间通过消费者定义的端口交互。

- 需要能力的组件是消费者。消费者定义端口，端口头放在消费者组件里。
- 组合根实现端口。组合根是唯一同时看见消费者和实现的地方，也是唯一同时看见
  全部层的目录。
- 组合根的实现用显式 `switch` 或 `if`，每个 case 直接调用 domain 或 infra。
  运行时没有按 OID、DI 或命令码查找的数据表。
- 端口在构造时注入一次。`void *ctx` 不透明，没有绑定函数，没有文件级可变指针。
- 协议端口不定义 UART、PLC、IR 或 send/recv。target 负责收发，把字节喂给引擎，
  取回应答后发送。
- display、freeze、event 这类内部模块各自定义语义端口，不复用协议端口。OAD 是
  698 的线键，只出现在协议端口边界，内部模块用 domain key 或值对象。
- 终态没有通用对象访问 API：`nd_get`、`nd_set`、`nd_action`、`resource_map_698`、
  `CommTab` 在终态不存在，由零残留扫描证明。

端口写法、生命周期和例外见 `docs/design/consumer-port.md`。

## 3. 新代码放哪

| 要加的东西 | 放哪 | 入口 |
| --- | --- | --- |
| 业务规则、不变量、聚合 | `domain/<context>/` | 聚合头 + 单测 |
| 用例编排、应用服务 | `components/services/<feature>/` | 用例接口 |
| 端口定义 | 消费者组件里（`components/core/ports/` 共享能力端口、`domain/<context>/`、协议组件自身） | 端口头独立可编译 |
| 协议适配、编解码 | `components/protocol/<protocol>/` | 协议自行定义对象端口 |
| 共享服务 | `components/services/<name>/` | `component.yaml` |
| 基础类型、容器、FIFO | `components/core/` | `component.yaml` |
| 器件驱动 | `infra/drivers/<class>/<chip>/` | bus 端口 |
| SoC HAL、启动、链接 | `infra/soc/<vendor>/<soc>/` | `component.yaml` |
| RTOS 实现或胶水 | `infra/rtos/<rtos>/`，配置和任务放具体 target | 具体实现，不做共享抽象 |
| 板级引脚、器件实例、初始化 | `targets/<product>/board/` | 产品 board 包 |
| 产品装配、端口实现、任务创建 | `targets/<product>/app/` | 组合根 |
| 产品选择 | `products/<product>/product.yaml` | 清单工具 |
| 门禁、检查脚本 | `tools/`，规则登记到 `AGENTS.md` | `./ci.sh` |

## 4. 验证入口

- 一个入口：`./ci.sh`。静态检查、host 测试（ASan/UBSan）、整机仿真、验收、
  形式化检查、产品链接都在里面。
- 每个产品 target 必须有 `tests/acceptance` 验收入口。验收矩阵是 feature map，
  缺用例或矩阵遗漏都失败。
- 形式化工具已进 CI：CBMC、Frama-C/Eva、TLA+、Lean。
- 完成 = 证据。没有可复现的验证证据不算完成；`/verify` 与 `/interrogate` 按
  风险分级执行。
- 门禁清单、执行者和规则原文只在 `AGENTS.md`；本文不复制，避免规则漂移。

## 5. 明确不做

- 不做 board、device、driver、RTOS 抽象层。不设 `device_ops`、驱动注册表或共享
  OS 端口；差异放在 `infra/` 和 `targets/` 的具体实现里。
- 不新增可变全局。public 头不新增可变 struct，两个方向都有棘轮。
- domain 不依赖平台，不直接分配内存。
- 不引入按 key 查 handler 的运行时表；生成器只能生成显式 `switch` 并签入。
- 协议不定义传输端口，不做通用对象访问 API。
- 不改上游第三方目录结构；版本和 LICENSE 原样保留。

## 6. 文档索引

- 平台布局与可见性：`docs/platform-layout.md`
- 组件标准：`docs/guides/component-standard.md`
- 端口写法：`docs/guides/port-binding.md`
- 消费者定义的端口：`docs/design/consumer-port.md`
- 基础层：`docs/guides/foundation.md`
- 验收用例：`docs/guides/acceptance-case.md`
- 验证分层与盲区：`docs/guides/verification.md`
- 记录检索与门禁：`docs/design/record-retrieval.md`
- 规则、门禁执行者、角色分工：`AGENTS.md`
