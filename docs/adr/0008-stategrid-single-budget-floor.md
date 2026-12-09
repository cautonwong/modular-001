# ADR-0008: State Grid 单相表 ROM/RAM 物理下限与预算分工

日期：2026-12-05

## Status

Accepted（planner Option A，2026-12-05）。ADR 编号 0007 已保留给 W2-04 的
`0007-formal-verification-consolidation.md`，本决定顺延为 0008。

W4-02 amendment（2026-12-06）：三链路共享 APDU 工作区由显式租约状态机管理，
ROM 地板下移到实测 191,100 B。

W0-FIX-2 amendment（2026-12-08）：W4-02 的 25,904 B 测量被 LTO `.ci`/`.su`
名字不匹配低估（43–57% 的可达函数没有帧大小）。按真实 `.ci` 节点重算后最坏
调用图栈是 4,244 B（审计独立模型为 3,760 B，预算门还计入有界派发环），
RAM+stack 为 28,520 B = 87.0%，高于 80%。`ram_target_deferred` 恢复，
`ram_limit` 设为实测 28,520 B；把 RAM+stack 压回 26,214 B 由后续 W5 栈收敛
单元负责（`recv_record_process`、`report capture`、`profile` 路径的帧）。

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

采用 A。State Grid 的非上涨预算由 `tools/elf_budgets.toml` 与 `link.ld`
断言守护；W2-02 时为 ROM 191,736 B（+128 B LTO 容差）和 RAM+stack
33,494 B（`ram_target_deferred = "ADR-0008"`），W4-02 amendment 后收紧为
ROM 191,100 B；RAM+stack 28,520 B（87.0%，W0-FIX-2 恢复
`ram_target_deferred`，待 W5 栈收敛单元）。
ADR-0006 的 100 KiB 只约束 IDIS 四镜像；State Grid 的 100 KiB 保持为
ENDSTATE 的长期目标，需 W4–W8 杠杆加协议重写。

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
  保留紧凑的 `nd698_engine_t` 槽（`ND698_ENGINE_STORAGE_MAX` 上界 704 B）、
  544 B 请求环和链路元数据；整个产品共享一个 `nd698_apdu_work_t`（2,048 B
  请求 + 2,048 B 响应），由持有者在一次事务内独占。分段传输跨 poll 周期时
  持有者保持独占，另一链路的完整帧被丢弃而不是覆写持有者字节。
- `tools/elf_budgets.toml` 删除 `ram_target_deferred`，`ram_limit = 26214`；
  `link.ld` 的 RAM 断言同步收紧到 26,214 B。
- 三条 698 链路的共享工作区由显式 `nd698_lease_t` 六态租约管理
  （`IDLE/RX_SEG/RX_SEG_CONFIRM/RSP_SINGLE/TX_SEG_READY/TX_SEG_WAIT`），
  唯一不变量 `(lease != IDLE) <==> (work->owner == engine)` 由
  `lease_enter()`/`lease_abort()` 维护。无应答/广播帧立即释放，分段接收在
  2 字节确认期间保持所有权，30 秒租约超时和 `nd698_engine_disconnect()` 都会
  中止停滞的分段发送/接收。
- 协议、A-XDR、report 与 645 的重写把 GNU link-check 实测 ROM 从 191,644 B
  降到 191,100 B；`rom_limit = 191096` 配 128 B 容差，上限 191,224 B，严格低于
  W4-01 的 191,728 B。

### Evidence

- GNU link-check：ROM load span 191,100 B；静态 RAM 24,276 B；最坏调用图栈
  1,628 B；RAM+stack 25,904 B = 79.1%（W0-FIX-2 复测真实 .ci 栈后为 28,520 B
  = 87.0%，延期条款恢复；租约状态没有增加引擎槽
  （仍是 24,276 B 静态 RAM）。
- `tests/unit/test_multi_link_interleaved.c`：三链路逐字节交错、分段传输期间
  跨链路请求、698+645 交错，以及三个所有权回归用例（无应答立即释放、分段
  接收跨确认保持所有权并拒绝竞争链路、tick 超时与 disconnect 释放停滞的
  TX/RX），ASan/UBSan 下零交叉破坏。三个回归用例在 254e02a1 引擎上分别失败。
- State Grid 验收 116/116、IDIS 17/17、host:strict、host:sim-san、fuzz 8×10k、
  CBMC 698（259 属性，含更新后的变异负例）、TLA+ 六模型与 trace replay 全部
  通过，见 W4-02 报告。
- 协议 LOC：W4-02 的过渡 bar 要求 `code_loc <= 4,100`（自 5,200）和目录
  `total <= 4,700`（自 5,936）。实测交付 `code_loc 4,861`、`total 5,494`
  （blank 424、注释 209），真实净减 339 行代码，未达 bar；空格/注释、行长、
  单行函数、堆叠 case、多分号检查均通过（未用删空行或注释的方式）。四个数据
  结构的总节省低于设计估算，且租约状态机本身在 `nd698_engine.c` 增加了显式
  状态；该文件按既有 `--allow-raise` 机制记录了一次带理由的逐文件上调，目录
  total 仍下降。ENDSTATE 的 `< 3,000` 终态需要后续的 SoA 统一派发引擎
  （用生成的数据面表替换按对象类手写的 dispatch/编码路径），不在 W4-02 内
  延期，等待 planner 决策。

## W5-00 amendment (2026-12-08)

W5-00 对象模型第一波（M0/M1a/M1b/M1c/M3a）合入后实测 State Grid load
span **190,724 B**、验收 **129/129**。post-merge 修复 `d4668942` 把 645
record read 的长度按 8 位端口契约写，消除 ASan stack-buffer-overflow；
`1b7e4299` 补 ACC-645-011..023 的矩阵行并把 acceptance-matrix evidence
revision 升到 25。ROM 预算仍是 191,096 B（+128 B 容差），收紧到 190,724 B
属于 W5-01 的收口项；100 KiB 红线未变，仍需操作者 A/B/C 决策。

## POLISH-3 / POLISH-4 amendments (2026-12-09)

POLISH-3 的 698/645 协议安全修复与 interrogate 跟进项把 GNU link-check ROM
实测推到 191,630 B；经 planner 批准，`rom_limit` 临时定为 191,599 B
（+128 B 容差 = 191,727 B，仍严格低于 W4-01 的 191,728 B）。

POLISH-4 的 B-05..B-12 正确性修复（Gregorian 日历、PQ 与时基、季节/DST、
冻结网格、profile range、调度器去重、EEPROM 16 位 span、demand 求和）复测
ROM **191,782 B**。经 planner 于 2026-12-09 批准临时豁免：`rom_limit` 定为
191,782 B（+128 B 容差 = 191,910 B），高于 W4-01 红线，仅限 POLISH-4。
该豁免在 POLISH-5 到期，W5-01 单元必须撤销它：把 State Grid ROM 收回严格
低于 191,096 B，同时把 RAM+stack 压到 26,214 B（80%）以内。100 KiB 红线
未变，仍待操作者 A/B/C 决策。

IDIS 同源说明：POLISH-4 的 B-05..B-08（Gregorian 日历、季节/DST、PQ）被 IDIS
profile 共用，四个 IDIS 变体实测 ROM 为 88,652 / 89,052 / 93,052 / 93,672 B，
均仍严格小于 100 KiB（102,400 B）链接断言，但超出 W0-FIX-2 的实测钉子约
1.1 KB。经同一临时豁免框架，`rom_limit` 重钉到上述实测值（各 +128 B 容差），
W5-01 一并收回。

