# ADR-0007: 形式化验证收敛到 CBMC + 变异负例，退役 Frama-C/Eva 与 Lean 算术模型
日期：2026-12-04
## Status
Accepted。由 `tools/check_formal.sh`、`tools/check_formal_negatives.sh`、
`tools/checks/check_tla_replay.sh`、`check:formal-docs` 和 GitHub `ci.yml` 守护。
## Context
W2-04 要求每条 C 源码级证明都有可执行的负例，且形式化门禁不能靠 pin 住证明
规模来防漂移。现有三套 C 侧形式化互相重叠：
- `formal/cbmc/` 对 A-XDR、698/645 边界、两个 store、脉冲 header、profile slot、
  SPSC 环、掉电 delta 和 OTA 头做有界验证。
- `formal/frama-c/` 的 Eva harness 只覆盖 `byte_store`/`sector_store`，与 CBMC
  的 store 证明重叠；门禁靠 `BYTE_STATEMENTS=130`、`SECTOR_STATEMENTS=312` 等
  语句计数防缩小，生产代码一增长就失败，且失败只说明计数变了，不说明证明
  仍能拒绝故障。
- `formal/lean/` 是 FIFO/脉冲/profile ring/mbase 的整数算术模型，没有细化到
  C 实现，不能发现实现漂移；`lake build` 还依赖本机 elan 工具链。
三者都进 CI，维护成本高于新增覆盖，且 Eva 的 store 证明与 CBMC 的输入空间
没有互补性。
## Options
1. 保留三套并给 Eva/Lean 也加变异负例。否决：Eva 的语句计数仍是脆弱门禁，
   Lean 没有 C 细化，负例只能证明模型自身。
2. 只保留 CBMC，把所有 `formal/cbmc/*.c` 的 proof 用变异负例守住。选中：
   CBMC 是唯一直接编译生产 C 的有界验证器，负例可以针对每个 harness 注入
   具体故障（放宽边界、绕过 CRC、省略擦除窗口失效、接受过期代际等），
   证明失败即门禁失败。
3. 再用 TLA+ trace replay 补协议与 C 的偏差。选中：TLC 导出边界 trace，
   逐步驱动真实生产 C 并比较投影状态，补上“模型对了但实现漂移”的缺口。
## Decision
- CBMC 保留为唯一的 C 源码级有界验证器，继续覆盖 `formal/cbmc/` 下的十六个
  harness；每个 harness 的 property 数仍 pin 住，防止 proof 静默缩小。
- `tools/check_formal_negatives.sh` 取代 Frama-C 负例：每个 harness 至少一条
  变异，未变异的 control 必须通过，变异体必须让 CBMC 报 `VERIFICATION FAILED`；
  缺少任一 harness 的负例即失败。
- 删除 `formal/frama-c/`（含 Eva harness、WP 玩具契约和负例 fixture）和
  `formal/lean/`（含 lake 工程和四个算术模型），以及只为 Lean 服务的
  `tools/check_lean_manifest.py` 和 WP 的 `tools/check_wp.py`。CI 不再安装
  Frama-C 和 Lean。
- `formal/tla/` 保留六个协议模型；新增 `formal/tla/replay/`：
  - 每个可回放的模型有一个确定性边界 trace 模块和 cfg，终端状态违反
    `Boundary`，TLC 用 `-dumpTrace json` 导出状态和动作。
  - `formal/tla/replay/replay.py` 编译生产 C 适配器，逐步执行同一动作并比较
    消费者可见的投影状态；随后对每模型注入一个 C bug，要求 replay 失败。
  - 六个模型全部回放：PowerSleep（`power_fsm.c`）、Snapshot 与 EnergyPulse
    （`pulse_snapshot.c`/`pulse_store.c`）、DualCoreIpc（`dualcore.c`）、
    BlockTransfer（`components/services/block_transfer/`）和 ProfileGet
    （`nd_profile_store.c` + `nd_ic_profile_generic.c` 的两趟 cursor 接缝）。
- `check:formal-docs` 的清单改为 TLA + CBMC + replay 模块，不再要求 Lean 文件。
## Consequences
- 形式化门禁的工具面缩小到 CBMC 5.12 和 Java/TLA+；本地缺工具时
  `check_formal.sh` 仍按 `--strict` 语义跳过或失败。
- 每个 CBMC harness 的变动必须同步变异负例；新增 harness 没有负例会直接
  失败，这是有意的。
- Frama-C/Eva 的 store 结论（请求范围、窗口状态、设备错误路径）由 CBMC 的
  store harness 承担；Eva 独有的“无符号内容具体化”结论不再保留。
- Lean 的算术结论由 TLA+ 模型和 host 单测承担；不再声称有 Lean 证明。
- BlockTransfer 已有生产 C 状态机，按 BlockTransferTrace 逐步回放；新
  NORMAL GET 重启、重复块、越序块和完成后的块都由 trace 覆盖。
- ProfileGet 的 GET 现在走 `nd_ic_profile_generic.h` 暴露的两趟 cursor 接缝，
  回放把 LegacyConcurrentSpec 的 pass 之间 append 反例直接驱动生产 C；此前
  只有 `targets/metering/idis_single/tests/unit/test_idis_profile_path.c`
  覆盖该 race。
## Evidence
- CBMC 正例：`tools/check_formal.sh` 中十六个 harness 的 `0 of N failed`。
- 变异负例：`tools/check_formal_negatives.sh` 的 `cbmc negatives ok (16 mutations rejected)`。
- TLA+ 模型：`formal/tla/*.tla`，cfg 见同目录。
- Trace replay：`tools/checks/check_tla_replay.sh` 输出
  `replay ok: power_sleep/snapshot/energy_pulse/dual_core_ipc/block_transfer/profile_get`
  及各自的 `injected C bug rejected`。
- 文档清单：`python3 tools/checks/check_formal_docs.py`。
## Reversal conditions
- 若 CBMC 5.12 无法在 ROM 预算允许的时间内覆盖新的存储引擎路径，或某个
  生产契约需要路径敏感/分离逻辑而 CBMC 不可判定，再评估引入一个经过变异
  负例守护的抽象解释器；新工具必须同样有“故障必失败”的负例。
- 若某个 TLA 模型失去生产 C 接缝，先按本 ADR 恢复公开 seam 再回放；不得用
  模型副本代替生产实现，也不得把模型弱化成实现的样子。
- 若 Lean 重新用于 C 细化（例如导出 C 语义并证明细化关系），以新 ADR 恢复，
  不复活旧的算术模型。
