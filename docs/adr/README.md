# 架构决策记录

本目录保存已经落地的核心架构决定。每份 ADR 记录决定时的背景、备选方案、
选择、后果、证据和回退条件。ADR 不复述设计细节，细节留在链接的文档和门禁里。

状态只有三种：

- `Proposed`：已提出，未落地。
- `Accepted`：已落地，由文字或门禁守护。
- `Superseded`：被后续 ADR 取代，文件保留。

## 索引

| ID | 决定 | 状态 | 摘要 |
| --- | --- | --- | --- |
| [ADR-0001](0001-mbase-split.md) | mbase 拆分 | Accepted | 不拆 1368 字节持久化结构体，降级为 target 私有记录，跨层走消费者端口；W5 把 `meter_base_view` 移到 target，application 定义 34 项 typed vtable |
| [ADR-0002](0002-rom-budget-103-kib.md) | IDIS ROM 预算 103 KiB | Superseded | 由 ADR-0006 取代；历史决定是四个镜像以 103 KiB 为上限，链接断言加 ELF checker 强制，`ROM_BYTES` 是唯一来源，自限预算不是硬件限制 |
| [ADR-0003](0003-port-binding.md) | 端口绑定 | Accepted | 消费者定义端口，`void *ctx` 不透明，组合根构造注入或 attach 一次；没有 `device_ops`、驱动注册表和绑定全局 |
| [ADR-0004](0004-rtos-thread-model.md) | IDIS FreeRTOS 线程模型 | Superseded | app 任务拥有对象，worker 任务做长阻塞持久化，保存队列深度 1，无 mutex；worker 高一级的原子性做法由 ADR-0005 取代 |
| [ADR-0005](0005-rtc-nonblocking-runtime.md) | 非阻塞 RTC 运行时与休眠投票 | Accepted | worker 与 app 同优先级靠阻塞点串行；`app_poll_once()`、三环事件、`active_mask` 休眠门禁、异步存储/ESAM 步进机、LSE/LPTIM 单调时基与 128 B 掉电 delta |
| [ADR-0006](0006-rom-budget-100-kib.md) | IDIS ROM 预算 100 KiB | Accepted | 四个镜像以 100 KiB（102,400 B）为上限，不裁 IRQ 传输和 Pack3 功能；链接断言、`ROM_BYTES`、ELF 预算和文档一致性 checker 共同强制 |
| [ADR-0007](0007-formal-verification-consolidation.md) | 形式化验证收敛 | Accepted | CBMC 是唯一 C 源码有界验证器，十六个变异负例守门；退役 Frama-C/Eva 与 Lean；TLA+ 增加对生产 C 的 trace replay（6/6 模型有回放） |
| [ADR-0008](0008-stategrid-single-budget-floor.md) | State Grid 单相表 ROM/RAM 物理下限 | Accepted | 非上涨预算实测 ROM 191,100 B（W4-02 收紧；W5-00 实测 190,724 B）/ RAM+stack 28,520 B（87.0%，W0-FIX-2 恢复 ram_target_deferred；W2-02 时为 191,736 B / 33,494 B）；符号级地板 158,882 B（清零全部点名消费者）与 106,115 B（严格非协议）证明 100 KiB 需 W4–W8 重写；ADR-0006 的 100 KiB 只约束 IDIS |
| [ADR-0009](0009-module-only-architecture.md) | Module-only 架构与多仓演进 | Accepted | `module` 是唯一交付、ownership、版本与发布单位，`component` 概念退役；开发期保持单仓，物理拆仓按 DAG/ROM/真实消费者触发；profiles 归产品线，HAL/闭源二进制/第三方按 module 边界拆分；10 年复现、15 年归档 |

## 维护规则

- 每份 ADR 必须包含 `Status`、`Context`、`Options`、`Decision`、
  `Consequences`、`Evidence`、`Reversal conditions` 七节。
- 本索引必须列出 `docs/adr/` 下每个 ADR 文件，文件和索引一一对应。新增 ADR
  时同时改索引。
- `Evidence` 只引用仓库内路径、门禁名或 CI 工件。数字必须有来源，不写推测值。
- 决定变化时新增一份 ADR，并把旧文件状态改为 `Superseded`。不要改写已接受的
  决定，回退条件写在原文件里。
- 架构入口 `docs/architecture.md` 第 10 节链接到本索引和全部 ADR。
