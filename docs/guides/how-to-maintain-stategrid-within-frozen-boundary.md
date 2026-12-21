# 在冻结边界内维护国网单相表

适用：需要修改 `targets/metering/stategrid_single` 或相关国网 schema，且必须守住 D1/D2/D5 边界与预算。完整台账与 intentional-diff 清单见 [domain-target-boundary.md](../design/domain-target-boundary.md)。当前余量：ROM `191,652 B`，`191,524 + 128`，距 W0-02 `191,736 B` 余 `84 B`。RAM+stack `26,212 B`，距 `26,214 B` 余 `2 B`。

## 1. 先判定是否在冻结范围

冻结目录位于 `targets/metering/stategrid_single/` 下，共 11 个：

`protocol645/`、`protocol698/`、`app/apps/`、`app/events/`、`app/freeze/`、`app/metering/`、`app/protocol/`、`app/tariff/`、`app/adapters/`、`security/`、`tools/`。

基线在 `tools/checks/domain_target_drift_baseline.txt`，当前 **91 个文件 / 24,671 逻辑行**。逻辑行口径是去掉 C 注释、拼接反斜杠续行后的非空行数。冻结内容包括 `protocol645/generated/nd_sg645_record_table.inc`。

- 新协议或业务功能放到 `components/`、`domains/` 或允许扩展的 target 组件，不要放进冻结目录。
- 冻结目录禁止新增文件、symlink 或总逻辑行增长；允许整文件删除与重写瘦身，但文件集合必须是基线的子集且总文件数、总逻辑行都不得超过基线。也不要把 `components/profiles/stategrid_single` 或 `components/profiles/idis_pack3` 移到 `domains/`。profiles 共 147 个 `.c/.h` 保持原位。
- 可变全局上限为 stategrid `2/1`、idis `9/2`、profiles `0/0` 与 `0/0`。计量树不得新增 `tools/mutable_globals_exceptions.txt` 条目。

检查当前冻结状态：

```sh
python3 tools/checks/check_domain_target_drift.py --self-check
python3 tools/checks/check_domain_target_drift.py
```

预期扫描输出通过：legacy `91 files / 24671 logical lines (baseline 91 / 24671)`，上限 `stategrid 2/1`、`idis 9/2`、两个 profiles `0/0`。

## 2. 冻结目录内删减与必要修复流程

门禁是单调上限守卫，不再需要 allowlist。先确认最小改动无法移到冻结目录外，并确保不新增文件且总逻辑行不超过基线。

1. 修改或删除已存在的冻结文件；允许整文件删除与大幅重写瘦身，但不得新增文件、symlink 或提高总文件数/总逻辑行。
2. 运行 `python3 tools/checks/check_domain_target_drift.py`。新增文件报 `new legacy file not in baseline`，总逻辑行增长报 `legacy logical lines ... exceed baseline`，总文件数增长报 `legacy file count ... exceeds baseline`。
3. 运行 `python3 tools/checks/check_mutable_globals.py`。冻结目录内修复不得引入新的可变全局。
4. 减重波次完成后运行 `python3 tools/checks/check_domain_target_drift.py --ratchet-down`，把基线收紧到当前文件集合与总行数；该命令绝不允许升高基线，并在发现新文件或行数/文件数增长时拒绝写入。
5. 提交前复核 `docs/design/domain-target-boundary.md` 的相关台账。不要手改 `domain_target_drift_baseline.txt` 来绕过门禁；只通过 `--ratchet-down` 仅降不升地收紧。

## 3. 生成 schema 与原生 C11 表

State Grid 常量表入口：

| 文件 | 用途 |
| --- | --- |
| `modules/nd-profiles-stategrid/schemas/stategrid_645.yaml` | 645 记录列集与 DI 定义源 |
| `tools/generators/gen_sg645_record_table.py` | 生成 645 记录表 `.inc` |
| `components/profiles/stategrid_single/object/generated/meta/*.inc` | 5 组对象元数据原生 C11 紧凑表 |
| `tools/generators/parameter_table.py` | 698 参数表切分辅助（CLI 提取已退役） |

645 记录表重新生成：

```sh
python3 tools/generators/gen_sg645_record_table.py
python3 tools/generators/gen_sg645_record_table.py --check
```

输出是 `targets/metering/stategrid_single/protocol645/generated/nd_sg645_record_table.inc`。该文件在冻结目录内，重生成后总逻辑行不得增长，并按第 2 节流程处理；减重后用 `--ratchet-down` 收紧基线。

698 参数表头文件 `components/profiles/stategrid_single/object/param_generated/` 与对象元数据 `.inc` 均为原生 C11 常量表，由 `ctest` 的 `test_schema_generated`、`test_sg698_order_overlay` 与参数表检查校验；修改 `nd698_core.c` 参数表时同步更新对应头文件与测试。`test_sg698_order_overlay` 用 `-I tests/fixtures/sg698_order_overlay` 覆盖纯 C 表头编译真实对象源文件，证明订单改元数据不改类 `.c`。

运行以下检查，确认常量表与 CI lane 一致：

```sh
python3 tools/checks/check_param_tables.py \
  --source targets/metering/stategrid_single/protocol698/nd698_core.c \
  --elf build/ci-host/firmware_sim
python3 tools/checks/check_protocol_size.py
python3 tools/checks/check_ci_registry.py
```

`check_protocol_size.py` 将 `components/profiles/stategrid_single/object/generated/` 下的原生 C11 表排除出手写行数棘轮，改由 C 单元测试校验其不变量。

## 4. 修改 `board/` 时过 7 维契约

`tools/checks/check_board_contract_drift.py` 读取 `tools/checks/board_contract_baseline.json`，覆盖 7 维：引脚、时钟/定时器、存储布局、启动行为、EEPROM page write/hold-up、总线模式、受控复制结构。当前契约有 59 条 shared、15 条 intentional diff、38 条 pins、board 文件 39/39。

运行检查：

```sh
python3 tools/checks/check_board_contract_drift.py --self-check
python3 tools/checks/check_board_contract_drift.py
```

修改流程：

1. 确认不需共享驱动层。两个 `board/` 目录是独立常规文件副本。禁止 board 目录或文件 symlink、跨 target `#include`、共享驱动 include、`board_ops`、`device_ops`、`driver_registry`、`register_driver`、`driver_ops`。
2. 修改两个 target 中相同的共享行为。两个 target 必须得到同一事实值。单边变化报 `unregistered intentional diff`，双边同步变化报 `contract value drift`。
3. 需要新增或改变有意差异时，在 `tools/checks/board_contract_baseline.json` 的 `intentional_diffs` 中添加或修改条目。每条包含 `key`、`dimension`（a 到 g）、精确的 `idis`/`stategrid` 结构化值、`reason` 与 `invariant`。同时在 `docs/design/domain-target-boundary.md` 第 9 节同步精确清单。
4. 增加或删除 board 文件要登记 `structure.board_files` intentional diff，并重新评估 D5 受控复制文件集。不要删除 `cpu_v85xxp_isr.c` 或破坏两边的命名约定。
5. 重新运行 `--self-check` 与扫描。检查器会拒绝 symlink、跨 target include、共享驱动 token 与所有未登记差异。

## 5. 收口

```sh
python3 tools/check_elf_budgets.py --build-root build --only stategrid_gnu_linkcheck
python3 tools/checks/check_domain_target_drift.py
python3 tools/checks/check_board_contract_drift.py
python3 tools/checks/check_mutable_globals.py
./ci.sh
```

stategrid 预算余量只有 ROM `84 B` 与 RAM+stack `2 B`。任何增加代码或常量的改动先看预算报告，不能增长时先减重或做预算决策。
