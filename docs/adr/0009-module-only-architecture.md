# ADR-0009: 以 `module` 为唯一交付边界的多仓演进与 `hx` 包管理方案

- **Status:** Accepted（2026-12-10；由 issue #17 定稿 v2 落库）
- **Date:** 2026-12-10
- **Scope:** `cautonwong/modular-001`（平台底座与产品线）及 `cautonwong/eureka`（`hx` 工具链）
- **Supersedes / Reconciles:** 本记录接受后同步修订 `ENDSTATE.md`、`ARCHITECTURE.md`、`docs/monorepo.md` 与 `AGENTS.md` 中的单仓/本地提交冲突条款

## ADR 七节映射

本文按 issue #17 的 RFC 结构书写，七节对应关系如下，避免复制同一事实：

- **Context:** §一 核心目标与原则；§二 终态架构。
- **Options:** §三 关键决策裁决汇总。
- **Decision:** §二、§三。
- **Consequences:** §四 两步走演进路线图。
- **Evidence:** §二 的归属表、§五 的阶段出口、§六 的回退条件；执行证据在 `evidence/W6-*.md`。
- **Reversal conditions:** §六 回退与止损条件。

---

## 一、核心目标与原则

1. **主干唯一性**：核心底座（`nd-core`）、规约引擎与芯片 HAL 保持唯一官方主干，严禁产品线或外部客户长期 fork 主干。
2. **`module-only` 单一边界**：彻底取消 `component` 概念，**`module` 是唯一的交付、ownership、版本与发布单位**；模块内部一律由 CMake target、公开 include 根与 `cmake/hfp_visibility.cmake` 管理。
3. **开发稳定与外部隔离兼得**：先在单仓内完成逻辑 module 化与边界治理，再按真实外部消费者/产品线独立发版需求触发物理拆仓。
4. **双形态包与法制合规**：支持源码与预编译闭源二进制双形态，但 **Profile S 法制计量镜像禁止不可审计闭源二进制**。
5. **长期确定性复现**：按电表生命周期承诺 **10 年可复现**、归档基建按 **15 年标准**设计，采用“容器 digest + 编译器 hash + `hx` 源码/二进制双归档 + 制品 SHA-256”的 Hermetic 构建体系。

---

## 二、终态架构（Module-Only 拓扑与全量资产归属）

### 2.1 Module 清单、依赖、Owner、版本与 CI 归属（初期 12 个逻辑 Module；RN8XXX 端口新增 `nd-hal-renergy` 后为 13 个）

全仓删除现有 77 个 `component.yaml`，仅在各 `module` 根目录保留 1 份 **`hfp-module.yml`**：
- **严格保持纯 Zephyr `module.yml` 标准字段**（`name`、`build.cmake`、`build.kconfig`、`build.depends`、`blobs` 的标准字段 `path/sha256/type/version/license`），不污染标准 schema；`hx` 同时向后兼容读取外部 Zephyr 仓的 `zephyr/module.yml`。
- **多维 ABI 元组走 Sidecar**：仅含二进制交付的 module（`nd-hal-*`、`nd-algo-*-bin`）在同目录附带 `abi.yml`（并在 `platform-release/artifacts.yml` 汇总），记录 `arch`/`cpu`/`fpu`/`float_abi`/`compiler`/`flags`/`lto`/`libc`/`mod_abi_hash`。
- **职责界定**：`build.depends` 在 Zephyr 中仅声明存在性，`hx` 对其做传递依赖闭包展开与校验属于 **`hx` 扩展能力**（非 Zephyr 原生行为）；module 版本号由 Git tag 承载（`platform-release` pin 精确 SHA），owner 由 `CODEOWNERS` 与下表共同约束。

| Module | 归属内容（映射现有目录） | 依赖 | Owner | 版本策略 | CI 门禁 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `nd-third-party` | `infra/third_party`（CMSIS、RTOS 内核、crypto、`netx` 等） | 无 | 平台 owner | 上游版本 + 内部 patch tag | 许可扫描、严格编译 |
| `nd-core` | `domains/{common, metering, power_control, telemetry}`、`components/{core, services, storage, ipc, mod_abi, security, ai/runner}`、`infra/{boot, drivers, rtos}`、核心 schema、`cmake/hfp_visibility.cmake` | `nd-third-party` | core maintainer | `vMAJOR.MINOR.PATCH`（ABI 破坏升主版本） | 单元/契约/仿真测、CBMC/TLA、ELF 预算、`check:modules` |
| `nd-proto-dl645` | `components/protocol/dl645` + 通用 645 协议 schema | `nd-core` | 协议 owner | `vMAJOR.MINOR.PATCH` | corpus、fuzz、CBMC、参考产品构建 |
| `nd-proto-dl698` | `components/protocol/dl698` + 通用 698 wire/object schema | `nd-core` | 协议 owner | `vMAJOR.MINOR.PATCH` | corpus、fuzz、CBMC、参考产品构建（删 stale `dl645` 声明） |
| `nd-proto-dlms` | `components/protocol/dlms` + 通用 DLMS 协议 schema | `nd-core` | 协议 owner | `vMAJOR.MINOR.PATCH` | corpus、fuzz、CBMC、参考产品构建 |
| `nd-proto-modbus` | `components/protocol/modbus` + 通用 Modbus 协议 schema | `nd-core` | 协议 owner | `vMAJOR.MINOR.PATCH` | corpus、fuzz、参考产品构建 |
| `nd-profiles-stategrid` | `components/profiles/stategrid_single` + 国网对象/持久化 schema | `nd-core`、`nd-proto-dl645`、`nd-proto-dl698` | 国网产品线 maintainer | `vMAJOR.MINOR.PATCH` | profile 单测、点表/复合表生成、参考产品验收 |
| `nd-profiles-idis` | `components/profiles/idis_pack3` + IDIS OBIS schema | `nd-core`、`nd-proto-dlms` | IDIS 产品线 maintainer | `vMAJOR.MINOR.PATCH` | profile 单测、点表生成、参考产品验收 |
| `nd-hal-v85xxp` | `infra/soc/v85xxp` | `nd-third-party` | 平台 owner | `vMAJOR.MINOR.PATCH` | 严格编译、时序、许可、源码清单校验 |
| `nd-hal-st` | `infra/soc/st` | `nd-third-party` | 平台 owner | `vMAJOR.MINOR.PATCH` | 严格编译、时序、许可、源码清单校验 |
| `nd-hal-nxp` | `infra/soc/nxp` | `nd-third-party` | 平台 owner | `vMAJOR.MINOR.PATCH` | 严格编译、时序、许可、源码清单校验 |
| `nd-algo-ai-bin` | 闭源 AI/算法二进制包（公开头 + `hfp-module.yml` + `abi.yml`） | `nd-core`（仅 ABI 契约） | 算法 owner | `vMAJOR.MINOR.PATCH` | ABI negative 测试、SBOM、**仅限 Profile M / 非法制模块** |

> **关键归属说明**：
> - `components/ai/runner`（源码，供 `arc_diag_node` 使用）作为可选内部 CMake target 留在 `nd-core`，与闭源二进制 `nd-algo-ai-bin` 彻底分离。
> - `nd-drivers` 留在 `nd-core` 作为内部 CMake target，不单独拆仓。
> - `infra/boot` 在阶段一作为独立可执行镜像 target 与独立链接脚本留在 `nd-core`（构建产物与 app 解耦）；**一旦 bootloader 安全更新周期需要独立于应用发版，直接提升为独立 `nd-boot` module**。
> - `nd-core` 明确依赖 `nd-third-party`（`infra/rtos`、`infra/boot` 需 CMSIS/RTOS 头文件），消除依赖二义性。

**无环依赖图（DAG）**：

```text
nd-third-party
  ├─ nd-hal-{v85xxp, st, nxp}
  └─ nd-core（含 domains / services / storage / drivers / ai/runner / 核心 schema）
       ├─ nd-proto-{dl645, dl698, dlms, modbus}（各含通用协议 schema，协议间零依赖）
       ├─ nd-algo-*-bin（仅 Profile M / 非法制模块，按 abi.yml + mod_abi_hash 强校验）
       ├─ nd-profiles-stategrid ──▶ nd-proto-dl645, nd-proto-dl698
       └─ nd-profiles-idis      ──▶ nd-proto-dlms
```

**严格/宽容描述符边界（实现记录）**：`modules/<module>/hfp-module.yml` 走严格
解析：未知顶层键、未知 `build.*` 键、非标准 `blobs` 条目、缺失 `name` 或
`build.cmake`、未知依赖分别以 `HFP-DESC-KEY`、`HFP-DESC-BUILD`、`HFP-DESC-BLOB`、
`HFP-DESC-SHAPE`、`HFP-DESC-NAME`、`HFP-DESC-CMAKE`、`HFP-DESC-DEPENDS` 失败。
外部 Zephyr 仓的 `modules/<repo>/zephyr/module.yml` 走宽容解析：接受 `name`、
`build.{cmake,kconfig,cmake-ext,kconfig-ext,depends,settings}`、标准 `blobs`、
`tests`、`twister`，忽略 HFP 不消费的键，只要求 `name`，`build.depends` 供模块图
读取。Zephyr 文件中的 `hfp`/`abi`/`unit(s)` 等 HFP 保留键直接失败
（`ZEPHYR-DESC-HFP-KEY`），malformed `build` 失败（`ZEPHYR-DESC-BUILD`），同一
module 根同时存在两种描述符失败（`HFP-DESC-CONFLICT`），不回退到宽容解析。外部
描述符不进入 13 个 module 的 `ALLOWED` 边表。执行者：
`tools/checks/check_modules.py --self-check`。

### 2.2 全量受跟踪资产归属表（确保无悬空文件）

| 资产路径 | 归属（阶段一逻辑归属 -> 阶段二物理归属） |
| :--- | :--- |
| `domains/`、`components/{core, services, storage, ipc, mod_abi, security, ai/runner}`、`infra/{boot, drivers, rtos}`、`cmake/` | `nd-core` |
| `tests/unit`、`tests/contract`、`tests/sim`、`tests/host`（迁至 `nd-core/tests/host`） | `nd-core/tests` |
| 协议 `tests/corpus`、`tests/fuzz` 及单协议 `formal/{cbmc, tla}` harness | 对应 `nd-proto-*` |
| profile 对象测试、点表 fixture | 对应 `nd-profiles-*` |
| 产品 `boards/`、`config/`、`app/`、`ext/`、`tests/acceptance`、HIL 测试 | 对应 `product-*` |
| `docs/adr/`、架构根文档、`tools/checks/`（核心门禁） | 阶段一留 `nd-core`；阶段二跨仓矩阵门禁、SBOM、兼容矩阵与发布文档归 `platform-release`，单 module 文档与单测跟各自仓 |

### 2.3 `components/protocol/schemas/` 按文件级归属表（消除全局 `nd-schemas` 锁步）

不建全局 `nd-schemas` 根仓；现有 `components/protocol/schemas/` 按文件级拆清所有权（作为 E1.1 多根 schema 的输入契约）：

| 现有文件 | 拆分方式与最终归属 | 理由 |
| :--- | :--- | :--- |
| `ipc_amp.yaml` | 整体归 `nd-core` | AMP IPC POD 属核心底座契约 |
| `mod_abi.yaml` | 整体归 `nd-core` | 模块 ABI 属核心底座契约 |
| `persistence.yaml` | **拆为两份**：通用持久化 envelope 归 `nd-core`；State Grid 布局块归 `nd-profiles-stategrid` | 现文件引用 `components/profiles/stategrid_single/persistence/legacy_energy_record.h`，不能混在 core |
| `stategrid_698.yaml` | **拆为两份**：通用 698 wire/object 定义归 `nd-proto-dl698`；国网对象与 `srcs` 归 `nd-profiles-stategrid` | 避免把产品对象锁死在通用 698 引擎中 |
| `stategrid_645.yaml` | 归 `nd-profiles-stategrid`（通用 645 帧定义按需沉淀在 `nd-proto-dl645`） | 现条目为国网 DI 点表 |
| `idis_obis.yaml` | 归 `nd-profiles-idis` | 产品线 OBIS 对象点表，非通用 DLMS 引擎 |
| `modbus_bms.yaml` | 归 `targets/energy_control/bms_pcs_dualcore`（当前仅 1 个 BMS 产品；多产品复用时再提升为 `nd-profiles-bms`） | BMS/PCS 寄存器映射属产品/产品线，绝不进通用 `nd-proto-modbus` |

### 2.4 发布清单与产品/二开仓形态（默认 2 层）

**默认采用 2 层发布清单**（`platform-release` + `product-*`）；仅当某条产品线真正出现 **>= 3 个并行出货的硬件变体**共享同一 profile 发版列车时，才按需引入 `line-release-*`。

1. **`platform-release`（共享平台发布清单仓，非 module）**：
   - 维护 `west.yml`、`west.lock.yml`（40 位 Git SHA）、`artifacts.yml`（不可变制品库 URL + SHA-256 + 完整 ABI 清单）、`toolchain.yml`（容器镜像 digest + 编译器 hash + `hx` 源码 commit/Rust 工具链/二进制 SHA-256）、`compatibility.yml`（机读 core/protocol 对各 `nd-profiles-*` 的兼容版本区间）、`sbom/` 与矩阵 CI。
   - **兼容矩阵职责边界**：`platform-release` 不 pin `nd-profiles-*` 版本，通过 `compatibility.yml` 声明兼容区间并用矩阵 CI 跑最新已发布 profile 的冒烟验证；**产品 CI 强制校验产品 pin 的 `nd-profiles-*` 满足 `platform-release/compatibility.yml` 区间**，既防止不兼容组合又避免平台发布被产品线锁死。
2. **`product-*` / `customer-*`（下游产品/二开仓，非 module）**：
   - 仅包含 `boards/`、`config/`、`app/`、`ext/`、`acceptance/`、`patches/` 与极简 `west.yml` / `west.lock.yml`。
   - 发布分支/量产 tag 严禁 `revision: main` 或可变分支名。

### 2.5 客户二开与 C 层扩展前置门禁

- **前置门禁**：当前 `parameter_item[]`（323 项 `const` 静态表）与对象表不支持外部扩展；在扩展机制落地前，不承诺客户可不改基础 profile。
- **首选方案**：**`hx schema` 编译期表组合**——产品构建期将选中的 profile 与 customer schema 片段合并生成 `const` 复合对象表与参数表，满足零可变全局、静态分配、确定性 ROM 预算，并通过 `check:public-structs`、`check:mutable-globals` 与 ELF 预算门禁；linker section 仅作最后兜底（须 `const`、排序稳定、容量有界、启动校验）。

---

## 三、关键决策裁决汇总

| # | 决策项 | 最终裁决 |
| :--- | :--- | :--- |
| 1 | `nd-schemas` 归属 | 不拆全局仓，按 2.3 节文件级归属分布；`hx schema` 支持多根与每 module `schema.lock` |
| 2 | `nd-drivers` 归属 | 留在 `nd-core` 作内部 CMake target |
| 3 | `line-release-*` 第三层 | 默认不建，>= 3 个并行硬件变体共享 profile 发版列车时按需建 |
| 4 | 协议 module 拆分 | 终态独立且零横向依赖；先删 stale `dl698->dl645` 声明并补 `declared-but-unused` 检查 |
| 5 | `hfp-module.yml` 规范 | 严格保持纯 Zephyr 标准字段；多维 ABI 元组放 `abi.yml` sidecar / `artifacts.yml` |
| 6 | 长期复现年限与 `hx` 自举 | 10 年承诺 / 15 年归档基建；容器 digest + 编译器 hash + `tools/bootstrap_hx.sh`（源码 commit + 二进制 `.sha256` 双归档） |
| 7 | State Grid 100 KiB vs 192 KiB | 按硬件 BOM 单独拍板，不与拆仓绑定；物理拆 `nd-proto-dl698` 等协议重写与 ROM 收敛后再做 |
| 8 | Profile S 闭源二进制 | 禁止；闭源仅限 Profile M（MPU 隔离）或非法制附加 module |

---

## 四、两步走演进路线图（`modular-001` 与 `eureka` 协同）

> **并行优先级约束**：不阻断当前高优先级工程主线（State Grid ROM 决策、HIL 实测证据、`nd698_core.c` 参数查找热路径优化）；物理拆仓严禁抢在 ROM/协议形态收敛与 profile 扩展点之前。

### 阶段一：仓内逻辑 Module 化 + Hermetic 复现基建（立即启动）

#### 1. `cautonwong/modular-001`
- **Step M1.1（ADR 与根文档对齐）**：将本定稿落库为 `docs/adr/0009-module-only-architecture.md`，同步修订 `ENDSTATE.md`、`ARCHITECTURE.md`、`docs/monorepo.md` 与 `AGENTS.md`，验证 `check:doc-evidence` 通过。
- **Step M1.2（源列表迁移 -> 工具改造 -> 原子删除 77 个 `component.yaml`）**：
  - **先迁后删（禁止直接硬删）**：先把 `infra/soc/v85xxp/v8500` 的 10 个 `exclude` 列表与 `targets/` 下 20 个子组件清单（如 `stategrid_single` 下 16 个子目录）迁入对应 module/product 的显式 `CMakeLists.txt` 源列表，并验证迁移前后各产品编译闭包文件 diff 为零；
  - 在 12 个逻辑 module 根目录落纯标准 `hfp-module.yml`（二进制 module 附 `abi.yml`），删除 `dl698` 过时的 `protocol.dl645` 声明，完成 2.2 节资产归位（含 `tests/host` -> `nd-core/tests/host`）与 2.3 节 schema 文件拆分；
  - **同步改造 6 个依赖工具及 self-check fixture**：`tools/product_manifest.py`、`tools/checks/check_components.py`（替换为 `check:modules`）、`tools/checks/check_component_standard.py`、`tools/checks/check_drivers.py`、`tools/checks/check_multi_soc_matrix.py`、`tools/generators/new_component.py`，在一个原子波次内删除全部 77 个 `component.yaml`。
- **Step M1.3（`check:modules` 负例门禁）**：强制覆盖 5 类负例——**环依赖、越层依赖、`nd-core` 反向依赖 `profiles`（保持当前零依赖不回退）、`used-but-undeclared`、`declared-but-unused`**。
- **Step M1.4（Profile 编译期扩展表）**：配合 `hx schema` 将 `parameter_item[]` 与对象表重构为编译期 schema 片段合并生成的 `const` 复合表（同步消除 O(n) 线性扫描），通过 `check:public-structs`、`check:mutable-globals` 与 ELF 预算门禁。
- **Step M1.5（Hermetic 发布包与 `hx` 自举闭环）**：
  - 落地 `tools/bootstrap_hx.sh`（支持从 `eureka` 固定 commit 源码构建，或下载固定二进制并强制校验 `.sha256`），CI 每次调用 `.local/linux-x86_64/bin/hx` 前必须先过 `.sha256` 校验；
  - 落地 `tools/release_bundle.py` 与固定容器镜像（固定 OS、编译器 hash、CMake、Ninja、Python、`hx` 源码 commit + Rust 工具链 + 二进制 SHA-256），补齐 `SOURCE_DATE_EPOCH`、`-fmacro/debug-prefix-map` 与确定性归档；在两个干净容器与不同路径下构建同一 tag，验证 `.bin` SHA-256 一致。

#### 2. `cautonwong/eureka`（阶段一最小闭环）
- **Step E1.1（多根 Schema 与编译期复合表生成）**：扩展 `rust/protocol-schema/` 支持 2.3 节定义的多 module schema 根、每 module 独立 `schema.lock`，以及 profile + customer 片段合并生成 `const` 复合对象/参数表。
- **Step E1.2（`hfp-module.yml` 依赖闭包与 CMake 接线）**：在 `rust/app/src/west/` 新增 `module_meta.rs` 与 `cmake_gen.rs`，严格按 Zephyr `module.yml` 标准解析 `hfp-module.yml`，实现 `hx` 扩展的 `build.depends` 传递依赖闭包校验/展开并生成 `build/hx_modules.cmake`。

### 阶段二：触发式物理拆仓与完整 `hx` 包管理闭环

**启动触发条件（须同时满足）**：
1. 仓内 13 个逻辑 module DAG 与 `check:modules`（含 5 类负例）全绿；
2. State Grid 协议重写/ROM 决策收敛，且 `profiles` 编译期扩展表门禁就位；
3. 出现真实外部二开消费者、闭源交付需求或拥有独立发版节奏的产品团队。

#### 1. `cautonwong/eureka`（按试点逐步补齐）
- **Step E2.1（原生 Rust `hx blobs` 与 Sidecar `abi.yml` 门禁）**：在 `rust/app/src/west/commands/` 实现 `blobs_cmd.rs`（服务 HAL 与 Profile M/非法制闭源 module），读取 `hfp-module.yml` `blobs:` 与 `abi.yml` 做全维度 ABI 强校验，复用 OCI registry/现有制品库做内容寻址缓存。
- **Step E2.2（完整冻结与主干防覆写门禁）**：扩展 `manifest_cmd.rs`、`update_cmd.rs` 与 `rust/validate-rs/`，支持 `hx manifest --freeze/--check-frozen`、`hx update --frozen`、`hx update --override`（仅本地联调）以及 `hx manifest --check-trunk`（官方 URL 白名单、禁止顶层同名覆写主干仓、补丁 `upstream-pr` 与过期校验）。

#### 2. `cautonwong/modular-001`（按试点逐个物理抽仓）
- **Step M2.1（首批垂直切片试点）**：建立 `platform-release` 仓（含 `compatibility.yml`），优先抽离 1 个 HAL（`nd-hal-v85xxp`）、1 个已收敛的规约仓与 1 个产品仓（`product-metering-sg`），跑通矩阵 CI、双容器复现与回滚预案。
- **Step M2.2（按需扩拆与组织级 CI 门禁）**：验证试点跨仓 lead time 与 CI 耗时不劣于单仓基线 20% 后，再按需抽离其余 `nd-proto-*`、`nd-hal-*`、`nd-profiles-*` 与产品/客户仓，全量启用组织级分支保护、签名 tag 与 `check:modules` 门禁。

---

## 五、回退与止损条件（Reversal Conditions）

满足以下任一条件时暂停物理拆仓并回退至“单仓 + Hermetic Release Bundle”：
- 产品线实际不需要独立发布节奏，多仓矩阵 CI 与跨仓协调开销持续高于单仓基线 20% 以上；
- module 数量膨胀超过约 20 个且缺乏明确独立 owner；
- 长期复现链路（容器 digest + 编译器 hash + `hx` 自举 + 不可变制品库）无法在现有工具链上稳定闭合。

---

## 参考依据
- [Zephyr West Manifest 官方规范](https://docs.zephyrproject.org/west/latest/manifest.html)
- [Zephyr 官方博客：What modules should you add to a manifest allow-list?](https://zephyrproject.org/zephyr-what-modules-should-you-add-to-a-manifest-allow-list/)
- [Zephyr v2.5.0 Release Notes（`module.yml` `build: depends:`）](https://newreleases.io/project/github/zephyrproject-rtos/zephyr/release/v2.5.0-rc1)
- [Zephyr Binary Blobs 官方文档](https://docs.zephyrproject.org/latest/contribute/bin_blobs.html)

