# Proved / Not Proved（seL4 风格诚实声明）

状态：2026-12-28，基于代码基线 `a13f39d3` 的仓库实测静态与构建证据整理。
原则：只写能由仓库脚本复现的事实；已实现不等于已证明，host 孪生不等于硬件实测。
本清单随每个里程碑更新，任何“已验证/已量产就绪”的宣称必须同时列出未证明项。

## 1. 已证明 / 已门禁（Proved & Enforced）

| 项目 | 实测证据（`a13f39d3`） | 复现入口 |
| --- | --- | --- |
| CBMC 源码级有界证明 | `formal/cbmc/*.c` **17** 个 harness；`tools/check_formal.sh` 共 **18** 个验证项（含 store 共享路径与静态存储队列分项） | `tools/check_formal.sh --strict` |
| CBMC 变异负例 | `formal/cbmc/negative/cases.txt` **19** 条可执行负例，control 必过、mutant 必失败 | `tools/check_formal_negatives.sh --strict` |
| TLA+ 模型与真实 C Trace 回放 | `formal/tla/*.tla` **6** 个模型；`formal/tla/replay/*Trace.tla` **6** 个 trace replay，另有 6 个 `*_replay.c` 与 `replay.py` | `tools/check_formal.sh --strict`、`tools/checks/check_tla_replay.sh` |
| libFuzzer 模糊测试 | `tests/fuzz/fuzz_*` **13** 个目标（含 `fuzz_bspatch.cpp`），ASan+UBSan，每目标 seed corpus + 10,000 runs | `tools/checks/check_fuzz.sh --strict --runs 10000` |
| 单元测试资产 | `tests/unit/*.c` **137** 个源文件（其中 `test_*.c` **134** 个）；target 单测：`idis_single` **40** 个 `test_*.c`、`stategrid_single` **17** 个 `test_*.c`；全仓 `test_*.c` **191** 个 | `ctest`（`tools/ci_matrix.py` `host:test`、`host:strict`、`host:sim-san`） |
| 国网验收矩阵子集 | 矩阵 **169** 行，其中 **143** 个 `@case` 已覆盖（A=139），`X=30` 为已登记缺口 | `tools/checks/check_acceptance_matrix.py`、`tools/checks/check_risk_register.py` |
| IDIS 验收 | 17/17 验收用例；`nd_idis_dlms_*` 只在 host 孪生/单测链路验证（见未证明栏） | `targets/metering/idis_single/tests/acceptance/`、`tools/checks/check_idis_audit.py` |
| 多架构与多 RTOS 构建 | 6 个产品 target，覆盖 ARM Cortex-M0、Cortex-M33、RISC-V RV32；裸机 + 5 种 RTOS 薄入口实构建 | `tools/checks/check_multi_soc_matrix.py`、`check-arm.sh`、`check:elf-budgets` |
| ROM/RAM/栈预算门禁 | 18 镜像 ELF 链接期预算与最坏调用图栈；IDIS 四镜像 `< 100 KiB`，国网 link-check `140,399 B` | `tools/check_elf_budgets.py`、`tools/checks/check_idis_firmware.py` |
| 四平面与静态约束 | 单向依赖、0 动态分配、共享层 0 可变全局、公开结构封装、间接调用报告 | `tools/checks/check_layers.py`、`check_units.py`、`check_modules.py`、`check_mutable_globals.py`、`check_user_alloc.py`、`check_public_structs.py` |
| 存量字节兼容 | 172 B EEPROM 能量 golden 逐字节锁定 | `tools/checks/check_legacy_compat.py` |
| 文档与治理一致性 | 文档链接/越界路径扫描、CI 注册表、发布 tag 工具自检 | `tools/check_doc_evidence.py`、`tools/checks/check_ci_registry.py`、`tools/nd.py release tag --self-check` |

## 2. 未证明 / 未覆盖（Not Proved / Open）

| 项目 | 当前事实（`a13f39d3`） | 影响与后续 |
| --- | --- | --- |
| IDIS 生产 DLMS 装配 | `targets/metering/idis_single/app/` 对 `nd_idis_dlms` **0 命中**；`nd_idis_dlms_*` 尚未接入生产收发主路径，仅在 host 孪生/单测中验证 | 生产路径不得宣称标准 DLMS Suite 0 已闭环；计划 M3 接入 `wiring_comm` 并做一致性/篡改/重放验证 |
| 国网掉电窗口 | `PowerOff_Save_data` 最坏 14 次页写下界 **42–70 ms**（3 ms 默认 vs 5 ms 断言），`BOARD_HOLDUP_MS=20 ms` 仅覆盖 128 B brownout delta；完整同步保存未闭环 | 掉电一致性与保持电容未证明；列为 M0 优先闭环项（能量账断言 + HIL 实测） |
| 国网功能矩阵缺口 | 169 行中 `X=30`（P0/P1 缺口均登记于 `docs/risk-register.md`）；含月结/阶梯结算未实现、698 CONNECT 连接状态未实现、升级流程为桩等 | 不得宣称全业务量产覆盖；按风险登记逐项关闭或由产品批准接受 |
| 覆盖率门禁 | 仓库尚无 `gcov/lcov` 覆盖率生成与门禁；`tools/` 中无覆盖率检查器 | 覆盖率目标未证明；计划 M3 接入并按目录下限门禁 |
| DWT / 硬件实测 | 仓库无 DWT `CYCCNT` 或 RV32 `mcycle` 实测桩；WCET/临界区/ISR 延迟为目标推断值 | Host 仿真只证明 pass 数与功能，不证明墙钟实时性；计划 M2 接入实测，G5 台架闭环 |
| G5 HIL 台架 | `status.json` G5 共 **6** 项全部 `pending_hil`（掉电保持、睡眠 µA、LSE/CSS、ESAM 时序、STM32U5/MCXN947 外设、计量台架校准） | 未接台架，不得宣称量产就绪或物理指标达标 |
| 覆盖率/许可/安全证据包 | 尚无 CycloneDX SBOM/SOUP 自动生成、审计证据包、[safety] tier/market 门禁；标准密码库隔离区未引入 | EU CRA 与 L1–L3 安全分级未证明；计划 M3 闭合 |
| 驱动模型治理四件套 | SoC LL 上收、board 数据化与总线/DMA 冲突静态校验、驱动契约套件、热路径 `<=4` 跳抽查尚未完全落地 | 当前仅由 `check_board_contract_drift.py` 守住受控副本漂移；计划 M1 闭合 |
| 异步存储队列与实时调度 | `components/storage/queue/` 静态异步提交队列、S0–S4/满策略/合并/预擦池、5/3/200 ms 时序模型与 CBMC 已落地，IDIS 事件日志试点接入；A 档预算准入主循环与全产品异步迁移未实现 | 全产品主环存储/网络异步化与 RTOS 调度预算仍未证明；按 M2 后续单元推进 |
| 三档产品交付 KPI | 3 天二开脚手架、`nd check --affected` 分级 CI、`nd config explain` ΔROM 未实现 | 3 天交付仅为口径承诺，无自动计时证据；计划 M1 落地 |
