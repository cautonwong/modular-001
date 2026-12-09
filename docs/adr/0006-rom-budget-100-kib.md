# ADR-0006: IDIS 固件 ROM 预算 100 KiB

日期：2026-12-04

## Status

Accepted。取代 [ADR-0002](0002-rom-budget-103-kib.md)。100 KiB 预算由链接断言、
`tools/checks/check_idis_firmware.py`、`tools/check_elf_budgets.py` 和
`check:rom-budget-docs` 守护。

## Context

ADR-0002 把 IDIS 四个镜像的 ROM 上限设为 103 KiB（105,472 B），并记录 100 KiB
是可预见的真实约束：当时最紧的 FreeRTOS IRQ lane 是 102,444 B，进 100 KiB 需要
先砍 IRQ 传输。W1-01、W1-02、W1-04 和 W2-01a 的共享源与剖面收敛消除了这个
前提。W2-03 在 W2-01b 四平面基线上实测四个镜像的 ROM load span 是 87,244、
87,440、91,436、92,056 B；W0-FIX-2 用真实 .ci 栈和流式 script load 重测为
87,272、87,680、91,660、92,300 B，全部低于 102,400 B；IRQ 传输和 IDIS Pack3
功能没有裁剪。POLISH-1（2026-12-08，B-01..B-04 P0 修复）实测 87,420、87,824、
91,808、92,648 B，最紧余量 9,752 B，100 KiB 约束仍成立。静态 RAM 加完整调用图最坏栈（含任务上下文帧）是 41,548、
43,092、47,724、50,276 B，最高
73.0% of 64 KiB，满足 ENDSTATE 的 80% 上限和 20% 栈余量。ENDSTATE §9 的完成
判据要求 100 KiB 级表计 ROM 小于 100 KiB，因此 ADR-0002 的“100 KiB 约束出现
时先砍 IRQ 传输”分叉关闭。

## Options

1. 保留 ADR-0002 的 103 KiB。否决：ENDSTATE §9 要求 100 KiB 级表计镜像小于
   100 KiB，四个镜像已有足够余量，保留 103 KiB 只会让预算漂移。
2. 收紧为 100 KiB（102,400 B），保留 IRQ 传输和全部 Pack3 功能。选中：四个
   镜像实测最大 92,300 B，最紧余量 10,100 B。
3. 进 100 KiB 时先砍 IRQ 传输。否决：ADR-0002 的分叉前提是没有别的节省；
   W1/W2 的收敛已经把镜像压到 92,056 B（W0-FIX-2 复测 92,300 B），砍功能是不必要的产品退化。
4. 按 lane 给不同上限。否决：四个镜像共享同一产品闭包和同一链接断言，分 lane
   上限会让预算数字失去单一来源。

## Decision

- IDIS 四个镜像（裸机/FreeRTOS × poll/irq）的 ROM 上限是 100 KiB
  （102,400 B），四个镜像都不得超过。上限在
  `targets/metering/idis_single/build/idis.ld` 的
  `ASSERT(_sidata + SIZEOF(.data) <= ORIGIN(ROM) + 100K, ...)` 链接期强制。
- `tools/checks/check_idis_firmware.py` 的 `ROM_BYTES = 100 * 1024` 是预算数字的
  唯一来源；`tools/elf_budgets.toml` 和
  `targets/metering/idis_single/product.toml` 的上限按实测值登记，只降不升。
- `tools/checks/check_rom_budget_docs.py` 要求链接脚本、AGENTS.md、review 规则和
  相关文档引用同一个 100 KiB，并拒绝残留的 102 KiB 或 103 KiB。
- 不裁剪 IRQ 传输，不裁剪任何 IDIS Pack3 功能；RAM 预算保持 64 KiB 和
  ENDSTATE 的 80% RAM+stack 上限。
- ADR-0002 标记为 Superseded，其 103 KiB 数字和当时的实测保留为历史。

## Consequences

- 最紧 lane 是 FreeRTOS IRQ，余量 10,100 B（92,300 / 102,400 B）；新固件功能
  仍先做 ROM 账，以该 lane 为准。
- ROM 上限降低 3,072 B。当前四个镜像都不受影响；未来增长在链接期失败，不会
  进入验收。
- 预算数字的唯一来源仍是 `ROM_BYTES`；只改 checker 不改文档、或只改文档不改
  链接脚本的半套修改会被 `check:rom-budget-docs` 拦住。
- RAM 不受本决定影响：静态 RAM 加最坏栈最高 73.0%，由
  `tools/check_elf_budgets.py` 的 `ram_limit` 和 `idis.ld` 的 RAM 断言约束。

## Evidence

- `tools/checks/check_idis_firmware.py`：`ROM_BYTES = 100 * 1024`；四个 ELF 的
  `rom=` load span 与 section 输出。
- `tools/check_elf_budgets.py`：`elf budgets ok`，四个 IDIS 镜像的 ROM 和
  RAM+stack 数字，State Grid 也在同一门禁内。
- `targets/metering/idis_single/build/idis.ld`：`ORIGIN(ROM) + 100K` 断言。
- `targets/metering/idis_single/product.toml` 和 `tools/elf_budgets.toml`：
  按实测值登记的四个镜像上限。
- `tools/checks/check_rom_budget_docs.py`：100 KiB 单一来源和 102/103 KiB 残留检测。
- `AGENTS.md`、`docs/adr/README.md`、`docs/architecture.md` 和
  `docs/ROADMAP.md` 的 100 KiB 条目。
- W2-03 分支的 `host:sim-san` IDIS 验收、`check_idis_firmware.py` 和
  `check_elf_budgets.py` 输出。

## Reversal conditions

- 真实硬件或客户约束变得低于 100 KiB。那时先证明最紧 lane 的实测余量，再同时
  修改 `ROM_BYTES`、链接断言、AGENTS.md、review 规则和相关文档；
  `check:rom-budget-docs` 会在任一处不同步时失败。
- 某个必需功能在 100 KiB 内无法落地，且 IRQ 传输和 Pack3 功能都已到极限。
  显式重开预算决定，给出新的上限、实测余量和取舍，不静默放宽断言。
- 产品换到 ROM 更大的 MCU，或 100 KiB 约束不再适用。用新 ADR 取代本记录，
  保留当前实测数字作为历史。
