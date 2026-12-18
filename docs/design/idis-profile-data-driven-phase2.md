# IDIS Pack3 数据驱动改造：Phase 2（P2）详细执行规格

- 关联决策：[ADR-0010](../adr/0010-idis-profile-data-driven.md)
- 前置阶段：[Phase 0 执行规格](idis-profile-data-driven-phase0.md)（`1da9091c` 签收）、[Phase 1 执行规格](idis-profile-data-driven-phase1.md)（`b40d4d01` 签收）
- 日期：2026-12-18
- 基线 HEAD：`e970a96c`（基于 P1 代码基线 `b40d4d01`）
- 执行角色：施工方（`modular-001-grok`）；验收方（`hfp-planner`）

## 1. P2 目标与严格边界

P0 与 P1 已将 `nd_idis_profile_table.c`、`nd_ic_register.c`、`nd_ic_data.c` 的手写 `ND_OBIS_*` 全部清零，4 条 IDIS lane ROM 累计净降 `-1,448 / -2,664 / -2,684 / -1,380 B`（最紧余量扩大至 `7,084 B`）。

P2 收口剩余 4 处 IDIS 耦合点，完成 ADR-0010 IDIS 改造闭环：

1. **切片 2A**：`components/profiles/idis_pack3/cosem/classes/nd_ic_script_table.c`（64 处 `ND_OBIS_*` -> **`0`** 处），将 10 张预定义脚本表、50 条脚本、54 条动作全部收口到 schema 与 `.inc`。
2. **切片 2B**：`components/profiles/idis_pack3/cosem/nd_cosem_port.c`（12 处 `ND_OBIS_*` -> **`0`** 处），消除 `local_only_script_table()`、`calendar_state_for()`、扩展寄存器功率因数重定向与计费 profile 计数特判。
3. **切片 2C**：`components/profiles/idis_pack3/cosem/nd_idis_capture.c`（2 处 `data_is_u32` `ND_OBIS_*` -> **`0`** 处），改为查询 P1 在 `nd_ic_data.c` 中预置的 `ND_DATA_FLAG_CAPTURE_U32`。
4. **切片 2D**：`components/profiles/idis_pack3/cosem/classes/nd_ic_association.c`（5 条默认 fallback registry 种子 + 默认 SAP LN），由 schema 生成 `const` 种子表；关联与权限状态机保持稳定 C 代码，`NDRG` 外部注册表与 EEPROM 布局不动。

### 1.1 P2 明确不做（Out of Scope）

- 不重写其余 17 个低耦合 COSEM 状态机类（clock、calendar、function_control、image_transfer 等）。
- 不改 `nd_idis_script_record_t` 持久化格式（`ND_IDIS_SCRIPT_MAGIC` 与 RAM override 槽位布局冻结）。
- 不改 EEPROM 布局（`NDRG 0xD800`、`calibration 0xE400`、`energy 0xE800 / 0xEC00`、`brownout 0xF000 / 0xF080`）与 `NDRG` 360×8 B 二进制格式。
- 不在 `components/profiles/idis_pack3/` 下新增任何 `.c` 或 `.h` 文件；新生成表全部采用 `.inc`。
- 不引入任何函数指针、回调表、可变全局或 `mutable_globals_exceptions.txt` 条目。
- 本规格不触碰 State Grid（State Grid 独立走 [stategrid-profile-data-driven.md](stategrid-profile-data-driven.md)）。

---

## 2. 切片 2A：`nd_ic_script_table.c`（10 表 / 50 脚本 / 54 动作）

### 2.1 生成物与数据结构

- 生成物：`components/profiles/idis_pack3/cosem/generated/nd_ic_script_table.inc`
- Schema 段：在 `modules/nd-profiles-idis/schemas/idis_profile.yaml` 中新增 `script_tables:`（10 项），每项结构如下：
  - `key`：引用 `idis_obis.yaml` 规范符号 key（例如 `ND_OBIS_SCRIPT_TARIFF`），唯一。
  - `local_only`：布尔值，供切片 2B 同步生成 `nd_cosem_port.c` 的本地限定脚本表清单，避免双源维护。
  - `scripts`：脚本列表（可为空，如 `ND_OBIS_SCRIPT_MBUS_PROFILE_CONTROL`），每条含 `id`（`uint16_t`、`1..65535`，表内唯一）与 `actions`（`1..ND_SCRIPT_RAM_ACTIONS` 条）。
  - 每条 `action` 含 `service_id`（`1` = SET、`2` = ACTION）、`class_id`（必须存在于 `nd_cosem_classes.h`）、`target_key`（必须存在于 `idis_obis.yaml`）、`member`（`1..255`）、`param`（十六进制字节数组或字符串编码字节列表，长度 `0..32`，受 `ND_SCRIPT_PARAM_MAX` 硬限制）。
- 生成代码继续填充既有 `nd_script_action_t`、`nd_script_t`、`nd_script_table_t`（`predefined_tables[ND_IDIS_SCRIPT_GEN_TABLE_COUNT]`），并导出：
  - `ND_IDIS_SCRIPT_GEN_TABLE_COUNT`（默认 `10u`）
  - `ND_IDIS_SCRIPT_GEN_SCRIPT_COUNT`（默认 `50u`）
  - `ND_IDIS_SCRIPT_GEN_ACTION_COUNT`（默认 `54u`）
- 在 `nd_ic_script_table.c` 中加入编译期断言：
  - `_Static_assert(ND_IDIS_SCRIPT_GEN_TABLE_COUNT <= ND_SCRIPT_TABLE_MAX, ...)`
- 动作参数字节、表顺序、脚本 ID 与原有 `nd_ic_script_table.c` 100% 字节一致。切换后 `nd_ic_script_table.c` 移除 `#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"`，`ND_OBIS_*` 引用数为 **`0`**。

### 2.2 10 张脚本表与 `local_only` 精确对照

| # | 符号 key | `local_only` | 脚本数 | 动作数 |
| ---: | --- | --- | ---: | ---: |
| 0 | `ND_OBIS_SCRIPT_TARIFF` | `false` | 4 | 8 |
| 1 | `ND_OBIS_SCRIPT_MDI` | `false` | 1 | 1 |
| 2 | `ND_OBIS_SCRIPT_DISCONNECT` | `true` | 4 | 4 |
| 3 | `ND_OBIS_SCRIPT_LOAD_MGMT` | `true` | 8 | 8 |
| 4 | `ND_OBIS_SCRIPT_IMAGE` | `false` | 1 | 1 |
| 5 | `ND_OBIS_SCRIPT_PUSH` | `false` | 8 | 8 |
| 6 | `ND_OBIS_SCRIPT_FUNCTION_CONTROL` | `true` | 8 | 8 |
| 7 | `ND_OBIS_SCRIPT_MBUS_DISCONNECT` | `true` | 8 | 8 |
| 8 | `ND_OBIS_SCRIPT_MBUS_FUNCTION_CONTROL` | `true` | 8 | 8 |
| 9 | `ND_OBIS_SCRIPT_MBUS_PROFILE_CONTROL` | `false` | 0 | 0 |
| **合计** | **10 张表** | **5 张 `local_only`** | **50** | **54** |

---

## 3. 切片 2B：`nd_cosem_port.c` 端口规则表

- 生成物：`components/profiles/idis_pack3/cosem/generated/nd_cosem_port_rules.inc`
- Schema 段：在 `idis_profile.yaml` 中新增 `port_rules:`，全部使用 `idis_obis.yaml` 规范符号 key：
  1. `local_only_script_lns`：直接由 `script_tables[]` 中 `local_only: true` 自动派生（5 条，按 6 字节 LN 升序生成 `const nd_obis_t` 表，二分或小数组查表）。
  2. `calendar_slots`（8 项：4 个 `ND_OBIS_ACTIVITY_CALENDAR{,_1,_2,_3}` + 4 个 `ND_OBIS_SPECIAL_DAYS{,_1,_2,_3}` -> 映射到 `slot 0..3`）：生成 `8 B` 紧凑有序表 `nd_port_calendar_row_t`（`nd_obis_t ln` + `uint8_t slot` + `uint8_t pad` = `8 B` × 8 = `64 B`，`_Static_assert(sizeof == 8u)`）。
  3. `extended_to_register_keys`（2 项：`ND_OBIS_POWER_FACTOR_MIN`、`ND_OBIS_POWER_FACTOR_AVG`）：生成有序 `const nd_obis_t` 表，供 `nd_cosem_port_get()` 与 `nd_cosem_port_action()` 的 `ND_IC_EXTENDED_REGISTER` 分支查询。
  4. `billing_profile_key`（1 项：`ND_OBIS_BILLING_PROFILE`，必须存在于 `profiles[]`）：生成 `static const nd_obis_t nd_port_billing_profile_ln`，供 `nd_cosem_port_action()` 在 `ND_IC_PROFILE_GENERIC` `method_id == 2` 成功时递增 `objects->event.counters[1]`。
- 切换后 `nd_cosem_port.c` 移除 `#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"`，`ND_OBIS_*` 引用数为 **`0`**。

---

## 4. 切片 2C：`nd_idis_capture.c` 收口 `data_is_u32`

1. 在既有头文件 `components/profiles/idis_pack3/cosem/classes/nd_ic_data.h` 中声明只读查询函数：
   ```c
   int nd_ic_data_is_capture_u32(const nd_obis_t *ln);
   ```
2. 在 `components/profiles/idis_pack3/cosem/classes/nd_ic_data.c` 中实现：
   ```c
   int nd_ic_data_is_capture_u32(const nd_obis_t *ln)
   {
       const nd_data_row_t *row = find_data_row(ln);
       return row != NULL && (row->flags & ND_DATA_FLAG_CAPTURE_U32) != 0u;
   }
   ```
3. 在 `components/profiles/idis_pack3/cosem/nd_idis_capture.c` 中包含 `nd_ic_data.h`，删除 `data_is_u32()` 及 `#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"`，将判断点改为调用 `nd_ic_data_is_capture_u32(&capture->ln)`。
4. 切换后 `nd_idis_capture.c` 中 `ND_OBIS_*` 引用数为 **`0`**，且零额外数据表开销。

---

## 5. 切片 2D：`nd_ic_association.c` 5 条默认 fallback registry 种子

- 生成物：`components/profiles/idis_pack3/cosem/generated/nd_ic_association_seeds.inc`
- Schema 段：在 `idis_profile.yaml` 中新增 `association_fallback:`：
  - `client_sap: 16`
  - `sap_ln_key: ND_OBIS_ASSOCIATION`
  - `seeds:`（5 条，每条含 `class_id`、`version`、`key`，均为 `idis_obis.yaml` 规范符号 key）：
    1. `{ class_id: 8, version: 0, key: ND_OBIS_CLOCK }`
    2. `{ class_id: 3, version: 0, key: ND_OBIS_ACTIVE_ENERGY_IMPORT }`
    3. `{ class_id: 15, version: 0, key: ND_OBIS_ASSOCIATION }`
    4. `{ class_id: 64, version: 0, key: ND_OBIS_SECURITY_SETUP }`
    5. `{ class_id: 17, version: 0, key: ND_OBIS_SAP_ASSIGNMENT }`
- 紧凑行结构（`8 B` × 5 = `40 B`）：
  ```c
  typedef struct {
      nd_obis_t ln;
      uint8_t class_id;
      uint8_t version;
  } nd_assoc_seed_row_t;

  _Static_assert(sizeof(nd_assoc_seed_row_t) == 8u,
                 "association seed row must stay 8 bytes");
  ```
- `nd_idis_association_init()` 循环注册生成种子表并设置 `sap_list[0].ln = nd_assoc_default_sap_ln`。其余关联、安全策略与权限状态机保留在稳定 C 代码中不动。
- `nd_idis_registry.c`（运行期外部 `NDRG` 360×8 B blob，EEPROM `0xD800`）保持与编译期表分离；在 `test_idis_association.c` / `test_idis_registry.c` 中补充覆盖契约测试（验证全部 5 条种子与默认 SAP LN 均在 `nd_idis_obis_table.h` 中且 `NDRG` 越界/CRC/calibration 隔离不变）。

---

## 6. 生成器、测试与 Synthetic Overlay 扩展

1. 扩展 `tools/generators/gen_idis_profile_tables.py`：
   - 统一生成并 `--check` 全部 **7 个 `.inc` 文件**：
     `nd_idis_profile_table.inc`、`nd_ic_register_params.inc`、`nd_ic_register_objects.inc`、`nd_ic_data_table.inc`、`nd_ic_script_table.inc`、`nd_cosem_port_rules.inc`、`nd_ic_association_seeds.inc`。
   - `validate_model` 与 `--self-check` 补齐 P2 硬失败负例：脚本表数 `> ND_SCRIPT_TABLE_MAX`、动作参数长度 `> ND_SCRIPT_PARAM_MAX`、无效 `service_id`/`class_id`/未知 `target_key`、脚本表内重复 `script id`、未知 `billing_profile_key` 或非 profile key、`calendar_slots` 越界（`slot > 3`）或重复 key、`association_fallback` 未知 key 或空种子、裸 6 字节 OBIS 注入。
   - 扩展 `merge_overlay` 支持 `script_tables`、`port_rules` 与 `association_fallback` 的覆盖。
2. **Host-only 冻结黄金等价测试**：
   - 在既有 `test_idis_script_table.c`、`test_idis_access.c`（或 `test_idis_association.c`）中补齐 10 张脚本表 / 50 脚本 / 54 动作、8 条 calendar 槽位、5 条 local-only 脚本表、2 条 extended-to-register、5 条 association 种子及 `nd_ic_data_is_capture_u32()` 精准匹配（仅 `ALARM_REGISTER_1` 与 `EVENT_COUNTER_1`）的逐字段黄金断言，不新增 `test_*.c` 文件。
3. **Synthetic 2nd-Order Overlay 扩展**：
   - 扩展 `tests/fixtures/idis_order_overlay_synthetic.yaml` 与 `tools/checks/check_idis_profile_tables.py`，同时编译真实 `nd_idis_profile_table.c`、`nd_ic_register.c`、`nd_ic_data.c`、`nd_ic_script_table.c`、`nd_cosem_port.c`、`nd_idis_capture.c`、`nd_ic_association.c`：
     - 修改 `ND_OBIS_BILLING_PROFILE` 的 LN，验证 `profile_table.inc`、`script_table.inc`（MDI 脚本目标）与 `cosem_port_rules.inc`（`nd_port_billing_profile_ln`）三表原子同步，且执行 MDI 脚本仍能命中并递增 `event.counters[1]`；
     - 在 overlay 中切换某张脚本表的 `local_only` 标志或修改一条脚本动作参数，验证无需改动 `nd_ic_script_table.c` / `nd_cosem_port.c`；
     - 在 overlay 中修改 `CAPTURE_U32` 标志，验证 `nd_idis_capture.c` 行为同步变化；
     - 快照断言 `nd_idis_profile_table.c`、`nd_cosem_port.c`、`nd_idis_capture.c` 与全部 `classes/*.c` 零改动。

---

## 7. P2 验收门禁（G-P2-1..G-P2-5）与收口

| 门禁 | 硬指标 | 验证命令 / 来源 |
| --- | --- | --- |
| **G-P2-1：4-lane ROM** | 分别 `<= 88,672 / 89,044 / 93,460 / 95,316 B`（不高于 P1 基线，全部 `< 102,400 B`） | `./ci.sh` + `tools/check_elf_budgets.py` |
| **G-P2-2：4-lane RAM+stack** | 分别 `<= 41,900 / 43,444 / 47,968 / 50,520 B`，且全部 `<= 52,428 B`（80%） | `./ci.sh` + `tools/check_elf_budgets.py` |
| **G-P2-3：间接调用零增长** | 4 条 IDIS lane `unresolved_indirect_calls <= 68 / 68 / 68 / 68`（零新增） | `tools/check_elf_budgets.py` |
| **G-P2-4：OBIS 清零与全量门禁** | `nd_ic_script_table.c`、`nd_cosem_port.c`、`nd_idis_capture.c` 中 `ND_OBIS_*` 均为 `0`；`nd_ic_association.c` 5 条默认种子零硬编码；0 新 `.c/.h`、0 新 mutable global/exception；host 188/188、strict 186/186、IDIS 验收 17/17、`check_idis_audit.py`（1570/1590, 334/341, 47/47）、`FORMAL_JOBS=2 tools/check_formal.sh --strict`、D1/D2/D5、`check_doc_evidence.py`、`check_evidence_stale.py`、`check_ci_registry.py`、`generate_status_report.py --verify` 全绿 | `./ci.sh` + `tools/check_formal.sh --strict` |
| **G-P2-5：Synthetic Overlay** | `check_idis_profile_tables.py` 7 个 `.inc` 生成/`--check`/`--self-check` 与全量真实 C overlay 编译运行全绿，源码快照零改动 | `check:idis-profile-tables` CI lane |

### 收口记账
- 同步更新 `docs/design/domain-target-boundary.md` LOC 台账与第 10 节、`evidence_revisions.txt`（如改单测）、以及只降不升的预算/status/ROADMAP。
- 清理临时产物，本地提交（不 push），回报实测证据待验收后进入 State Grid 切片。
