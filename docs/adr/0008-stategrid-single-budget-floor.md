# ADR-0008: State Grid 单相表 ROM/RAM 物理下限与预算分工

日期：2026-12-05

## Status

Accepted（planner Option A，2026-12-05）。ADR 编号 0007 已保留给 W2-04 的
`0007-formal-verification-consolidation.md`，本决定顺延为 0008。

W4-02 amendment（2026-12-06）：本 ADR 的 RAM 延期条款被取代。三链路共享
APDU 工作区落地后 RAM+stack 实测 25,904 B（79.1%），`ram_target_deferred`
删除，`ram_limit` 收紧为 26,214 B。ROM 地板同步下移到实测 191,516 B。

## Context

State Grid 单相表在 V8500（256 KiB Flash / 32 KiB RAM）上同时承载
DL/T 698.45、DL/T 645 和存量 EEPROM 兼容层。W2-02 在该树上实测 GNU
link-check 镜像 ROM load span 191,736 B、静态 RAM 31,906 B、完整调用图最坏栈
1,588 B（RAM+stack 33,494 B）。ENDSTATE 的 100 KiB / 26,214 B 目标在本树不可达：

- 点名的 W1-04 消费者（SET_4_Parameter、ACTION_F_Other、nd_obj_get_*、
  parameter_item、645 write/read/dispatch）合计 32,854 B；即使全部清零，ROM
  仍有 158,882 B。
- 严格排除协议/645/698/report/record/profile 文件后的非协议地板加 dl698 引擎
  和生成的 SoA 数据面仍是 106,115 B，已高于 102,400 B。
- RAM：28,488 B arena 中，删掉 645、cache、mbase 和 margin 后仍剩 26,546 B，
  高于 26,214 B；达标需要三链路共享引擎（并发会话风险）、缩小 2,048 B APDU
  上限（功能裁剪）或协议重构。

## Options

- A：记录实测地板和非上涨预算，把 100 KiB 留给 IDIS（ADR-0006），State Grid
  的进一步压缩另立 W4–W8 项目；不裁功能。
- B：裁掉 698/645 功能或缩小协议上限，换取 100 KiB；违反 ENDSTATE §9。
- C：立即做完整协议/HAL/libc 重写；超出 W2-02 范围，且需要新的设计单元。

## Decision

采用 A。State Grid 的非上涨预算是 ROM 191,736 B（+128 B LTO 容差）和
RAM+stack 33,494 B，由 `tools/elf_budgets.toml` 与 `link.ld` 断言守护；
`ram_target_deferred = "ADR-0008"`。ADR-0006 的 100 KiB 只约束 IDIS 四镜像；
State Grid 的 100 KiB 保持为 ENDSTATE 的长期目标，需 W4–W8 杠杆加协议重写。

## Consequences

- 本单元交付 ROM 199,048 -> 191,736 B（-7,312）；相对 W0 基线 211,075 B 累计
  -19,339 B。双精度软浮点链删除、A-XDR 自递归改为有界显式栈、172 B 存量
  EEPROM golden corpus 与 `check_legacy_compat.py` 守护落地。
- 后续任何低于 191,736 B 的收益仍按非上涨规则收紧；未达 102,400 B 的部分不再
  由 W2-02 承担。
- 若未来单元完成 W4–W8 的文件级重组或协议重写，应新开 ADR 重新评估本下限。

## Evidence

- `evidence/W2-02.md`（符号级地板、预算对比、验收计数）。
- `tools/checks/check_legacy_compat.py`（172 B corpus + 4 个负例）。
- State Grid 验收 116/116、IDIS 17/17、host:strict 172/172。
- `tools/elf_budgets.toml` 与 `targets/metering/stategrid_single/firmware/gnu/link.ld`。

## Reversal conditions

出现以下任一情况时重新评估：新增 W4–W8 级 ROM 杠杆并实测低于 191,736 B；
协议重写改变 698/645 代码形态；硬件 Flash 或 RAM 容量变化。

## W4-02 amendment: shared 698 APDU work area and the new floor

Date: 2026-12-06.

### Decision

- 三条 698 链路不再各持一份 2,048 B APDU + 2,048 B response 引擎。每条链路只
  保留紧凑的 `nd698_engine_t` 槽（实测 596 B，上界 704 B）、544 B 请求环和链路
  元数据；整个产品共享一个 `nd698_apdu_work_t`（2,048 B 请求 + 2,048 B 响应），
  由持有者在一次事务内独占。分段传输跨 poll 周期时持有者保持独占，另一
  链路的完整帧被丢弃而不是覆写持有者字节。
- `tools/elf_budgets.toml` 删除 `ram_target_deferred`，`ram_limit = 26214`；
  `link.ld` 的 RAM 断言同步收紧到 26,214 B。
- 协议、A-XDR、report 与 645 的压缩把 GNU link-check 实测 ROM 从 191,644 B
  降到 191,516 B；`rom_limit = 191444` 配 128 B 容差，上限 191,572 B，严格低于
  W4-01 的 191,728 B。

### Evidence

- GNU link-check：ROM load span 191,516 B；静态 RAM 24,276 B；最坏调用图栈
  1,628 B；RAM+stack 25,904 B = 79.1% of 32,768 B。
- `tests/unit/test_multi_link_interleaved.c`：三链路逐字节交错、分段传输期间
  跨链路请求、698+645 交错，ASan/UBSan 下零交叉破坏。
- State Grid 验收 116/116、IDIS 17/17、host:strict、host:sim-san、fuzz 10k、
  CBMC/TLA+ 见 W4-02 报告。
- 协议 LOC 子目标（`< 3,000`）未达成；实测与差距记录在 W4-02 报告中，等待
  planner 决策，不在本 ADR 内延期。
