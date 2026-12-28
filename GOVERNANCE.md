# 单主干治理宪章（GOVERNANCE）

状态：2026-12-28 v1.0，基线 `a13f39d3`。本文件与 [ARCHITECTURE.md](ARCHITECTURE.md)、
[ENDSTATE.md](ENDSTATE.md) 同级；架构条款见
[docs/ARCHITECTURE-SPEC-v1.1.md](docs/ARCHITECTURE-SPEC-v1.1.md)，
协作与本地门禁见 [AGENTS.md](AGENTS.md)。

本宪章约束 100 条非 Linux 嵌入式产品线的共同主干：差异靠配置与组合根表达，不靠分支；
发布靠不可变 tag 加证据包，不靠冻结分支；所有治理动作必须落入可复现门禁或明确登记。

## 1. 十二条单主干宪法

1. **永远单主干。** 全平台只有一个长期主干；所有产品线、客户与行业共享同一个提交历史。
2. **禁止产品线分支与产品线主干。** 不得建立 `product/<线>` 一类长期分支承载产品差异；
   唯一允许的长期例外是平台火车 RC 稳定分支，寿命 `<= 2` 周，且只收修复（LTS 同样只收修复）。
3. **差异走阶梯，不走 `#ifdef`。** 从轻到重：订单 overlay → `product.toml` → `board/`
   数据 → 端口实现 → 新组件。共享层禁止 `#ifdef 客户X`；`check_legacy_symbols.py`
   与代码评审拦截并指路。
4. **短命分支。** 开发分支建议 `<= 2` 天，超过 `3` 天自动提醒；单 PR 单意图；rebase 合回
   主干后立即删除。大型结构重构走 Branch-by-Abstraction，拆成可独立合入的小提交渐进合入，
   不为重构单独开长期分支。
5. **破坏性变更 expand-contract。** API/ABI 变更分三步：先扩展（新增兼容路径）、再迁移
   全部消费者、最后收缩删除旧路径；改 API 者必须修全部消费者，不得留悬空调用。
6. **合并队列测合并结果。** 合并前在最新主干上重放受影响的构建与测试；用依赖图选择受影响
   测试（`check:affected`，规划 M1），不靠全量重跑拖慢日常合并，也不靠“本地过了”代替合并后验证。
7. **CODEOWNERS 分片审批。** `.github/CODEOWNERS` 按四平面与核心工具分片；默认所有者
   `@cautonwong`。分片所有者对跨平面、公开 ABI、预算与规范变更有审批权。
8. **tree-sheriff 回滚权。** 每日值班 tree-sheriff 可在主干回归时立即回滚或 revert 破坏性
   提交，无需等待作者；回滚后按正常 PR 重新合入并补回归守卫。
9. **发布即 tag。** 每个产品线独立打 tag：`rel/<line>/<product>/v<major>.<minor>.<patch>`，
   必须打在主干 commit 上，由 `tools/nd.py release tag` 校验命名、目标 `product.toml`、commit
   可解析与工作树干净。法制冻结冻结 tag 与证据包，不冻结分支。
10. **热修复先回主干。** 修补必须先进主干，再从主干 commit cherry-pick 到对应发布 tag 形成
    补丁 tag（`vX.Y.Z+1` 或下一 patch）；禁止在发布分支上直接形成未回主干的独立历史。
11. **客户定制三档。** 轻量差异走 overlay；需要独立交付仓的只允许私有 target 仓（仅含组合根，
    钉住已发布 tag）；需要运行时隔离的走 `components/mod_abi` 插件 ABI。共享层改动必须先
    泛化进主干，再供三档消费。
12. **验证分档与 HIL 发布门。** 验证资产按 `REFERENCE`（参考验证/构建矩阵/孪生）与
    `LEGACY`（存量兼容/字节 golden/验收矩阵）两档维护并共享全产品线；HIL 真机台架只作发布门，
    未闭环项保持 `pending_hil`，不得写成已验证。

## 2. 分支纪律

- 分支命名：`feat/<unit-id>-<short>`、`fix/<short>`、`docs/<short>`；一分支一意图。
- 开分支前从最新主干切出；提交前 rebase 到最新主干并跑聚焦门禁。
- 分支超过 `3` 天由 CI/夜间任务提醒；提醒不自动合并，也不以“卡 48 小时”替代小步拆分。
- 禁止在主干直接开发；主干只接受通过合并队列与 CODEOWNERS 审批的 PR/合并。
- 大型结构重构（如存量产品 `app/` 拆除）用 Branch-by-Abstraction：先引入抽象缝与等价测试，
  再逐块替换，每一步可独立回滚。

## 3. 合并与回滚规则

- 合并前门禁：静态检查（`check_layers.py`、`check_units.py`、`check_modules.py`、
  `check_mutable_globals.py`、`check_public_structs.py` 等）、受影响单测、形式化与 fuzz
  （按改动面选择分档）、`git diff --check`。
- 合并后必须在目标主干重跑守卫与受影响门禁；单批通过不等于合并后通过。
- 回滚对象是提交或 PR，不是分支；回滚必须附带原因、影响面与新增回归守卫。
- 破坏性提交由 tree-sheriff 立即 revert；修复走新提交，不重写已推送主干历史。

## 4. 发布 tag 与回滚

- tag 格式：`rel/<line>/<product>/v<major>.<minor>.<patch>`，三段整数不得前导零。
- tag 必须指向主干 commit；`targets/<line>/<product>/product.toml` 必须存在；创建时工作树干净。
- 工具：`python3 tools/nd.py release tag --tag rel/<line>/<product>/vX.Y.Z --dry-run` 干跑校验；
  去掉 `--dry-run` 在本地创建轻量 tag（本仓库红线：只做本地操作，禁止 push）。
- 发布 tag 附带证据包（SBOM/SOUP、验收/形式化/fuzz 记录、Proved/Not Proved、HIL 状态）；
  法制计量冻结冻结 tag 与证据包，永不冻结开发分支。
- 回滚发布：不移动已发布 tag；以新 patch 版本发布修复，或撤销 tag 并记录事故证据。

## 5. 客户定制与三档边界

| 档位 | 形态 | 约束 |
| --- | --- | --- |
| 档 1：overlay | 订单配置/覆写表 | 不进共享源码，不改主干不变量 |
| 档 2：私有 target 仓 | 仅含组合根 `targets/<line>/<product>/`，钉住已发布 tag | 共享层缺陷先泛化进主干，不在私有仓打补丁分叉 |
| 档 3：插件 ABI | `components/mod_abi/` 版本化纯 POD 服务表 | 只追加版本化 ABI，内部指针不逃逸 |

## 6. 验证分档

- `REFERENCE`：多 SoC/多 RTOS 构建矩阵、host 孪生、CBMC/TLA+/fuzz、形式化负例；
  面向平台能力证明与回归。
- `LEGACY`：存量验收矩阵（国网/IDIS）、172 B EEPROM 字节兼容 golden、协议一致性；
  面向存量产品语义等价。
- 两档资产共享全产品线；新增领域必须带不变量证明或登记不可证理由（见
  `docs/PROVED-NOT-PROVED.md`）。
- HIL 只作发布门：掉电保持窗、睡眠电流、时钟失效、ESAM 时序、计量校准、抖动直方图；
  未接台架的产品保持 `pending_hil`，不得宣称量产就绪。
