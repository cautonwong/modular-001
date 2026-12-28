# 验证资产两档分层（Verification Tiers）

本文把全仓验证资产分为 `REFERENCE` 与 `LEGACY` 两档：`REFERENCE` 面向平台能力与共享
回归，`LEGACY` 面向存量国网/IDIS 产品语义等价与字节兼容。两档资产共享全产品线，
`REFERENCE` 资产不得声明依赖 `LEGACY` 专属路径。

门禁：`tools/checks/check_verification_tiers.py`，CI 标签 `check:verification-tiers`。

| 资产 | 路径 | 档位 | 依赖/说明 |
| --- | --- | --- | --- |
| 共享领域/组件单测 | `tests/unit` | REFERENCE | ctest 共享单元与回归夹具 |
| 主机组合孪生 | `tests/host` | REFERENCE | host_runner / idis_host_runner 组合根 |
| 平台与 RTOS 契约 | `tests/contract` | REFERENCE | 裸机与五 RTOS 静态入口契约 |
| CBMC 有界证明 | `formal/cbmc` | REFERENCE | 含变异负例基线 |
| TLA+ 模型与 C Trace 回放 | `formal/tla` | REFERENCE | 状态机模型与真实 C 回放 |
| libFuzzer 目标 | `tests/fuzz` | REFERENCE | ASan+UBSan 模糊测试语料 |
| 多架构平台矩阵 | `tests/platform` | REFERENCE | 多 SoC 与多 RTOS 共享源构建 |
| 存量国网 EEPROM golden | `targets/metering/stategrid_single/legacy_compat` | LEGACY | 172 B 能量记录逐字节兼容 |
| 存量国网验收子集 | `targets/metering/stategrid_single/tests/acceptance` | LEGACY | 143 个 `@case` 业务验收 |
| 国网验收矩阵 | `docs/firmware-acceptance-matrix.md` | LEGACY | 169 行能力矩阵与 X=30 缺口台账 |
| 存量字节兼容门禁 | `tools/checks/check_legacy_compat.py` | LEGACY | golden 与原生 C11 gold 对照 |
| 共享验收驱动 | `tests/acceptance` | LEGACY | 验收脚本运行框架 |
