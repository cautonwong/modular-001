# IDIS Pack3 数据驱动改造：Phase 0 详细执行规格

- 关联决策：[ADR-0010](../adr/0010-idis-profile-data-driven.md)
- 日期：2026-12-17
- 基线 HEAD：`58c410d8`（D1–D6 收口基线，见 [domain-target-boundary.md](domain-target-boundary.md) 第 10 节）
- 执行角色：施工方（`modular-001-grok`）；验收方（`hfp-planner`）

## 1. Phase 0 目标与严格边界

Phase 0 是一次**可止损的最小垂直切片实测**，目标是在不触碰 State Grid、不破 D1/D2/D5 门禁、不破 ROM/RAM/间接调用预算的前提下，验证“schema 符号 key + 紧凑 `const` `.inc` 表 + 稳定类 C 语义”在真实 Cortex-M0 4 条 IDIS 固件 lane 与 host 回归中是否成立。

### 1.1 Phase 0 范围内

1. **基线实测复核**：采集并记录 4 条 IDIS lane 的 ROM、RAM+stack、`unresolved_indirect_calls` 实测基线与待改文件 LOC 基线。
2. **OBIS 双源清账**：将 `components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h`（+ `.c`）与 `modules/nd-profiles-idis/schemas/idis_obis.yaml` 之间的 47 符号 / 91 唯一 OBIS 差额逐项对账归位，0 静默丢失。
3. **Schema 与确定性生成器**：新增 `modules/nd-profiles-idis/schemas/idis_profile.yaml` 与 `tools/generators/gen_idis_profile_tables.py`（支持生成、`--check`、`--self-check`、`--overlay`）。
4. **两条垂直切片切换**：
   - 切片 A：`components/profiles/idis_pack3/cosem/nd_idis_profile_table.c`（22 个 profile 描述符、96 项 `capture_pool`、22 个冻结 pre-v4 `legacy_base_offsets`、编译期布局断言）。
   - 切片 B：`components/profiles/idis_pack3/cosem/classes/nd_ic_register.c` 的参数子表（仅 10 个 `param_kind_t` 参数寄存器；其余 PQ stat / average / energy / measurement 留到 P1）。
5. **验证矩阵与止损门**：host-only 双表等价单测、持久化与 `layout_version` 正反例测试、`NDRG` 覆盖契约测试、synthetic 2nd-order overlay 零改动证明、全量 `./ci.sh` 与 5 条止损门实测报告。

### 1.2 Phase 0 明确不做（Out of Scope）

- 不改 `components/profiles/stategrid_single/**`、`targets/metering/stategrid_single/**`、`modules/nd-profiles-stategrid/**`。
- 不改 D1/D2 冻结目录与 D5 板级受控复制文件。
- 不改 P1/P2 目标文件：`nd_ic_data.c`、`nd_ic_script_table.c`、`nd_cosem_port.c`、`nd_idis_capture.c`、`nd_ic_association.c`，以及其余 17 个 COSEM 类。
- 不新增 `nd_attr_desc_t`、`nd_method_desc_t`、`nd_value_port_t` 或任何函数指针分发表。
- 不改 EEPROM 布局（`NDRG 0xD800`、`calibration 0xE400`、`energy 0xE800 / 0xEC00`）与 `NDRG` 二进制格式。
- 不在 `components/profiles/idis_pack3/` 下新增任何 `.c` 或 `.h` 文件（新生成表全部采用 `.inc`）。

---

## 2. Step 0.1：动手前的基线复核

在修改任何源码之前，施工方必须在基线 `58c410d8` 上实测并记录以下数值，作为止损门对比基准：

1. 已在基线 `58c410d8`（`4027072c` 文档提交）上通过 `./ci.sh` 与 `tools/check_elf_budgets.py` 实测复核 4 条 IDIS lane 基线（施工方动手前可复跑确认环境一致）：
   - `idis_single_baremetal_poll`：ROM `90,120 B`、RAM+stack `41,900 B`（stack `4,656 B`）、`unresolved_indirect_calls = 68`
   - `idis_single_baremetal_irq`：ROM `91,708 B`、RAM+stack `43,444 B`（stack `4,656 B`）、`unresolved_indirect_calls = 68`
   - `idis_single_freertos_poll`：ROM `96,144 B`、RAM+stack `47,968 B`（stack `4,296 B`）、`unresolved_indirect_calls = 68`
   - `idis_single_freertos_irq`：ROM `96,696 B`、RAM+stack `50,520 B`（stack `4,296 B`）、`unresolved_indirect_calls = 68`
2. 实测 `tools/checks/check_idis_ids.py` 基线：`202 constants, 252 OBIS tuples`（含 1 处宏形参匹配，实际有效符号 201 个）；实测 `tools/checks/check_idis_audit.py` 基线：`attributes 1570/1590, methods 334/341, scripts 47/47`。
3. 记录以下文件修改前 `wc -l`：
   - `components/profiles/idis_pack3/cosem/nd_idis_profile_table.c`（基线 `521` 行）
   - `components/profiles/idis_pack3/cosem/classes/nd_ic_register.c`（基线 `812` 行）
   - `components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h`（基线 `265` 行）
   - `components/profiles/idis_pack3/mapper_idis/nd_idis_ids.c`（基线 `18` 行）

---

## 3. Step 0.2：OBIS 双源清账（`nd_idis_ids.h` vs `idis_obis.yaml`）

在 `58c410d8` 实盘扫描结果如下：

- `modules/nd-profiles-idis/schemas/idis_obis.yaml`：共 **`154`** 个标量对象，全部唯一，且与 `nd_idis_ids.h` 中同名常量的 6 字节 OBIS **0 处不一致**。
- `components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h` + `nd_idis_ids.c`：共 **`201`** 个有效常量/数组符号，展开为 `252` 个 OBIS 元组，去重后共 **`245`** 个唯一 OBIS。
- 差额总计 **`47`** 个头文件符号，对应 **`91`** 个缺失唯一 OBIS 与 **`7`** 处已有标量的别名重叠，分类如下：

| 类别 | 符号（`nd_idis_ids.h` / `.c`） | 维度 | 元组数 | 缺失唯一 OBIS | 重叠已有 YAML 标量 | Phase 0 归位规则 |
| --- | --- | --- | ---: | ---: | ---: | --- |
| M-Bus 标量 | `ND_OBIS_MBUS_VALUE_{1..4}_{1..8}` | 32 个标量 | 32 | 32 | 0 | 全部以同名唯一 key 入规范对象字典（`0-{1..4}:24.2.{1..8}.255`） |
| 纯别名数组 | `ND_OBIS_PROFILE_STATUS_MBUS[4]` | 4 | 4 | 0 | 4（`ND_OBIS_PROFILE_STATUS_MBUS_1..4`） | 不新增重复对象；在 schema `aliases`/`arrays` 段引用上述 4 个 key |
| 部分重叠数组 | `ND_OBIS_ACTIVITY_CALENDARS[4]` | 4 | 4 | 3（`[1..3]`） | 1（`ND_OBIS_ACTIVITY_CALENDAR`） | 补齐 3 个规范 key（`ND_OBIS_ACTIVITY_CALENDAR_{1,2,3}`），数组视图引用 4 个 key |
| 部分重叠数组 | `ND_OBIS_SPECIAL_DAYS_TABLES[4]` | 4 | 4 | 3（`[1..3]`） | 1（`ND_OBIS_SPECIAL_DAYS`） | 补齐 3 个规范 key（`ND_OBIS_SPECIAL_DAYS_{1,2,3}`），数组视图引用 4 个 key |
| 部分重叠数组 | `ND_OBIS_EVENT_COUNTERS[12]` | 12 | 12 | 11（`[1..11]`） | 1（`ND_OBIS_EVENT_COUNTER_1`） | 补齐 11 个规范 key（`ND_OBIS_EVENT_COUNTER_{2..12}`），数组视图引用 12 个 key |
| 缺失数组 | `ND_OBIS_DEVICE_IDS[6]` | 6 | 6 | 6 | 0 | 补齐 6 个规范 key（`ND_OBIS_DEVICE_ID_{0..5}`），数组视图引用 6 个 key |
| 缺失二维数组 | `ND_OBIS_MBUS_DEVICE_IDS[4][2]` | 4×2 | 8 | 8 | 0 | 补齐 8 个规范 key（`ND_OBIS_MBUS_DEVICE_ID_{1..4}_{0,1}`），数组视图引用 8 个 key |
| 缺失数组 | `ND_OBIS_MBUS_EVENT_OBJECTS[4]` | 4 | 4 | 4 | 0 | 补齐 4 个规范 key（`ND_OBIS_MBUS_EVENT_OBJECT_{1..4}`），数组视图引用 4 个 key |
| 缺失数组 | `ND_OBIS_PQ_SAG_{COUNT,DURATION,MAGNITUDE}[3]` | 3×3 | 9 | 9 | 0 | 补齐 9 个规范 key（`_L1/_L2/_L3`），数组视图按相序引用 |
| 缺失数组 | `ND_OBIS_PQ_SWELL_{COUNT,DURATION,MAGNITUDE}[3]` | 3×3 | 9 | 9 | 0 | 补齐 9 个规范 key（`_L1/_L2/_L3`），数组视图按相序引用 |
| 缺失数组 | `ND_OBIS_FIRMWARE_IDS[3]` | 3 | 3 | 3 | 0 | 补齐 3 个规范 key（`ND_OBIS_FIRMWARE_ID_{0..2}`），数组视图引用 3 个 key |
| 缺失数组 | `ND_OBIS_FIRMWARE_SIGNATURES[3]` | 3 | 3 | 3 | 0 | 补齐 3 个规范 key（`ND_OBIS_FIRMWARE_SIGNATURE_{0..2}`），数组视图引用 3 个 key |
| **合计** | **47 符号** | — | **98** | **91** | **7** | **规范唯一 OBIS 合计 `154 + 91 = 245`，0 静默丢失** |

### 清账约束

1. 将上述 `91` 个缺失规范对象补入 `modules/nd-profiles-idis/schemas/idis_obis.yaml`（总计 `245` 个唯一对象，按名称排序），使用 `.local/linux-x86_64/bin/hx schema hfp-bundle gen --write-lock` 同步刷新 `components/profiles/idis_pack3/mapper_idis/generated/nd_idis_obis_table.h`（`ND_IDIS_OBIS_COUNT 245u`）与 `modules/nd-profiles-idis/schemas/schema.lock`。
2. `tests/unit/test_schema_generated.c` 仍需通过（严格升序与查找测试）；`tools/checks/check_protocol_size.py` 中的 `hx schema hfp-bundle verify --strict-stale` 必须通过。
3. Phase 0 中 `nd_idis_ids.h` / `nd_idis_ids.c` 保留给未切换的 P1/P2 类与 target 测试继续使用，但由 `gen_idis_profile_tables.py --check` 交叉校验：`nd_idis_ids.h` + `.c` 中每一条 OBIS 必须与 `idis_obis.yaml` 中的对应规范 key 字节完全一致，防止 Phase 0 期间再次漂移。

---

## 4. Step 0.3：Schema 与生成器设计

### 4.1 文件落点（零新增 `.c/.h`）

| 路径 | 角色 | 说明 |
| --- | --- | --- |
| `modules/nd-profiles-idis/schemas/idis_obis.yaml` | 规范对象字典（已有） | 唯一 OBIS 真相源（245 个唯一符号 key -> 6 字节 OBIS）；由 `hx` 校验 |
| `modules/nd-profiles-idis/schemas/idis_profile.yaml` | Profile 与参数元数据（新增） | 仅引用 `idis_obis.yaml` 中的符号 key，禁止手抄 6 字节 OBIS |
| `tools/generators/gen_idis_profile_tables.py` | 确定性生成器（新增） | 仿照 `tools/generators/gen_sg645_record_table.py`，支持默认生成、`--check`、`--self-check`、`--overlay` |
| `components/profiles/idis_pack3/cosem/generated/nd_idis_profile_table.inc` | 生成物（新增 `.inc`） | 被 `nd_idis_profile_table.c` `#include` |
| `components/profiles/idis_pack3/cosem/generated/nd_ic_register_params.inc` | 生成物（新增 `.inc`） | 被 `nd_ic_register.c` `#include` |
| `tests/fixtures/idis_order_overlay_synthetic.yaml` | 合成第二订单 fixture（新增） | 供 CI overlay 零改动门禁使用 |

### 4.2 `idis_profile.yaml` 最小结构（Phase 0）

```yaml
version: 1
profile: idis_pack3
flash_layout:
  layout_version: 4
  sector_bytes: 4096
  slot_bytes: 128
  flash_budget_bytes: 655360          # 640 KiB
  release_marker_offset: 0x9F000
  release_marker_bytes: 4096
  max_captures_per_profile: 16        # 对应 ND_IDIS_PROFILE_MAX_CAPTURES
profiles:
  - key: ND_OBIS_BILLING_PROFILE
    flash_offset: 0x00000
    region_bytes: 8192
    capacity: 13
    capacity_envelope: 32             # ((region_bytes / 4096) - 1) * 32
    legacy_base_offset: 0x00000
    capture_period: 0
    compressed: true
    delta: false
    captures:
      - { class_id: 8, key: ND_OBIS_CLOCK, attr_id: 2 }
      - { class_id: 3, key: ND_OBIS_ACTIVE_ENERGY_IMPORT, attr_id: 2 }
      - { class_id: 3, key: ND_OBIS_ACTIVE_ENERGY_EXPORT, attr_id: 2 }
      - { class_id: 3, key: ND_OBIS_REACTIVE_ENERGY_IMPORT, attr_id: 2 }
      - { class_id: 3, key: ND_OBIS_REACTIVE_ENERGY_EXPORT, attr_id: 2 }
  # ... 共 22 个 profile，全部显式列出
register_params:
  - key: ND_OBIS_CLOCK_SHIFT_LIMIT
    kind: PARAM_CLOCK_SHIFT
    scaler: 0
    unit: 7
    reset_default: 60
    max_value: 3600
    flags: [WRITABLE, RESETTABLE, NEEDS_CLOCK]
  # ... 共 10 个参数寄存器
```

### 4.3 生成器硬失败校验（全部纳入 `--self-check`）

`tools/generators/gen_idis_profile_tables.py` 在生成和 `--check` 前必须执行以下硬检查，任意一条失败返回非 0 且不写输出文件：

1. **对象字典完整性**：`idis_obis.yaml` 中无重复 `name`、无重复 6 字节 OBIS、每字节 `0..255`；无手抄 6 字节数组出现在 `idis_profile.yaml`。
2. **引用有效性**：`profiles[].key`、`profiles[].captures[].key`、`register_params[].key` 均必须存在于规范对象字典（含 overlay 合并后的对象表）；`profiles[].key` 唯一、`register_params[].key` 唯一。
3. **Flash 持久化偏移契约**：
   - `flash_offset % sector_bytes == 0`、`region_bytes % sector_bytes == 0`、`region_bytes >= 2 * sector_bytes`。
   - `capacity >= 1` 且 `capacity <= capacity_envelope`，其中 `capacity_envelope == ((region_bytes // sector_bytes) - 1) * (sector_bytes // slot_bytes)`。
   - `PROFILE_REGION_BYTES(capacity) <= region_bytes`（保持既有宏公式约束）。
   - 任意两 profile 区间 `[flash_offset, flash_offset + region_bytes)` 严格互不重叠。
   - 全部 `flash_offset + region_bytes <= release_marker_offset`，且 `release_marker_offset + release_marker_bytes <= flash_budget_bytes`。
   - **偏移漂移锁**：生成器内置或比对冻结的 `v4` offset 锚点表（22 项）；当 `layout_version == 4` 时，任何既有 profile 的 `flash_offset` 或 `legacy_base_offset` 变动均**硬失败**，必须显式 bump `layout_version` 并提供迁移标记方可放行。
4. **Capture 与参数合法性**：
   - 每 profile `1 <= len(captures) <= max_captures_per_profile`，`class_id` 为已知 COSEM IC 常量，`attr_id >= 1`。
   - `register_params[].kind` 属于已知枚举集合，无重复 `kind`；`scaler` 在 `[-128, 127]`、`unit` 在 `[0, 255]`、`reset_default` 在 `[0, 65535]`。
5. **与 `nd_idis_ids.h` 双源一致性校验**（默认模式与 `--check` 模式启用，overlay 模式跳过）：确保 `nd_idis_ids.h` + `.c` 所有元组都能映射到 `idis_obis.yaml` 且 0 字节偏差。

---

## 5. Step 0.4：Phase 0 两条切片的精确黄金表与数据结构

### 5.1 切片 A：22 个 Profile 的冻结 v4 / pre-v4 黄金表

从 `components/profiles/idis_pack3/cosem/nd_idis_profile_table.c` 提取的精确字节布局（总末端 `0x9B000`，距 `0x9F000` release marker 保留 `16,384 B`）：

| # | 符号 key | `capacity` | `envelope` | `flash_offset` | `region_bytes` | `end` | `legacy_base_offset` | `period` | `comp/delta` | `captures` |
| ---: | --- | ---: | ---: | --- | ---: | --- | --- | ---: | --- | ---: |
| 0 | `ND_OBIS_BILLING_PROFILE` | 13 | 32 | `0x00000` | 8,192 | `0x02000` | `0x00000` | 0 | `1/0` | 5 |
| 1 | `ND_OBIS_LOAD_PROFILE_1` | 960 | 960 | `0x02000` | 126,976 | `0x21000` | `0x01000` | 900 | `1/1` | 4 |
| 2 | `ND_OBIS_LOAD_PROFILE_2` | 240 | 256 | `0x21000` | 36,864 | `0x2A000` | `0x21000` | 86400 | `1/1` | 4 |
| 3 | `ND_OBIS_PQ_PROFILE` | 1152 | 1152 | `0x2A000` | 151,552 | `0x4F000` | `0x29000` | 60 | `1/1` | 12 |
| 4 | `ND_OBIS_STANDARD_EVENT_LOG` | 100 | 128 | `0x4F000` | 20,480 | `0x54000` | `0x51000` | 0 | `0/0` | 2 |
| 5 | `ND_OBIS_FRAUD_LOG` | 30 | 32 | `0x54000` | 8,192 | `0x56000` | `0x55000` | 0 | `0/0` | 2 |
| 6 | `ND_OBIS_DISCONNECTOR_LOG` | 10 | 32 | `0x56000` | 8,192 | `0x58000` | `0x59000` | 0 | `0/0` | 3 |
| 7 | `ND_OBIS_MBUS_EVENT_LOG` | 10 | 32 | `0x58000` | 8,192 | `0x5A000` | `0x5D000` | 0 | `0/0` | 2 |
| 8 | `ND_OBIS_PQ_LOG` | 100 | 128 | `0x5A000` | 20,480 | `0x5F000` | `0x61000` | 0 | `0/0` | 2 |
| 9 | `ND_OBIS_COMM_LOG` | 100 | 128 | `0x5F000` | 20,480 | `0x64000` | `0x65000` | 0 | `0/0` | 2 |
| 10 | `ND_OBIS_COMM_DETAILS_LOG` | 100 | 128 | `0x64000` | 20,480 | `0x69000` | `0x69000` | 0 | `0/0` | 2 |
| 11 | `ND_OBIS_POWER_FAILURE_LOG` | 10 | 32 | `0x69000` | 8,192 | `0x6B000` | `0x6D000` | 0 | `0/0` | 2 |
| 12 | `ND_OBIS_MBUS_LOAD_PROFILE_1` | 240 | 256 | `0x6B000` | 36,864 | `0x74000` | `0x6E000` | 3600 | `0/0` | 10 |
| 13 | `ND_OBIS_MBUS_LOAD_PROFILE_2` | 240 | 256 | `0x74000` | 36,864 | `0x7D000` | `0x76000` | 3600 | `0/0` | 10 |
| 14 | `ND_OBIS_MBUS_LOAD_PROFILE_3` | 240 | 256 | `0x7D000` | 36,864 | `0x86000` | `0x7E000` | 3600 | `0/0` | 10 |
| 15 | `ND_OBIS_MBUS_LOAD_PROFILE_4` | 240 | 256 | `0x86000` | 36,864 | `0x8F000` | `0x86000` | 3600 | `0/0` | 10 |
| 16 | `ND_OBIS_MBUS_CONTROL_LOG_1` | 10 | 32 | `0x8F000` | 8,192 | `0x91000` | `0x8E000` | 0 | `0/0` | 2 |
| 17 | `ND_OBIS_MBUS_CONTROL_LOG_2` | 10 | 32 | `0x91000` | 8,192 | `0x93000` | `0x8F000` | 0 | `0/0` | 2 |
| 18 | `ND_OBIS_MBUS_CONTROL_LOG_3` | 10 | 32 | `0x93000` | 8,192 | `0x95000` | `0x90000` | 0 | `0/0` | 2 |
| 19 | `ND_OBIS_MBUS_CONTROL_LOG_4` | 10 | 32 | `0x95000` | 8,192 | `0x97000` | `0x91000` | 0 | `0/0` | 2 |
| 20 | `ND_OBIS_DISPLAY_GENERAL` | 10 | 32 | `0x97000` | 8,192 | `0x99000` | `0x92000` | 0 | `0/0` | 3 |
| 21 | `ND_OBIS_DISPLAY_ALTERNATE` | 10 | 32 | `0x99000` | 8,192 | `0x9B000` | `0x93000` | 0 | `0/0` | 3 |

- `nd_idis_profile_table.c` 切换后：
  - 删除手写 `CAP_*`、`FLASH_*`、`capture_pool[96]`、`table[22]` 与 `legacy_base_offsets[22]`，改为 `#include "nd_idis_profile_table.inc"`（通过目录 include path 支持 overlay 替换，默认解析至 `components/profiles/idis_pack3/cosem/generated/nd_idis_profile_table.inc`）。
  - 保留 `desc_is_valid()`、`nd_idis_profile_table_build()`、`nd_idis_profile_table_init()`、`nd_idis_profile_table_boot()` 与全部 `_Static_assert`（由 `.inc` 提供 `ND_IDIS_PROFILE_GEN_COUNT`、`ND_IDIS_PROFILE_GEN_CAPTURE_COUNT`、`ND_IDIS_PROFILE_GEN_END_OFFSET` 供编译期静态断言校验）。
  - `nd_idis_profile_table.c` 中手写 `ND_OBIS_*` 引用从 **118 处降至 0 处**。

### 5.2 切片 B：`nd_ic_register.c` 参数子表（10 行紧凑表）

紧凑只读行结构（每行 `12 B` 对齐，10 行合计 `120 B`，按 6 字节 LN 字典序升序生成，供二分查找）：

```c
typedef struct {
    nd_obis_t ln;          /* 6 B: canonical logical name */
    uint8_t   kind;        /* 1 B: param_kind_t */
    int8_t    scaler;      /* 1 B: DLMS scaler */
    uint8_t   unit;        /* 1 B: DLMS unit enum */
    uint8_t   flags;       /* 1 B: WRITABLE | RESETTABLE | MAX_3600 | ... */
    uint16_t  reset_val;   /* 2 B: reset default value */
} nd_reg_param_row_t;      /* _Static_assert(sizeof(nd_reg_param_row_t) == 12u) */
```

10 条参数行精确对照（保持与现有 `nd_ic_register.c` 100% 行为等价）：

| 符号 key | canonical OBIS | `kind` | `scaler` | `unit` | `reset_val` | `set` 上限 / 访问规则 |
| --- | --- | --- | ---: | ---: | ---: | --- |
| `ND_OBIS_POWER_FAILURE_THRESHOLD` | `0-0:96.7.20.255` | `PARAM_POWER_THRESHOLD` | `0` | `7` (s) | `0` | 需 `state->power != NULL`；保持现有 `set` 行为等价（不顺手改业务语义） |
| `ND_OBIS_POWER_FAILURE_DURATION` | `0-0:96.7.19.255` | `PARAM_POWER_DURATION` | `0` | `7` (s) | `0` | 只读（`set` 返回 `ND_ERR_ACCESS_DENIED`），可 reset |
| `ND_OBIS_MEASUREMENT_PERIOD_3` | `1-0:0.8.2.255` | `PARAM_MEASUREMENT_PERIOD` | `0` | `7` (s) | `0` | 可写 `uint32_t`，可 reset |
| `ND_OBIS_CLOCK_SHIFT_LIMIT` | `1-0:0.9.11.255` | `PARAM_CLOCK_SHIFT` | `0` | `7` (s) | `60` | 需 `state->clock != NULL`，`value <= 3600` |
| `ND_OBIS_PQ_SAG_THRESHOLD` | `1-0:12.31.0.255` | `PARAM_PQ_SAG` | `-1` | `35` (V) | `0` | 需 `state->pq != NULL`，`value <= 65535` |
| `ND_OBIS_PQ_SWELL_THRESHOLD` | `1-0:12.35.0.255` | `PARAM_PQ_SWELL` | `-1` | `35` (V) | `0` | 需 `state->pq != NULL`，`value <= 65535` |
| `ND_OBIS_PQ_CUT_THRESHOLD` | `1-0:12.39.0.255` | `PARAM_PQ_CUT` | `-1` | `35` (V) | `0` | 需 `state->pq != NULL`，`value <= 65535` |
| `ND_OBIS_PQ_SAG_TIME` | `1-0:12.43.0.255` | `PARAM_PQ_SAG_TIME` | `0` | `7` (s) | `0` | 需 `state->pq != NULL`，`value <= 3600` |
| `ND_OBIS_PQ_SWELL_TIME` | `1-0:12.44.0.255` | `PARAM_PQ_SWELL_TIME` | `0` | `7` (s) | `0` | 需 `state->pq != NULL`，`value <= 3600` |
| `ND_OBIS_PQ_CUT_TIME` | `1-0:12.45.0.255` | `PARAM_PQ_CUT_TIME` | `0` | `7` (s) | `0` | 需 `state->pq != NULL`，`value <= 3600` |

- `nd_ic_register.c` 切换后：
  - `param_kind_for()` 改为 `find_param_row(const nd_obis_t *ln)`，对 `#include "nd_ic_register_params.inc"` 中的有序 `const` 数组做二分查找。
  - `scaler`、`unit`、`reset_val` 与只读/上限检查统一从 `row` 读取；`get/set/reset` 对域状态的读写仍走类内直接 `switch (row->kind)`，零函数指针、零间接调用。
  - 若 `nd_ic_register.c` 其余分支（PQ stat / average / measurement）在 Phase 0 保持原样，本切片即消除 `param_kind_for()` 中全部 10 处手写 `ND_OBIS_*` 比较。

---

## 6. Step 0.5：测试矩阵、持久化/NDRG 契约与 Synthetic Overlay 门禁

### 6.1 Host-Only 双表等价单测（绝不进固件 ELF）

在 `targets/metering/idis_single/tests/unit/test_idis_profile_table.c` 与 `test_idis_register.c`（或对应 host 单测）中新增等价断言：
- 将重构前冻结的 22 条 profile 描述符、96 条 `capture_pool`、22 条 `legacy_base_offsets` 与 10 条 register 参数行作为 host 测试常量，逐字段比对生成表输出，要求 `100%` 字节等价。
- 固件目标（`idis_single_*`）绝不包含旧表副本，仅链接单张生成表。

### 6.2 持久化 Golden 与 `layout_version` 正反例

- 保留并全绿通过全部既有持久化测试：`test_idis_profile_table.c`、`test_profile_store.c`、`test_profile_store_read_count.c`、`test_profile_power_loss.c`、`test_profile_ring_property.c`、`test_profile_wear.c`、`test_idis_profile_window.c`、`test_idis_profile_path.c`、`test_idis_energy_store.c`、`test_idis_calibration.c`、`test_idis_registry.c`。
- 在 `gen_idis_profile_tables.py --self-check` 增加 `layout_version` 正反例：
  - **反例**：`layout_version: 4` 下修改任意既有 profile 的 `flash_offset` 或 `legacy_base_offset`、或超出 `capacity_envelope` -> 生成器硬失败（exit != 0）。
  - **正例**：显式 bump `layout_version: 5` 并声明迁移策略 -> 生成器通过且 `legacy_base_offsets` 仍锁定 pre-v4 / 上一版地址，host 测试验证 legacy probe 命中后触发 hold 而非覆盖旧镜像。

### 6.3 `NDRG` 覆盖契约测试

- `tools/checks/check_idis_audit.py` 与 `tools/generators/build_idis_registry.py` 保持全绿；确认生成的 `NDRG` blob 仍满足 `<= 360` 条、位于 EEPROM `0xD800`、与 `calibration 0xE400` / `energy 0xE800, 0xEC00` 无交叠。
- 新增断言：所有生成表中的对象（22 个 profile、capture 目标、10 个参数寄存器）均可被 `idis_obis.yaml`（`nd_idis_obis_table.h`）覆盖且在 audit / dispatch 中可解析。

### 6.4 Synthetic 2nd-Order Overlay CI 门禁

在 `tests/fixtures/idis_order_overlay_synthetic.yaml` 中构造一份合成第二订单 overlay，同时包含以下 4 类订单变更：

1. **按符号 key 修改 LN**：将 `ND_OBIS_CLOCK_SHIFT_LIMIT`（或一个被 capture 与 register 同时引用的 key）改为新的合法 LN，验证 profile/capture 与 register 表中的 LN 原子同步更新。
2. **固定 envelope 内改容量与 capture 列表**：例如将 `ND_OBIS_BILLING_PROFILE` 的 `capacity` 从 `13` 改为 `24`（仍在 `envelope=32`、`region_bytes=8192` 内，`flash_offset=0x00000` 不动），并调整其 `captures` 列表顺序或项数。
3. **修改参数寄存器属性**：修改一个参数寄存器的 `scaler`、`unit` 与 `reset_default`。
4. **增删对象**：在非关键测试槽位验证增删一个参数寄存器或可选对象。

CI 验证流程（封装进 `tools/ci_matrix.py` 新 gate `check:idis-profile-tables`）：
1. 运行 `python3 tools/generators/gen_idis_profile_tables.py --self-check`（负例全拒）。
2. 运行 `python3 tools/generators/gen_idis_profile_tables.py --check`（已入库 `.inc` 字节一致，禁止手改）。
3. 将 `idis_order_overlay_synthetic.yaml` 生成到构建临时目录（位于 `build/` 下，测后清理），通过 `-I<build_overlay_gen_dir>` 编译 host overlay 验证可执行文件，**不修改任何源码文件**，运行断言证明上述 4 类订单变更全部生效。
4. 断言 `nd_idis_profile_table.c` 与 `components/profiles/idis_pack3/cosem/classes/*.c` 零修改。

---

## 7. Step 0.6：Phase 0 止损门验收表与退出条件

施工方完成 Phase 0 后，必须提交逐条实测证据，以下 **5 条硬止损门** 全部通过方可解锁 P1；任意一条不通过则按回退条款立即终止并回退：

| 门禁 | 硬指标 | 验证命令 / 来源 |
| --- | --- | --- |
| **G-P0-1：4-lane ROM** | `idis_single_baremetal_poll <= 90,120 B`<br>`idis_single_baremetal_irq <= 91,708 B`<br>`idis_single_freertos_poll <= 96,144 B`<br>`idis_single_freertos_irq <= 96,696 B`<br>（且全部 `< 102,400 B`） | `./ci.sh` + `tools/check_elf_budgets.py` |
| **G-P0-2：4-lane RAM+stack** | 分别 `<= 41,900 / 43,444 / 47,968 / 50,520 B`，且均 `<= 52,428 B`（80%） | `./ci.sh` + `tools/check_elf_budgets.py` |
| **G-P0-3：间接调用零增长** | 4 条 IDIS lane `unresolved_indirect_calls <= 68`（实测基线 `68 / 68 / 68 / 68`，零新增） | `tools/check_elf_budgets.py` 报告逐 lane 比对 |
| **G-P0-4：全量门禁与零漂移** | 0 新 mutable global / exception；host ctest 188/188、strict ASan/UBSan 186/186、IDIS 验收 17/17、持久化 golden、`tools/check_formal.sh --strict`、D1 447/447、D2 91/24,671 + 147 profiles、D5、`check_idis_ids.py`、`check_idis_audit.py`、`check_doc_evidence.py`、`check_ci_registry.py`、`generate_status_report.py --verify` 全绿 | `./ci.sh` + `FORMAL_JOBS=2 tools/check_formal.sh --strict` |
| **G-P0-5：Synthetic Overlay** | `gen_idis_profile_tables.py --self-check`、`--check` 与 synthetic 2nd-order overlay 编译运行全绿，且 `classes/*.c` 与 `nd_idis_profile_table.c` 零改动 | `check:idis-profile-tables` CI lane |

### 记账与收口清单（仅在 5 条止损门全绿后执行）

1. 若 `nd_idis_profile_table.c` / `nd_ic_register.c` LOC 发生变化，同步更新 [domain-target-boundary.md](domain-target-boundary.md) 第 3 节、第 4 节与第 10 节数字（确保 447/447 文件覆盖不变、D2 91 冻结目录与 147 profile `.c/.h` 不变）。
2. 若实测 ROM/RAM 净降，按仓库惯例将 `tools/elf_budgets.toml`、`targets/metering/idis_single/product.toml`、`status.json` 与 [ROADMAP.md](../ROADMAP.md) 只降不升地重钉，并确保 `generate_status_report.py --verify` 通过。
3. 清理一切临时 overlay 生成物；本地提交保持干净且不 push；向验收方回报完整实测数据等待 P1 放行。
