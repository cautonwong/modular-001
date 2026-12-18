# IDIS Pack3 数据驱动改造：Phase 1（P1）详细执行规格

- 关联决策：[ADR-0010](../adr/0010-idis-profile-data-driven.md)
- 前置阶段：[Phase 0 执行规格](idis-profile-data-driven-phase0.md)（已于 `1da9091c` 签收闭环）
- 日期：2026-12-18
- 基线 HEAD：`1da9091c`
- 执行角色：施工方（`modular-001-grok`）；验收方（`hfp-planner`）

## 1. P1 目标与严格边界

Phase 0 已验证紧凑静态 `.inc` 表在 4 条 IDIS Cortex-M0 固件 lane 上净降 ROM `-136 / -1,368 / -1,388 / -1,372 B`（最紧余量扩至 `7,076 B`）、RAM+stack 0 增长、`unresolved_indirect_calls` 0 新增。

P1 目标是收口第二与第三大 OBIS 硬编码热区，将以下两个 COSEM 类文件中的手写 `ND_OBIS_*` 引用全部清零：

1. **切片 1A**：`components/profiles/idis_pack3/cosem/classes/nd_ic_register.c` 剩余全部 OBIS 耦合（`49` 处 `ND_OBIS_*` -> **`0`** 处），覆盖 PQ stat（18）、average（6）、measurement（19）共 **43** 个对象；`nd_idis_energy_map()` 保持算法映射不动。
2. **切片 1B**：`components/profiles/idis_pack3/cosem/classes/nd_ic_data.c` 全部 OBIS 耦合（`44` 处 `ND_OBIS_*` + `loads[4]` 手写裸字节 -> **`0`** 处），覆盖 IC1 Data 全量 **68** 个对象，并为 P2 的 `nd_idis_capture.c` 预埋 `ND_DATA_FLAG_CAPTURE_U32` 标志位。

### 1.1 P1 明确不做（Out of Scope）

- 不碰 State Grid（`components/profiles/stategrid_single/**`、`targets/metering/stategrid_single/**`、`modules/nd-profiles-stategrid/**`）、D1/D2 91 文件冻结目录与 D5 板级契约。
- 不碰 P2 目标文件：`nd_ic_script_table.c`、`nd_cosem_port.c`、`nd_idis_capture.c`、`nd_ic_association.c`，以及其余 17 个 COSEM 类。
- 不改 `nd_idis_energy.c`（算法化映射 168 个电能寄存器，已为 0 `ND_OBIS_*` 引用，禁止展开为静态表）。
- 不改 EEPROM 布局、`NDRG` 格式、`flash_layout` `layout_version: 4` 偏移锚点。
- 不在 `components/profiles/idis_pack3/` 下新增 `.c` 或 `.h` 文件；新增生成物一律以 `.inc` 落盘在 `components/profiles/idis_pack3/cosem/generated/`。
- 不引入任何函数指针、回调表、运行期注册表、可变全局或 `mutable_globals_exceptions.txt` 条目。

---

## 2. 切片 1A：`nd_ic_register.c` 剩余对象紧凑表（43 行）

### 2.1 数据结构与生成物

- 生成物：`components/profiles/idis_pack3/cosem/generated/nd_ic_register_objects.inc`
- 结构定义（`12 B` 紧凑行，按 6 字节 LN 字典序升序生成，供二分查找）：

```c
typedef enum {
    ND_REG_FAMILY_PQ_STAT = 1,
    ND_REG_FAMILY_AVERAGE = 2,
    ND_REG_FAMILY_MEASUREMENT = 3,
} nd_reg_obj_family_t;

typedef enum {
    ND_PQ_STAT_SAG_COUNT = 0,
    ND_PQ_STAT_SAG_DURATION = 1,
    ND_PQ_STAT_SAG_MAGNITUDE = 2,
    ND_PQ_STAT_SWELL_COUNT = 3,
    ND_PQ_STAT_SWELL_DURATION = 4,
    ND_PQ_STAT_SWELL_MAGNITUDE = 5,
} nd_pq_stat_kind_t;

#define ND_REG_OBJ_FLAG_HAS_UNIT 0x01u

typedef struct {
    nd_obis_t ln;      /* 6 B: canonical logical name */
    uint8_t   family;  /* 1 B: nd_reg_obj_family_t */
    uint8_t   sub_id;  /* 1 B: nd_pq_stat_kind_t / average_ch (0..5) / nd_measure_quantity_t */
    uint8_t   phase;   /* 1 B: 1..3 (PQ_STAT, AVERAGE); 0..3 (MEASUREMENT) */
    int8_t    scaler;  /* 1 B: PQ_STAT scaler (0 / -1); 0 for runtime-scaled families */
    uint8_t   unit;    /* 1 B: PQ_STAT unit (7=s, 35=V, 0xFF=none); 0 for runtime families */
    uint8_t   flags;   /* 1 B: ND_REG_OBJ_FLAG_HAS_UNIT */
} nd_reg_obj_row_t;

_Static_assert(sizeof(nd_reg_obj_row_t) == 12u,
               "register object row must stay 12 bytes");
_Static_assert(ND_IDIS_REG_OBJ_COUNT <= 255u,
               "register object binary-search index must fit uint8_t");
```

### 2.2 43 行精确对象清单（全部引用 `idis_obis.yaml` 规范符号 key）

1. **PQ_STAT（18 行，`phase` 采用 1-based `1..3` 以便与 `state->phases` 统一守卫）**：
   - `ND_OBIS_PQ_SAG_COUNT_{L1,L2,L3}`：`sub_id = ND_PQ_STAT_SAG_COUNT`，`phase = 1..3`，`scaler = 0`，`unit = 0xFF`，`flags = 0`（无 attr 3）
   - `ND_OBIS_PQ_SAG_DURATION_{L1,L2,L3}`：`sub_id = ND_PQ_STAT_SAG_DURATION`，`phase = 1..3`，`scaler = 0`，`unit = 7`，`flags = HAS_UNIT`
   - `ND_OBIS_PQ_SAG_MAGNITUDE_{L1,L2,L3}`：`sub_id = ND_PQ_STAT_SAG_MAGNITUDE`，`phase = 1..3`，`scaler = -1`，`unit = 35`，`flags = HAS_UNIT`
   - `ND_OBIS_PQ_SWELL_COUNT_{L1,L2,L3}`：`sub_id = ND_PQ_STAT_SWELL_COUNT`，`phase = 1..3`，`scaler = 0`，`unit = 0xFF`，`flags = 0`（无 attr 3）
   - `ND_OBIS_PQ_SWELL_DURATION_{L1,L2,L3}`：`sub_id = ND_PQ_STAT_SWELL_DURATION`，`phase = 1..3`，`scaler = 0`，`unit = 7`，`flags = HAS_UNIT`
   - `ND_OBIS_PQ_SWELL_MAGNITUDE_{L1,L2,L3}`：`sub_id = ND_PQ_STAT_SWELL_MAGNITUDE`，`phase = 1..3`，`scaler = -1`，`unit = 35`，`flags = HAS_UNIT`
2. **AVERAGE（6 行）**：
   - `ND_OBIS_AVERAGE_VOLTAGE_{L1,L2,L3}`：`sub_id = 0, 1, 2`，`phase = 1, 2, 3`
   - `ND_OBIS_AVERAGE_CURRENT_{L1,L2,L3}`：`sub_id = 3, 4, 5`，`phase = 1, 2, 3`
3. **MEASUREMENT（19 行）**：
   - `ND_OBIS_VOLTAGE_{L1,L2,L3}`：`sub_id = ND_MEASURE_VOLTAGE`，`phase = 1, 2, 3`
   - `ND_OBIS_CURRENT_{L1,L2,L3}`：`sub_id = ND_MEASURE_CURRENT`，`phase = 1, 2, 3`
   - `ND_OBIS_ACTIVE_POWER_IMPORT`：`ND_MEASURE_ACTIVE_POWER`，`phase = 0`
   - `ND_OBIS_ACTIVE_POWER_EXPORT`：`ND_MEASURE_ACTIVE_POWER_EXPORT`，`phase = 0`
   - `ND_OBIS_REACTIVE_POWER_IMPORT`：`ND_MEASURE_REACTIVE_POWER_IMPORT`，`phase = 0`
   - `ND_OBIS_REACTIVE_POWER_EXPORT`：`ND_MEASURE_REACTIVE_POWER_EXPORT`，`phase = 0`
   - `ND_OBIS_APPARENT_POWER_IMPORT`：`ND_MEASURE_APPARENT_POWER_IMPORT`，`phase = 0`
   - `ND_OBIS_APPARENT_POWER_EXPORT`：`ND_MEASURE_APPARENT_POWER_EXPORT`，`phase = 0`
   - `ND_OBIS_ACTIVE_POWER_COMBINED`：`ND_MEASURE_TOTAL_ACTIVE_POWER`，`phase = 0`
   - `ND_OBIS_ACTIVE_POWER_NET`：`ND_MEASURE_ACTIVE_POWER_NET`，`phase = 0`
   - `ND_OBIS_CURRENT_SUM`：`ND_MEASURE_CURRENT_SUM`，`phase = 0`
   - `ND_OBIS_POWER_FACTOR_MIN`：`ND_MEASURE_POWER_FACTOR_MIN`，`phase = 0`
   - `ND_OBIS_POWER_FACTOR_AVG`：`ND_MEASURE_POWER_FACTOR_AVG`，`phase = 0`
   - `ND_OBIS_POWER_FACTOR`：`ND_MEASURE_POWER_FACTOR`，`phase = 0`
   - `ND_OBIS_FREQUENCY`：`ND_MEASURE_FREQUENCY`，`phase = 0`

### 2.3 必须保持 100% 等价的行为细节

1. 消除 `pq_stat_phase()`、`pq_stat_for()`、`average_channel_for()`、`measurement_for()` 及 `reset_pq_phase()` 中的全部 `nd_obis_eq` 线性扫描，统一由 `find_reg_obj_row(const nd_obis_t *ln)` 二分查表后按 `row->family` 与 `row->sub_id` 直接 `switch` 分发。
2. `nd_ic_pq_stat_matches(const nd_obis_t *ln)` 改为查询 `find_reg_obj_row(ln)` 并判断 `row != NULL && row->family == ND_REG_FAMILY_PQ_STAT`。
3. 保持单相/三相相位守卫：`if (state->phases != 0 && row->phase > state->phases) return ND_ERR_OBJECT_UNDEFINED;`；访问 `view.{sag,swell}_phase_*[row->phase - 1u]` 时依赖生成器硬校验 `1 <= phase <= 3`。
4. 保持既有空指针返回码完全一致：
   - `PQ_STAT` 当 `state->pq == NULL`：`get` 返回 `ND_ERR_OBJECT_UNDEFINED`，`action` 返回 `ND_ERR_OPERATION_NOT_POSSIBLE`。
   - `AVERAGE` 当 `state->average == NULL`：`get` 对 `attr 1` 仍返回 LN，对其他属性返回 `ND_ERR_OBJECT_UNDEFINED`；`action` 通过相位检查后返回 `ND_OK`。
   - `MEASUREMENT`：`get` 当 `state->measurement == NULL || state->measurement->read == NULL` 返回 `ND_ERR_OBJECT_UNDEFINED`；`action` 通过相位检查后返回 `ND_OK`（不要求 `state->measurement != NULL`）。
   - `PQ_STAT` 的 `reset`（`action` method 1）：`SAG_*` 仅清零对应相的 `sag_phase_*` 5 个字段，`SWELL_*` 仅清零对应相的 `swell_phase_*` 5 个字段，再调用 `nd_pq_state_set()`。
5. 切换完成后，`nd_ic_register.c` 移除 `#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"`，`ND_OBIS_*` 引用数为 **`0`**。

---

## 3. 切片 1B：`nd_ic_data.c` 全量紧凑表（68 行）

### 3.1 数据结构与生成物

- 生成物：`components/profiles/idis_pack3/cosem/generated/nd_ic_data_table.inc`
- 包含两张只读 `const` 表：
  1. `nd_data_profile_targets[ND_IDIS_DATA_PROFILE_TARGET_COUNT]`（去重后的目标 profile LN 表，默认 7 项 × `6 B` = `42 B`，由 schema 中 `target_profile_key` 符号 key 原子解析，确保与 `nd_idis_profile_table.inc` 同步且兼容单 profile host 单测的 `nd_idis_profiles_find()` 查找）。
  2. `nd_data_rows[ND_IDIS_DATA_COUNT]`（**`10 B` 紧凑行**，68 项合计 `680 B`，按 6 字节 LN 字典序升序生成，供二分查找）：

```c
typedef enum {
    ND_DATA_KIND_SECURITY_FC = 1,      /* index: 0=unicast, 1=broadcast (u32, RO) */
    ND_DATA_KIND_FIRMWARE_ID = 2,      /* index: 0..2 (octet-string, RO) */
    ND_DATA_KIND_FIRMWARE_SIG = 3,     /* index: 0..2 (octet-string, RO) */
    ND_DATA_KIND_PROFILE_STATUS = 4,   /* index: target idx in nd_data_profile_targets (u8, RO) */
    ND_DATA_KIND_EVENT_OBJECT = 5,     /* index: nd_idis_event_log_category_t (u8, RO) */
    ND_DATA_KIND_ALARM_REG_1 = 6,      /* nd_alarm_bits(&state->alarm, 0) (u32, RO, CAPTURE_U32) */
    ND_DATA_KIND_EVENT_COUNTER = 7,    /* index: 0..11 (u32, RO; [0] CAPTURE_U32) */
    ND_DATA_KIND_U32_SLOT = 8,         /* index: 0..5 alarm2/filt1/filt2/desc1/desc2/err (u32, RW) */
    ND_DATA_KIND_POWER_FAIL_COUNT = 9, /* index: 0=count, 1=long_count (u16, RO) */
    ND_DATA_KIND_LOCAL_CLOCK = 10,     /* index: 0=time(4B), 1=date(5B) (octet-string, RO) */
    ND_DATA_KIND_CONSUMER = 11,        /* index: 0=text, 1=code (octet-string, max 64B, RW) */
    ND_DATA_KIND_LDN = 12,             /* objects->ldn (octet-string, RO) */
    ND_DATA_KIND_DEVICE_ID = 13,       /* index: 0..5 (octet-string, RO) */
    ND_DATA_KIND_MBUS_DEVICE_ID = 14,  /* index: channel 0..3, aux: id 0..1 (octet-string, RW) */
    ND_DATA_KIND_ACTIVE_TARIFF = 15,   /* objects->activation.energy.mask (octet-string, RO) */
} nd_data_kind_t;

#define ND_DATA_FLAG_WRITABLE    0x01u
#define ND_DATA_FLAG_CAPTURE_U32 0x02u /* 供 P2 nd_idis_capture.c 消除 data_is_u32 硬编码 */

typedef struct {
    nd_obis_t ln;     /* 6 B: canonical logical name */
    uint8_t   kind;   /* 1 B: nd_data_kind_t */
    uint8_t   index;  /* 1 B: slot / channel / category / profile_target index */
    uint8_t   flags;  /* 1 B: ND_DATA_FLAG_* */
    uint8_t   aux;    /* 1 B: sub-index (MBUS_DEVICE_ID id 0..1; 其余为 0) */
} nd_data_row_t;

_Static_assert(sizeof(nd_data_row_t) == 10u,
               "data object row must stay 10 bytes");
_Static_assert(ND_IDIS_DATA_COUNT <= 255u,
               "data object binary-search index must fit uint8_t");
_Static_assert(ND_IDIS_DATA_PROFILE_TARGET_COUNT <= 255u,
               "profile target index must fit uint8_t");
```

### 3.2 68 行精确对象清单

| 分组 | 数量 | 符号 key（来自 `idis_obis.yaml`） | `kind` | `index` / `aux` | `flags` |
| --- | ---: | --- | --- | --- | --- |
| 安全帧计数 | 2 | `ND_OBIS_SECURITY_FC_{UNICAST,BROADCAST}` | `SECURITY_FC` | `0`, `1` | `0` |
| 固件 ID | 3 | `ND_OBIS_FIRMWARE_ID_{0,1,2}` | `FIRMWARE_ID` | `0..2` | `0` |
| 固件签名 | 3 | `ND_OBIS_FIRMWARE_SIGNATURE_{0,1,2}` | `FIRMWARE_SIG` | `0..2` | `0` |
| Profile 状态 | 8 | `ND_OBIS_PROFILE_STATUS_{1,2,PQ,PQ_ALT,MBUS_1..4}` | `PROFILE_STATUS` | 指向 7 个 `target_profile_key`（`PQ` 与 `PQ_ALT` 共指 `ND_OBIS_PQ_PROFILE`） | `0` |
| 事件对象 | 11 | `ND_OBIS_EVENT_OBJECT_{STANDARD,FRAUD,DISCONNECTOR,MBUS,PQ,COMM,COMM_DETAILS}` + `ND_OBIS_MBUS_EVENT_OBJECT_{1..4}` | `EVENT_OBJECT` | 对应 `nd_idis_event_log_category_t`（`COMM` 与 `COMM_DETAILS` 均为 `COMMUNICATION`；M-Bus 4 通道均为 `MBUS`） | `0` |
| 告警寄存器 1 | 1 | `ND_OBIS_ALARM_REGISTER_1` | `ALARM_REG_1` | `0` | `CAPTURE_U32` |
| 事件计数器 | 12 | `ND_OBIS_EVENT_COUNTER_{1..12}` | `EVENT_COUNTER` | `0..11` | `[0]` 为 `CAPTURE_U32`，其余 `0` |
| 可写 U32 告警/错误 | 6 | `ND_OBIS_ALARM_REGISTER_2`, `ND_OBIS_ALARM_FILTER_{1,2}`, `ND_OBIS_ALARM_DESCRIPTOR_{1,2}`, `ND_OBIS_ERROR_REGISTER` | `U32_SLOT` | `0..5` | `WRITABLE` |
| 掉电次数 | 2 | `ND_OBIS_POWER_FAILURE_{COUNT,LONG_COUNT}` | `POWER_FAIL_COUNT` | `0`, `1` | `0` |
| 本地时间/日期 | 2 | `ND_OBIS_LOCAL_{TIME,DATE}` | `LOCAL_CLOCK` | `0`, `1` | `0` |
| 用户信息 | 2 | `ND_OBIS_CONSUMER_{TEXT,CODE}` | `CONSUMER` | `0`, `1` | `WRITABLE` |
| LDN | 1 | `ND_OBIS_LDN` | `LDN` | `0` | `0` |
| 设备 ID | 6 | `ND_OBIS_DEVICE_ID_{0..5}` | `DEVICE_ID` | `0..5` | `0` |
| M-Bus 设备 ID | 8 | `ND_OBIS_MBUS_DEVICE_ID_{1..4}_{0,1}` | `MBUS_DEVICE_ID` | `index = 0..3`, `aux = 0..1` | `WRITABLE` |
| 当前活动费率 | 1 | `ND_OBIS_ACTIVE_TARIFF` | `ACTIVE_TARIFF` | `0` | `0` |
| **合计** | **68** | — | — | — | — |

### 3.3 必须保持 100% 等价的行为细节

1. **`nd_ic_data_get()`**：
   - `PROFILE_STATUS`：先按 `nd_idis_profiles_find(&objects->profiles, &nd_data_profile_targets[row->index])` 查找；若未找到（例如测试未初始化该 profile），返回 `ND_ERR_OBJECT_UNDEFINED`（与原逻辑 `if (profile != NULL)` 分支行为完全一致！）。
   - 所有其他匹配行：`attribute_id == 1` 写 6 字节 LN；`attribute_id == 2` 按 `switch ((nd_data_kind_t)row->kind)` 编码对应字段；其他 `attribute_id` 返回 `ND_ERR_ATTRIBUTE_UNDEFINED`。
2. **`nd_ic_data_set()`**：
   - 先查表 `find_data_row(ln)`；未找到或 `objects == NULL` 返回 `ND_ERR_OBJECT_UNDEFINED`。
   - **前置检查 `WRITABLE`**：若 `(row->flags & ND_DATA_FLAG_WRITABLE) == 0u`，返回 `ND_ERR_OBJECT_UNDEFINED`（保持与现有对只读 Data 对象 `set` 落空返回 `ND_ERR_OBJECT_UNDEFINED` 的 100% 兼容；若 `test_idis_access` / `check_idis_audit` 无异议，也可在 overlay 负例中锁死只读拦截且不写状态）。
   - 保持 3 类可写对象的既有错误码语义：
     - `MBUS_DEVICE_ID` 与 `CONSUMER`：`attribute_id != 2 || in == NULL || tag != ND_AXDR_OCTET_STRING || len > max` 返回 `ND_ERR_TYPE_MISMATCH`。
     - `U32_SLOT`：`in == NULL` 返回 `ND_ERR_OBJECT_UNDEFINED`；`attribute_id != 2` 返回 `ND_ERR_ATTRIBUTE_UNDEFINED`；接受 `DOUBLE_LONG_UNSIGNED` / `LONG_UNSIGNED` / `UNSIGNED`，其余返回 `ND_ERR_TYPE_MISMATCH`。
3. **`nd_idis_power_save()` / `nd_idis_power_load()`**：原样保留不动（持久化字节零变化）。
4. 切换完成后，`nd_ic_data.c` 移除 `#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"` 与手写 `loads[4]` 数组，`ND_OBIS_*` 引用数为 **`0`**。

---

## 4. Schema、生成器与验证矩阵扩展

### 4.1 `idis_profile.yaml` 与 `gen_idis_profile_tables.py`

1. 在 `modules/nd-profiles-idis/schemas/idis_profile.yaml` 中新增 `register_objects`（43 项）与 `data_objects`（68 项）段，全部仅使用 `idis_obis.yaml` 规范符号 key，严禁出现裸 6 字节 OBIS。
2. 扩展 `tools/generators/gen_idis_profile_tables.py`：
   - 同步输出并 `--check` 全部 4 个 `.inc` 文件：
     - `components/profiles/idis_pack3/cosem/generated/nd_idis_profile_table.inc`
     - `components/profiles/idis_pack3/cosem/generated/nd_ic_register_params.inc`
     - `components/profiles/idis_pack3/cosem/generated/nd_ic_register_objects.inc`
     - `components/profiles/idis_pack3/cosem/generated/nd_ic_data_table.inc`
   - `validate_model` 新增硬失败校验（并全部写入 `--self-check` 负例）：
     - `register_objects`：`key` 必须存在且唯一，且与 `register_params` 的 `key` **严格不相交**（同一 IC3 类内禁止同一 LN 同时出现在参数表和对象表）；`family` / `sub_id` / `phase` 范围合法（`PQ_STAT` 与 `AVERAGE` 要求 `1 <= phase <= 3`，`MEASUREMENT` 要求 `0 <= phase <= 3`；`PQ_STAT` 的 `HAS_UNIT` 与 `unit` 一致）；`len(register_objects) <= 255`。
     - `data_objects`：`key` 必须存在且唯一；`kind` / `index` / `aux` / `flags` 范围合法（如 `SECURITY_FC` `0..1`、`FIRMWARE_*` `0..2`、`EVENT_COUNTER` `0..11`、`U32_SLOT` `0..5`、`DEVICE_ID` `0..5`、`MBUS_DEVICE_ID` `index 0..3 & aux 0..1`）；`PROFILE_STATUS` 的 `target_profile_key` 必须存在于 `profiles[]`；`len(data_objects) <= 255` 且去重后 `target_profile_count <= 255`；禁止裸 6 字节 OBIS。
   - 扩展 `merge_overlay` 支持 `register_objects` / `register_objects_delete` 与 `data_objects` / `data_objects_delete` 的按 key 增删改覆盖。

### 4.2 Host-Only 冻结黄金等价与覆盖测试

1. **Register 43 行黄金等价**：在 `targets/metering/idis_single/tests/unit/test_idis_register.c` 中补齐 43 行 `nd_reg_obj_rows` 的逐字段冻结黄金比对 + 规范 OBIS 表覆盖断言（不进固件 ELF）。
2. **Data 68 行 + 7 target 黄金等价**：在 `targets/metering/idis_single/tests/unit/test_idis_event_path.c`（或对应既有 IDIS host 单测，不新增 `test_*.c` 文件以维持 188 计数稳定）中补齐 68 行 `nd_data_rows` 与 7 项 `nd_data_profile_targets` 的逐字段冻结黄金比对 + 规范 OBIS 表覆盖断言 + `CAPTURE_U32` 精准仅命中 `ND_OBIS_ALARM_REGISTER_1` 与 `ND_OBIS_EVENT_COUNTER_1`。

### 4.3 Synthetic 2nd-Order Overlay CI 门禁扩展

扩展 `tests/fixtures/idis_order_overlay_synthetic.yaml` 与 `tools/checks/check_idis_profile_tables.py`（同时编译真实 `nd_idis_profile_table.c`、`nd_ic_register.c` 与 **`nd_ic_data.c`**）：

1. **跨表原子性**：修改一个被 `PROFILE_STATUS` 引用的 profile key（例如 `ND_OBIS_LOAD_PROFILE_1` 或新增可测试 key）的 LN，证明 `nd_idis_profile_table.inc` 与 `nd_ic_data_table.inc` 中的 `nd_data_profile_targets` 原子同步，且 `nd_ic_data_get()` 仍能通过 `ND_OBIS_PROFILE_STATUS_1` 查找到改名后的 profile。
2. **Register 对象 overlay**：修改一个 `PQ_STAT`（如 `ND_OBIS_PQ_SAG_DURATION_L1`）的 LN 与 `scaler/unit`，验证旧 LN 失效、新 LN 读取到更新后的 `scaler/unit`。
3. **Data 对象 overlay**：修改一个 Data 对象（如 `ND_OBIS_LDN` 或 `ND_OBIS_CONSUMER_TEXT`）的 LN，并将一个可写 Data 对象（如 `ND_OBIS_ERROR_REGISTER`）的 `WRITABLE` 标志清空，验证 `nd_ic_data_set()` 拒绝写入且状态不变。
4. 前后快照校验：`components/profiles/idis_pack3/cosem/nd_idis_profile_table.c` 与 `components/profiles/idis_pack3/cosem/classes/*.c` 哈希 100% 零改动，测试后清理临时 overlay 目录。

---

## 5. P1 验收门禁（G-P1-1..G-P1-5）与记账要求

| 门禁 | 硬指标 | 验证命令 / 来源 |
| --- | --- | --- |
| **G-P1-1：4-lane ROM** | 分别 `<= 89,984 / 90,340 / 94,756 / 95,324 B`（不高于 `1da9091c` 基线，全部 `< 102,400 B`） | `./ci.sh` + `tools/check_elf_budgets.py` |
| **G-P1-2：4-lane RAM+stack** | 分别 `<= 41,900 / 43,444 / 47,968 / 50,520 B`，且全部 `<= 52,428 B`（80%） | `./ci.sh` + `tools/check_elf_budgets.py` |
| **G-P1-3：间接调用零增长** | 4 条 IDIS lane `unresolved_indirect_calls <= 68 / 68 / 68 / 68`（零新增） | `tools/check_elf_budgets.py` |
| **G-P1-4：OBIS 清零与全量门禁** | `nd_ic_register.c` 与 `nd_ic_data.c` 中 `ND_OBIS_*` 均为 `0`；0 新 `.c/.h`、0 新 mutable global/exception；host 188/188、strict 186/186、IDIS 验收 17/17、`check_idis_audit.py`（1570/1590, 334/341, 47/47）、`FORMAL_JOBS=2 tools/check_formal.sh --strict`、D1 447/447、D2 91/24,671 + 147 profiles、D5、`check_doc_evidence.py`、`check_evidence_stale.py`、`check_ci_registry.py`、`generate_status_report.py --verify` 全绿 | `./ci.sh` + `tools/check_formal.sh --strict` |
| **G-P1-5：Synthetic Overlay** | `check_idis_profile_tables.py` 覆盖 `profile_table` + `register`（params + objects）+ `data` 真实 C 编译运行全绿，且源码快照零改动 | `check:idis-profile-tables` CI lane |

### 记账与提交流程

1. 同步更新 [domain-target-boundary.md](domain-target-boundary.md) 中的四树 LOC 台账与第 10 节数字（447/447 文件覆盖与冻结目录不变）；若修改了 `targets/metering/idis_single/tests/unit/*` 同步更新 `evidence_revisions.txt` 的 `acceptance-matrix` 版本号。
2. 若 4 条 IDIS lane ROM/RAM 出现净降，按只降不升惯例重钉 `tools/elf_budgets.toml`、`targets/metering/idis_single/product.toml`、`tools/generate_status_report.py`、`status.json` 与 [ROADMAP.md](../ROADMAP.md)。
3. 清理一切临时产物，本地提交（不 push），回传完整实测数据与 commit hash 供验收方审查签收，待签收后再开 P2。
