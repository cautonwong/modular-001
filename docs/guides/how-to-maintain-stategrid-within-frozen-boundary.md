# 在冻结边界内维护国网单相表

适用：需要修改 `targets/metering/stategrid_single` 或相关国网 schema，且必须守住 D1/D2/D5 边界与预算。完整台账与 intentional-diff 清单见 [domain-target-boundary.md](../design/domain-target-boundary.md)。当前余量：ROM `191,652 B`，`191,524 + 128`，距 W0-02 `191,736 B` 余 `84 B`。RAM+stack `26,212 B`，距 `26,214 B` 余 `2 B`。

## 1. 先判定是否在冻结范围

冻结目录位于 `targets/metering/stategrid_single/` 下，共 11 个：

`protocol645/`、`protocol698/`、`app/apps/`、`app/events/`、`app/freeze/`、`app/metering/`、`app/protocol/`、`app/tariff/`、`app/adapters/`、`security/`、`tools/`。

基线在 `tools/checks/domain_target_drift_baseline.txt`，当前 **91 个文件 / 24,671 逻辑行**。逻辑行口径是去掉 C 注释、拼接反斜杠续行后的非空行数。冻结内容包括 `protocol645/generated/nd_sg645_record_table.inc`。

- 新协议或业务功能放到 `components/`、`domains/` 或允许扩展的 target 组件，不要放进冻结目录。
- 冻结目录禁止新增文件、删除文件、symlink 或逻辑行增长。也不要把 `components/profiles/stategrid_single` 或 `components/profiles/idis_pack3` 移到 `domains/`。profiles 共 147 个 `.c/.h` 保持原位。
- 可变全局上限为 stategrid `2/1`、idis `9/2`、profiles `0/0` 与 `0/0`。计量树不得新增 `tools/mutable_globals_exceptions.txt` 条目。

检查当前冻结状态：

```sh
python3 tools/checks/check_domain_target_drift.py --self-check
python3 tools/checks/check_domain_target_drift.py
```

预期扫描输出通过：冻结 `91 files / 24671 logical lines`，上限 `stategrid 2/1`、`idis 9/2`、两个 profiles `0/0`。

## 2. 冻结目录内必要修复的 allowlist 流程

只对已存在的冻结文件走流程。先确认最小改动无法移到冻结目录外，并确保文件集合不变且逻辑行不超过基线。

1. 修改文件，保持逻辑行不增长，不新增文件。
2. 在 `tools/checks/domain_target_drift_allowlist.txt` 追加一行，格式为 `path<TAB>reason<TAB>YYYY-MM-DD`。当前登记示例：

   ```text
   targets/metering/stategrid_single/protocol645/upgrade_645_97.c<TAB>D4: make image_read_id_proc row pointers const to remove mutable global<TAB>2026-12-17
   ```

3. 运行 `python3 tools/checks/check_domain_target_drift.py`。任何缺失 allowlist 的内容变化报 `frozen file changed without allowlist entry`。逻辑行增长报 `logical lines ... exceed baseline`。新增或删除文件直接失败。
4. 运行 `python3 tools/checks/check_mutable_globals.py`。冻结目录内修复不得引入新的可变全局。
5. 提交前复核 `docs/design/domain-target-boundary.md` 的相关台账。不要改 `domain_target_drift_baseline.txt` 的文件集合或行数上限来绕过门禁。

## 3. 生成 schema 与生成表

State Grid schema 与生成器入口：

| 文件 | 用途 |
| --- | --- |
| `modules/nd-profiles-stategrid/schemas/stategrid_645.yaml` | 645 记录列集与 DI 定义源 |
| `modules/nd-profiles-stategrid/schemas/stategrid_698.yaml` | profile 698 对象 schema |
| `modules/nd-proto-dl698/schemas/stategrid_698.yaml` | DL698 协议 schema |
| `tools/generators/gen_sg645_record_table.py` | 生成 645 记录表 `.inc` |
| `tools/generators/parameter_table.py` | 从 `nd698_core.c` 提取 698 参数表 YAML |

645 记录表重新生成：

```sh
python3 tools/generators/gen_sg645_record_table.py
python3 tools/generators/gen_sg645_record_table.py --check
```

输出是 `targets/metering/stategrid_single/protocol645/generated/nd_sg645_record_table.inc`。该文件在冻结目录内，内容变化要按第 2 节登记 allowlist，逻辑行不得增长。

698 参数表重新生成与校验：

```sh
python3 tools/generators/parameter_table.py
python3 tools/generators/parameter_table.py --check
```

`parameter_table.py` 默认读取 `targets/metering/stategrid_single/protocol698/nd698_core.c`，写入 `tools/generators/parameter_tables/stategrid_parameter_item.yaml` 与 `stategrid_parameter_item_1.yaml`。如果修改 `nd698_core.c`，该文件在冻结目录内，按第 2 节处理。随后校验生成头文件：

```sh
.local/linux-x86_64/bin/hx schema verify \
  tools/generators/parameter_tables/stategrid_parameter_item.yaml \
  -o components/profiles/stategrid_single/object/param_generated/item
.local/linux-x86_64/bin/hx schema verify \
  tools/generators/parameter_tables/stategrid_parameter_item_1.yaml \
  -o components/profiles/stategrid_single/object/param_generated/item_1
```

全量 HFP bundle 重新生成：

```sh
.local/linux-x86_64/bin/hx schema hfp-bundle gen \
  --module nd-core=modules/nd-core/schemas \
  --module nd-proto-dl698=modules/nd-proto-dl698/schemas \
  --module nd-profiles-stategrid=modules/nd-profiles-stategrid/schemas \
  --module nd-profiles-idis=modules/nd-profiles-idis/schemas \
  --root . \
  --object-gen components/profiles/stategrid_single/object/generated \
  --idis-gen components/profiles/idis_pack3/mapper_idis/generated \
  --write-lock
```

校验同一 bundle：

```sh
.local/linux-x86_64/bin/hx schema hfp-bundle verify \
  --module nd-core=modules/nd-core/schemas \
  --module nd-proto-dl698=modules/nd-proto-dl698/schemas \
  --module nd-profiles-stategrid=modules/nd-profiles-stategrid/schemas \
  --module nd-profiles-idis=modules/nd-profiles-idis/schemas \
  --root . \
  --object-gen components/profiles/stategrid_single/object/generated \
  --idis-gen components/profiles/idis_pack3/mapper_idis/generated \
  --strict-stale
```

同步运行以下检查，确认生成器与 CI lane 一致：

```sh
python3 tools/checks/check_protocol_size.py
python3 tools/checks/check_ci_registry.py
```

`check_protocol_size.py` 也会调用 `hx schema hfp-bundle verify --strict-stale`。不要手改生成器输出。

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
