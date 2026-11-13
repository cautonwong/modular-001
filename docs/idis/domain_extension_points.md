# IDIS P3：各 domain 的扩展点和接口

本文列出 IDIS 需要扩展的每个 domain/组件：现有契约、扩展点、建议接口、IDIS 的用法和开闭原则分类。

文中的新接口是建议形状，不是已冻结 ABI；实现前要按现有产品契约、内存预算和 IDIS 一致性测试再定稿。

已落地的 domain 契约以头文件为准：

| 领域 | 已落地契约 |
|---|---|
| 测量 | `domain/metering/measurement.h` |
| 电能 | `domain/metering/energy_set.h` |
| 需量 | `domain/metering/demand_history.h` |
| 费率/日历 | `domain/tariff/activity_calendar.h` |
| 事件 | `domain/events/event_record.h` |
| 时钟 | `domain/common/clock_value.h` |
| 拉闸 | `domain/load_control/disconnect.h` |

配套：

- `docs/idis/domain-preparation.md`：按 domain 量化的缺口和准备顺序。
- `docs/idis/domain_logic_chains.md`：12 条跨 domain 链和代码嵌入。
- `docs/idis/obis_domain_embedding.csv`：逐 OBIS 的 domain 组件和代码锚点。
- `docs/idis/obis_logic_chains.md`：逐 OBIS、逐成员的逻辑链。
- `docs/idis/obis_logic_chains.csv`：1979 行逐成员矩阵。
- `docs/idis/idis-pack3-plan.md:370`：组件扩展规则。

## 0. 扩展原则

现有 `domain/*` 和 `components/*` 已被 698/645 产品使用。IDIS 只做扩展，不改默认行为、结构体大小、持久化布局和协议默认值。

扩展优先级：

1. **target adapter + 消费者定义的 port**。现有组件不改。
2. **新模块或新聚合**。IDIS 状态生命周期不同，就新建模块。
3. **加法式查询 API + snapshot**。能力对所有产品成立时，才加到现有 domain。
4. **修改共享组件**。只用于 bug、安全或所有产品都需要的通用能力。

判断共享组件能否修改：

1. 能力是否对所有产品成立，而不是 IDIS 特有？
2. 旧函数、旧结构、旧默认值、旧持久化布局是否不变？
3. 全部产品的契约测试是否通过？

三个都是“是”才改共享组件。

## 1. domain 标签到有界上下文的映射

`obis_members.csv` 有 25 个 domain 标签，有些是组合标签。按实际代码归属映射如下。

| domain 标签 | 有界上下文 | 本文位置 |
|---|---|---|
| `metering` | 电能计量 | 2.1 |
| `metering.measurement` | 瞬时量测量 | 2.2 |
| `metering.demand` | 需量 | 2.3 |
| `metering.demand+freeze` | 需量 + 冻结 | 2.3 / 2.6 |
| `metering+freeze` | 电能 + 冻结（Load Profile） | 2.1 / 2.6 |
| `metering+load_control` | 熔丝监视冲突 | 2.7 |
| `tariff` | 费率、日历、特殊日 | 2.4 |
| `events` | 事件检测 | 2.5 |
| `events/freeze` | 事件日志 | 2.5 / 2.6 |
| `events+freeze` | PQ Profile | 2.5 / 2.6 |
| `freeze` | 冻结调度和记录 | 2.6 |
| `load_control` | 继电器、拉闸、限流 | 2.7 |
| `common.clock` | 时钟和本地时间 | 2.8 |
| `common.clock+services.time` | NTP | 2.8 / 2.14 |
| `security` | 安全设置、密钥、帧计数器 | 2.9 |
| `association` | 关联和 SAP | 2.10 |
| `network` | IP、G3、GPRS | 2.11 |
| `protocol.link` | 本地口、HDLC | 2.12 |
| `protocol.push` | Push | 2.13 |
| `protocol.function` | 功能控制 | 2.15 |
| `product` | LDN、Device ID、产品参数 | 2.16 |
| `m-bus` | M-Bus | 2.17 |
| `display` | 显示列表 | 2.18 |
| `display/protocol` | Consumer Message | 2.18 |
| `upgrade` | Image Transfer | 2.19 |

跨 domain 的 profile、告警、脚本、存储和 crypto 在 2.20 到 2.23。

## 2. 汇总表

| 有界上下文 | 现有契约 | 扩展点 | 建议接口 | OCP 方式 |
|---|---|---|---|---|
| 电能计量 | `nd_energy_book_t`、`metering_read*` | target OBIS 映射和持久化 | `nd_energy_set_t` 读写/派生象限 | 新模块 + target adapter |
| 瞬时量测量 | legacy `mbase_control_block_t` | `nd_measurement_port_t` | `nd_measurement_port_t.read` | 新模块 |
| 需量 | `nd_demand_t` | snapshot/reset/next_period | `nd_demand_snapshot_t` | 加法 API |
| 费率/日历 | `nd_tariff_table_t` | 四层日历、特殊日、激活 | `nd_activity_calendar_t` | 新模块 |
| 事件 | `domain/events` 检测器 | IDIS 事件码映射 | `nd_idis_event_rule_t` | target adapter |
| 冻结 | `nd_freeze_*` | IDIS profile 记录 | `nd_profile_store_t` | target 新模块 |
| 负荷控制 | `load_control_state_t` | IC70/IC71 映射 | `nd_disconnect_state_t` | target adapter |
| 时钟 | `nd_datetime_t`、calendar | clock port、时区/DST | `nd_clock_port_t` | target port |
| 安全 | crypto/ESAM | DLMS 安全上下文、密钥存储 | `nd_crypto_port_t`、`nd_key_store_t` | port |
| 关联 | DLMS staging | 新 DLMS 组件 | `nd_dlms_assoc_t` | 新组件 |
| 网络 | 无 | `nd_ip_port_t` | `nd_ip_port_t` | 新组件/port |
| 本地口/HDLC | `nd_channel_t`、UART | DLMS link | `nd_dlms_link_t` | 复用 + 新组件 |
| Push | 无 | target push engine | `nd_push_transport_t` | target 新模块 |
| 功能控制 | 无 | target 位图 | `nd_function_state_t` | target 新模块 |
| 产品配置 | 无 | target product config | `nd_product_config_t` | target 新模块 |
| M-Bus | 无 | MBus link/client | `nd_mbus_link_t` | 新组件 |
| 显示 | `nd_backlight_port_t` | display model | `nd_display_port_t` | 新模块 |
| 升级 | `upgrade_file_handle` | image transfer | `nd_image_port_t` | target adapter |
| Profile | 无 | profile store | `nd_profile_store_t` | target 新组件 |
| 告警 | 无 | alarm state | `nd_alarm_state_t` | target 新组件 |
| 脚本/调度 | 无 | script engine | `nd_script_execute` | target 新组件 |
| 存储 | `nd_store_t`、`nd_parameter_store_t` | IDIS 分区 | 无新接口 | 复用 |
| Crypto | nx_crypto/ESAM | crypto port | `nd_crypto_port_t` | port |

## 2.1 电能计量（metering）

### 现有契约

- `domain/metering/energy.h`：`nd_energy_amount_t`、`nd_energy_channel_t`、`nd_energy_book_t`。
- `domain/metering/metering.h`：`metering_state_t`、`metering_read`、`metering_read_combined`、`metering_clear`、`metering_add_pulses`、`metering_export/import`。
- `targets/stategrid_meter/app/metering_energy_adapter.c`：legacy 控制块和 `metering_state_t` 的适配。
- `targets/stategrid_meter/persistence/legacy_energy_store.c`：172 字节电能切片。

### 扩展点

1. **target OBIS 映射**：`nd_ic_register_get` 按 `ND_OBIS_*` 选择 direction、tariff、resolution。
2. **target 持久化**：IDIS target 自己的电能区，复用 `legacy_energy_codec` 只在 698 产品。
3. **105 三相**：同一电能账本，按相/费率映射到 OBIS。

### 建议接口

不新增 domain 函数。target 内部可以有：

```c
typedef struct {
    nd_energy_direction_t direction;
    uint8_t tariff;
    nd_energy_resolution_t resolution;
} nd_idis_energy_map_t;

int nd_idis_energy_map(const nd_obis_t *ln, nd_idis_energy_map_t *map);
```

这是 target 的 OBIS 映射辅助，不是对象表。`nd_idis_energy_map` 用 `if`/`switch` 按 `ND_OBIS_*` 返回参数。

### IDIS 用法

`1-0:1.8.x`、`1-0:2.8.x`、`1-0:3/4.8.x`、`1-0:5..8.8.x`、`1-0:15/16.8.x` 和 `1-0:9/10.8.x` 都走同一个 `metering_read`/`metering_read_combined`。

### 已落地契约

`domain/metering/energy_set.h` 新增 IDIS 电能集合：active import/export、reactive Q1 到 Q4、apparent import/export。`+R`/`-R` 和 combined 由 domain 计算，不重复持久化。

### OCP 分类

**target adapter + domain 新类型**。不改 `nd_energy_book_t`、`metering_state_t` 和现有 698 持久化。

## 2.2 瞬时量测量（metering.measurement）

### 现有契约

- 没有公开 domain API。
- `targets/stategrid_meter/app/metering/electrical_measurement.c:988` 把 RN8209 读数写进 `mbase_control_block_t` 的 `voltage_ac`、`current_l`、`active_power`、`apparent_power`、`power_factor`、`frequency`、`current_n`。
- `domain/metering/metering_input.h` 只有温度和电池输入。
- 105 没有 L2/L3 数据。

### 扩展点

已建立 `domain/metering/measurement.h`，只放值对象；target 用 RN8209 或三相计量前端实现 port。

### 建议接口

```c
/* domain/metering/measurement.h */
typedef enum {
    ND_MEASURE_VOLTAGE,
    ND_MEASURE_CURRENT,
    ND_MEASURE_ACTIVE_POWER,
    ND_MEASURE_REACTIVE_POWER,
    ND_MEASURE_APPARENT_POWER,
    ND_MEASURE_POWER_FACTOR,
    ND_MEASURE_FREQUENCY,
    ND_MEASURE_TOTAL_ACTIVE_POWER
} nd_measure_quantity_t;

typedef struct {
    int64_t value;
    int8_t scaler;
    uint8_t unit;
    uint8_t phase;      /* 0 = total, 1..3 = L1..L3 */
    uint8_t status;
} nd_measurement_value_t;

/* target/measurement_port.h */
typedef struct {
    void *ctx;
    int (*read)(void *ctx, nd_measure_quantity_t quantity, uint8_t phase,
                nd_measurement_value_t *out);
} nd_measurement_port_t;
```

`nd_measurement_port_t` 由 IDIS target 声明，target adapter 实现。domain 不 include RN8209 或 `mbase_control_block_t`。

### IDIS 用法

`1-0:(1/2/3/4/9/10).7`、`1-0:(31/32/51/52/71/72/90).7`、`1-0:13.7`、`1-0:14.7` 都走 measurement port。105 用 phase 1..3；合计值用 `ND_MEASURE_PHASE_TOTAL`。

### OCP 分类

**新模块**。现有 `mbase_control_block_t` 和 `electrical_measurement.c` 不改，target adapter 读它们或直接读 RN8209。

## 2.3 需量（metering.demand）

### 现有契约

- `domain/metering/demand.h`：`nd_demand_t`、`nd_demand_config_t`、`nd_demand_on_second`、`nd_demand_on_minute`、`nd_demand_value`、`nd_demand_fee_value`。
- `domain/metering/demand.c:3-15`：`nd_demand_t` 内部只有 config、累计值、slides、value、fee_value。
- `application/metering/demand_registry.h`：多路需量对象和功率来源。

### 扩展点

1. **只读 snapshot**：current/fee/config。
2. **reset / next_period**：IC5 方法。
3. **last/status/capture_time/period start**：IDIS 需要，但现有 `nd_demand_t` 不存；已放 `domain/metering/demand_history.h`，target 维护历史。

### 建议接口

```c
/* additive to domain/metering/demand.h */
typedef struct {
    uint32_t current_value;
    uint32_t current_fee_value;
    uint32_t period_seconds;   /* 由 config.sliding * 60 推导 */
    uint16_t periods;          /* 由 config.slide_num 推导 */
} nd_demand_snapshot_t;

int nd_demand_snapshot(const nd_demand_t *demand, nd_demand_snapshot_t *out);
int nd_demand_reset(nd_demand_t *demand);
int nd_demand_next_period(nd_demand_t *demand);
```

last/status/time 不放进 `nd_demand_t`。已落地 `domain/metering/demand_history.h`：

```c
typedef struct {
    uint32_t last_value;
    uint32_t last_fee_value;
    nd_datetime_t last_capture_time;
    nd_datetime_t period_start;
    uint8_t status;
} nd_demand_history_t;
```

历史由 target 维护和持久化。

### IDIS 用法

IC5 当前/上次平均值、status、capture_time、period、number_of_periods；IC4 最大需量和上次需量。

### OCP 分类

**加法式 API** + **target 新状态**。不改 `nd_demand_t` 布局，不让所有产品为 IDIS 历史多付 RAM。

## 2.4 费率和日历（tariff）

### 现有契约

- `domain/tariff/tariff.h`：`nd_tariff_table_t`，14 季、8 日表、14 时段、20 假日、12 费率。
- `nd_tariff_select_day_table`、`nd_tariff_select_period`、`nd_tariff_select_fee`。
- `targets/stategrid_meter/app/tariff_lookup.c`：active 日表和费率查找。
- `targets/stategrid_meter/persistence/legacy_tariff_parser.c`：EEPROM 参数解析。

### 扩展点

1. **active/passive 四层日历**：season、week、day profile。
2. **特殊日**：IDIS day_id 条目。
3. **Register Activation**：assignment、mask_list、active_mask。
4. **Active Tariff**：当前费率缓存。

### 已落地契约

`domain/tariff/activity_calendar.h` 定义 active/passive 两组 `nd_calendar_bank_t`，包含 season、week、day/action。数组由 target 提供存储，domain 不分配。

早期提议的 `nd_activity_calendar_create/destroy` 不采用。是否提供 `select` 和 `activate` 函数，等状态机评审后再定。

### OCP 分类

**新模块**。`nd_tariff_table_t` 不扩字段；IDIS 四层日历是新类型。现有产品继续用旧表和旧查找。

## 2.5 事件（events）

### 现有契约

- `domain/events/duration.h`：`nd_event_duration_t`、`nd_event_transition_t`。
- `power_off.h`、`over_current.h`、`cover_open.h`、`neutral_current.h`、`generic.h`。
- `targets/stategrid_meter/app/events/legacy/*`：698 事件参数和记录。

### 扩展点

1. **IDIS 事件码映射**：检测器 transition -> `event_code`。
2. **事件对象/事件计数器**：每个日志一个当前事件码和计数器。
3. **告警位**：事件码 -> Alarm Register 位。
4. **事件日志**：事件码 + 时间 + 参数 -> Profile Generic。

### 已落地契约

`domain/events/event_record.h` 定义 `nd_event_record_t` 和 `nd_event_kind_t`。target 内部静态规则：

```c
/* targets/idis_ip_meter/cosem/nd_idis_event_map.h */
typedef struct {
    uint16_t event_code;
    uint8_t log_id;       /* standard/fraud/disconnector/mbus/pq/comm */
    uint8_t counter_id;
    uint32_t alarm_bit;
} nd_idis_event_rule_t;

const nd_idis_event_rule_t *nd_idis_event_rule(uint16_t source_event);
```

### OCP 分类

**target adapter**。`domain/events` 只产生通用 transition，不出现 IDIS 事件码。

## 2.6 冻结和 Profile（freeze / profile）

### 现有契约

- `domain/freeze/schedule.h`：周期、月、结算到期。
- `domain/freeze/backfill.h`：掉电补冻结。
- `domain/freeze/sequence.h`：序号回滚和恢复。
- `targets/stategrid_meter/app/freeze/legacy/gs_freeze.c`：698 冻结记录。

### 扩展点

1. **IDIS Profile Generic 存储**：环形缓冲、记录头、status、null-data。
2. **capture 值**：`domain/freeze/capture.h` 的 `nd_capture_snapshot_t`；target 按 capture_objects 调 domain/port 填值。
3. **capture dispatcher**：按 `nd_capture_object_t` 调 `nd_cosem_port.get`。
4. **Billing/LP/PQ/Event/M-Bus profile**：共用 store，不同 capture/容量。

### 建议接口

```c
/* targets/idis_ip_meter/cosem/nd_profile_store.h */
typedef struct {
    nd_store_t *store;
    uint32_t base_offset;
    uint16_t capacity;
    uint16_t slot_size;
    uint16_t head;
    uint16_t entries;
} nd_profile_store_t;

int nd_profile_store_init(nd_profile_store_t *profile, nd_store_t *store,
                          uint32_t base_offset, uint16_t capacity,
                          uint16_t slot_size);

int nd_profile_store_append(nd_profile_store_t *profile,
                            const nd_datetime_t *time, uint8_t status,
                            const uint8_t *record, size_t length);
int nd_profile_store_read(nd_profile_store_t *profile, uint32_t index,
                          uint8_t *record, size_t capacity, size_t *length);
int nd_profile_store_reset(nd_profile_store_t *profile);
```

`nd_store_t` 复用 `domain/common/store.h`；需要块擦除时 target 再包一层 flash 驱动，不改 domain。

### OCP 分类

**target 新模块**。复用 `nd_freeze_*` 调度和 `nd_store_t`，不改 698 记录格式。

## 2.7 负荷控制（load_control）

### 现有契约

- `domain/load_control/load_control.h`：`load_control_state_t`、`load_control_set_command`、`load_control_second`、`load_control_feedback`。
- `domain/load_control/relay_status.h`：继电器反馈端口。
- `targets/stategrid_meter/app/relay_control_adapter.c`：旧控制块、继电器、LED、事件桥接。

### 扩展点

1. **IC70 Disconnect Control**：output_state、control_state、control_mode。
2. **IC71 Limiter**：threshold、duration、emergency profile、actions。
3. **脚本/远程命令**：IC70 方法映射到 `domain/load_control/disconnect.h` 状态转换；不复用 legacy command 位。

### 建议接口

已落地 `domain/load_control/disconnect.h`：

```c
typedef struct {
    nd_disconnect_state_t control_state;
    uint8_t output_state;
    uint8_t control_mode; /* 0..6 */
    nd_disconnect_trigger_t last_trigger;
    nd_datetime_t last_change;
} nd_disconnect_snapshot_t;

/* domain/load_control/limiter.h (optional new module) */
typedef struct nd_limiter nd_limiter_t;
nd_limiter_t *nd_limiter_create(nd_allocator_t *allocator,
                                const nd_limiter_config_t *config);
void nd_limiter_on_second(nd_limiter_t *limiter, const nd_load_inputs_t *inputs);
```

### OCP 分类

**domain 新状态 + target adapter**。`load_control_state_t` 不改语义；IC70 用 `domain/load_control/disconnect.h`，IC71 的 limiter 状态仍待定。

熔丝监视 `1-0:31/51/71.4.0.255` 同时被标成 IC21 Register Monitor 和 IC5 Demand Register，是标准冲突 C1。解决前不建类、不建接口，`obis_logic_chains.csv` 标 `blocked`。

## 2.8 时钟和 NTP（common.clock / services.time）

### 现有契约

- `domain/common/calendar.h`：`nd_datetime_t`、日期/时间校验、总天数、总分钟、weekday、RTC 格式。
- target 通过 `instance->time` 和 `targets/stategrid_meter/app/driver_entry.c:118,374` 的 RTC 中断维护时间。
- 没有 NTP。

### 扩展点

1. **Clock port**：读/写 RTC 到 `nd_datetime_t`。
2. **Clock value**：`domain/common/clock_value.h` 增加 hundredths/deviation/status。
3. **时区/DST**：target clock config。
4. **NTP**：`services.time` 新模块，成功后写 clock port。

### 建议接口

```c
/* target clock_port.h */
typedef struct {
    void *ctx;
    int (*read)(void *ctx, nd_datetime_t *now);
    int (*write)(void *ctx, const nd_datetime_t *now);
} nd_clock_port_t;

typedef struct {
    int16_t time_zone_minutes;
    bool dst_enabled;
    nd_datetime_t dst_begin;
    nd_datetime_t dst_end;
    int8_t dst_deviation_minutes;
    uint8_t clock_base;
} nd_clock_config_t;
```

### OCP 分类

**target port**。`domain/common/calendar` 只提供纯函数；时区和 DST 是 target 配置。

## 2.9 安全（security）

### 现有契约

- `infra/security/crypto/src`：nx_crypto AES-GCM、ECDSA、SHA、DRBG。
- `infra/security/esam/esam_status.h`：ESAM 状态。
- `targets/stategrid_meter/security/esam_pro.c`：产品 ESAM 适配。
- 没有公开 crypto 头，没有 DLMS 安全上下文。

### 扩展点

1. **crypto port**：AES-GCM、SHA-256、ECDSA、random。
2. **key store**：GUEK/GUBK/GAK、HLS secret、帧计数器。
3. **DLMS security context**：`nd_dlms_security_ctx_t`。

### 建议接口

```c
/* components/protocol/dlms/include/nd_dlms_security.h */
typedef struct {
    void *ctx;
    int (*aes_gcm_encrypt)(void *ctx, const uint8_t key[16],
                           const uint8_t *iv, size_t iv_len,
                           const uint8_t *aad, size_t aad_len,
                           const uint8_t *in, size_t len,
                           uint8_t *out, uint8_t tag[16]);
    int (*aes_gcm_decrypt)(void *ctx, const uint8_t key[16],
                           const uint8_t *iv, size_t iv_len,
                           const uint8_t *aad, size_t aad_len,
                           const uint8_t *in, size_t len,
                           uint8_t *out, const uint8_t tag[16]);
    int (*sha256)(void *ctx, const uint8_t *in, size_t len, uint8_t out[32]);
    int (*ecdsa_verify)(void *ctx, const uint8_t *pub, size_t pub_len,
                        const uint8_t *hash, size_t hash_len,
                        const uint8_t *sig, size_t sig_len);
    int (*random)(void *ctx, uint8_t *out, size_t len);
} nd_crypto_port_t;

typedef struct {
    void *ctx;
    int (*read)(void *ctx, uint16_t key_id, uint8_t *key, size_t length);
    int (*write)(void *ctx, uint16_t key_id, const uint8_t *key, size_t length);
} nd_key_store_t;
```

### OCP 分类

**port + adapter**。nx_crypto 和 ESAM 不改；target 实现 `nd_crypto_port_t` 和 `nd_key_store_t`。

## 2.10 关联和 SAP（association）

### 现有契约

- `application/adapters/dlms` 是 staging，没有运行时关联。
- `components/protocol/dlms` 是新建组件。

### 扩展点

1. **DLMS association**：AARQ/AARE、HLS、security。
2. **SAP 表**：SAP -> logical device。
3. **Association LN 类**：object_list、secret、user list。

### 建议接口

```c
/* components/protocol/dlms/include/nd_dlms_server.h */
typedef struct {
    uint8_t client_sap;
    uint8_t state;
    uint8_t auth;
    uint8_t security_policy;
    uint8_t security_suite;
    uint16_t max_rx_pdu;
    uint16_t max_tx_pdu;
    uint32_t invoke_id;
    nd_dlms_security_ctx_t *security;
} nd_dlms_assoc_t;

int nd_dlms_assoc_connect(nd_dlms_assoc_t *assoc, const nd_dlms_aarq_t *aarq);
int nd_dlms_assoc_disconnect(nd_dlms_assoc_t *assoc);
```

### OCP 分类

**新组件**。不复用 `application/adapters/dlms` 的全局状态；旧代码只作参考。

## 2.11 网络（network）

### 现有契约

无 IP 栈、无 Ethernet/G3/GPRS 硬件。`components/services/ip` 只有规划。

### 扩展点

1. **`nd_ip_port_t`**：open/close/send/recv。
2. **target net adapters**：lwIP、G3 6LoWPAN、PPP。
3. **网络配置对象**：IC41/42/48/43/44/45/47/27/28/29/90/91/92/100。

### 建议接口

```c
/* components/services/ip/include/nd_ip_port.h */
typedef struct {
    uint8_t address[16];
    uint16_t port;
    uint8_t family;  /* 4 or 6 */
} nd_ip_endpoint_t;

typedef struct {
    void *ctx;
    int (*open)(void *ctx, const nd_ip_endpoint_t *local);
    int (*close)(void *ctx);
    int (*send)(void *ctx, const nd_ip_endpoint_t *peer,
                const uint8_t *data, size_t length);
    int (*recv)(void *ctx, nd_ip_endpoint_t *peer,
                uint8_t *data, size_t capacity, uint32_t timeout_ms);
} nd_ip_port_t;
```

### OCP 分类

**新组件/port**。不把 IP 栈塞进 COSEM 类。

## 2.12 本地口和 HDLC（protocol.link）

### 现有契约

- `components/services/channel/nd_channel.h`：非阻塞字节通道。
- `infra/channel/fifo_channel.c`：旧 FIFO 包装。
- `targets/stategrid_meter/board/uart_driver.c`：UART。

### 扩展点

1. **DLMS link**：`nd_dlms_link_t`，包 `nd_channel_t`。
2. **本地口配置**：IC19；HDLC 配置：IC23。

### 建议接口

```c
/* components/protocol/dlms/include/nd_dlms_link.h */
typedef struct {
    nd_channel_t *channel;
    uint16_t max_info_tx;
    uint16_t max_info_rx;
} nd_dlms_link_t;
```

### OCP 分类

**复用 `nd_channel_t` + 新 DLMS link**。UART 驱动不改。

## 2.13 Push（protocol.push）

### 现有契约

无 Push 引擎、无 Data Notification。

### 扩展点

1. **target push engine**：读取 `push_object_list`、窗口、重试、保护。
2. **transport port**：把 Data Notification APDU 交给 DLMS/IP。

### 建议接口

```c
/* targets/idis_ip_meter/cosem/nd_push.h */
typedef struct {
    void *ctx;
    int (*send)(void *ctx, const uint8_t *apdu, size_t length);
} nd_push_transport_t;

int nd_push_trigger(nd_push_setup_t *setup, nd_push_transport_t *transport);
```

### OCP 分类

**target 新模块**。复用 `nd_cosem_port` 和 `nd_ip_port`，不改现有组件。

## 2.14 NTP（services.time）

### 现有契约

无。

### 扩展点

target `services/time`，成功后调用 clock port。

### 建议接口

```c
typedef struct {
    void *ctx;
    int (*now)(void *ctx, uint64_t *unix_seconds);
} nd_time_source_t;
```

### OCP 分类

**target 新模块**，可选。

## 2.15 功能控制（protocol.function）

### 现有契约

无。

### 扩展点

target 位图和 EEPROM；`set_function_status` 修改 profile 捕获门控。

### 建议接口

```c
typedef struct {
    uint8_t function_id;
    bool enabled;
} nd_function_state_t;

bool nd_function_enabled(uint8_t function_id);
int nd_function_set(uint8_t function_id, bool enabled);
```

### OCP 分类

**target 新模块**。

## 2.16 产品配置（product）

### 现有契约

无 IDIS 产品配置；现有制造参数散落在 legacy 控制块和 EEPROM。

### 扩展点

target `nd_product_config_t`：System Title、LDN、Device ID 1..6、CTI 参数。

### 建议接口

```c
typedef struct {
    uint8_t system_title[8];
    char logical_device_name[17];
    uint8_t device_id[6][32];
    uint8_t device_id_len[6];
} nd_product_config_t;
```

### OCP 分类

**target 新模块**。

## 2.17 M-Bus（m-bus）

### 现有契约

无 M-Bus 组件和硬件，只有 UART。

### 扩展点

1. **`components/protocol/mbus`**：帧、链路、安全。
2. **`nd_mbus_link_t`**：wired/wireless 收发。
3. **target M-Bus client/value/profile/control**：IC72/74，复用 IC4/IC7/IC70/IC122。

### 建议接口

```c
/* components/protocol/mbus/include/nd_mbus.h */
typedef struct {
    void *ctx;
    int (*send)(void *ctx, const uint8_t *frame, size_t length);
    int (*recv)(void *ctx, uint8_t *frame, size_t capacity, uint32_t timeout_ms);
} nd_mbus_link_t;

typedef struct {
    uint8_t primary_address;
    uint32_t identification_number;
    uint16_t manufacturer_id;
    uint8_t version;
    uint8_t device_type;
} nd_mbus_identity_t;
```

### OCP 分类

**新组件**。UART/board 通过 target adapter 绑定。

## 2.18 显示和 Consumer Message（display）

### 现有契约

- `domain/display/backlight.h`：`nd_backlight_port_t`。
- `application/apps/display_applications.h` 和 target `display.c`：legacy 显示。
- 没有 IDIS 显示列表模型。

### 扩展点

1. **display model**：General/Alternate display profile 的 capture objects。
2. **Consumer Message**：文本和代码。

### 建议接口

```c
typedef struct {
    void *ctx;
    int (*show_text)(void *ctx, const char *text, size_t length);
    int (*show_code)(void *ctx, uint16_t code);
} nd_display_port_t;
```

### OCP 分类

**新模块/target adapter**。`nd_backlight_port_t` 不改，显示模型可选。

## 2.19 升级（upgrade）

### 现有契约

- `targets/stategrid_meter/upgrade/upgrade.c:42` `upgrade_file_handle`，`:123` `upgrade_check_handle`。
- `infra/boot/Updata`：flash/升级。

### 扩展点

1. **Image Transfer 类**：IC18 状态和四个方法。
2. **image port**：写 flash、校验签名、激活。

### 建议接口

```c
typedef struct {
    void *ctx;
    int (*write)(void *ctx, uint32_t offset, const uint8_t *data, size_t length);
    int (*verify)(void *ctx);
    int (*activate)(void *ctx);
} nd_image_port_t;
```

### OCP 分类

**target adapter**。legacy upgrade 不改，IDIS 新类包一层。

## 2.20 Profile 存储（跨 domain）

### 现有契约

无 IDIS Profile Generic。`domain/freeze` 只提供调度；`nd_store_t` 提供字节读写。

### 扩展点

target `nd_profile_store_t`，见 2.6。所有 Billing/LP/PQ/Event/M-Bus/Display profile 共用。

### OCP 分类

**target 新组件**。不修改 `domain/freeze`。

## 2.21 告警（跨 domain）

### 现有契约

无。`domain/events` 只有检测器。

### 扩展点

target `nd_alarm_state_t`：Alarm Register 1/2、Filter 1/2、Descriptor 1/2、Monitor 1/2。

### 建议接口

```c
typedef struct {
    uint32_t registers[2];
    uint32_t filters[2];
    nd_capture_object_t descriptors[2][16];
    uint8_t descriptor_count[2];
} nd_alarm_state_t;
```

### OCP 分类

**target 新组件**。事件码映射也是 target。

## 2.22 脚本和调度（跨 domain）

### 现有契约

无通用脚本引擎。`mapper_698` 动作表是 698 专用。

### 扩展点

target `nd_script_execute`，动作通过 `nd_cosem_port.set/action`。调度器提供 `execution_time`。

### 建议接口

```c
int nd_script_execute(const nd_script_table_t *table, uint16_t script_id,
                      nd_cosem_port_t *port, uint8_t client_sap);
```

### OCP 分类

**target 新组件**。

## 2.23 存储和 crypto（跨 domain）

### 存储

- 现有 `nd_store_t`、`nd_parameter_store_t` 不变。
- IDIS 分区在 target `idis_persistence.c` 定义。
- 需要块擦除时 target 包 flash 驱动，不改 `nd_store_t`。

### Crypto

- 现有 nx_crypto/ESAM 不变。
- 新增 `nd_crypto_port_t`，target adapter 实现。
- 新增 `nd_key_store_t`，target EEPROM/ESAM 实现。

## 3. 接口放置位置

| 接口 | 放置位置 | 原因 |
|---|---|---|
| `nd_cosem_port_t` | `components/protocol/dlms/include` | DLMS 定义，target 实现 |
| `nd_dlms_assoc_t`、`nd_dlms_link_t` | `components/protocol/dlms/include` | DLMS 组件契约 |
| `nd_crypto_port_t` | `components/protocol/dlms/include` | DLMS 安全消费者定义 |
| `nd_ip_port_t` | `components/services/ip/include` | IP 服务组件契约 |
| `nd_mbus_link_t` | `components/protocol/mbus/include` | M-Bus 组件契约 |
| `nd_measurement_port_t` | `targets/idis_ip_meter/cosem` | IDIS target 消费者定义 |
| `nd_clock_port_t` | `targets/idis_ip_meter/cosem` | IDIS target 消费者定义 |
| `nd_key_store_t` | `targets/idis_ip_meter/security` | 产品密钥存储 |
| `nd_profile_store_t` | `targets/idis_ip_meter/cosem` | IDIS profile 存储 |
| `nd_push_transport_t` | `targets/idis_ip_meter/cosem` | IDIS Push |
| `nd_display_port_t` | `targets/idis_ip_meter/cosem` | IDIS 显示 |
| `nd_image_port_t` | `targets/idis_ip_meter/cosem` | IDIS Image Transfer |

新组件加自己的 `component.yaml`，在 `products/*/product.yaml` 里选择；现有组件的 `component.yaml` 不改。产品差异放 target 构建配置，不放共享组件的默认值。

## 4. 不应该扩展的地方

1. 不在 `nd_energy_book_t`、`nd_demand_t`、`nd_tariff_table_t`、`load_control_state_t` 里加 IDIS 专用字段。
2. 不在 `domain/events` 里加 IDIS 事件码或告警位。
3. 不在 `domain/freeze` 里加 IDIS Profile 记录格式。
4. 不在 `components/` 里加 OBIS、class_id 或 COSEM 类。
5. 不在共享组件里用 `#ifdef IDIS`；产品选择只放 target/CMake。
6. 不为 OCP 引入动态注册表或 plugin 框架；C 里用静态 port/adapter 就够。

## 5. 落地顺序

1. 现有 domain 的加法式 API：`nd_demand_snapshot`、`nd_demand_reset`、`nd_demand_next_period`。
2. 新 domain 模块：`measurement`、`activity_calendar`、`special_days`、`register_activation`。
3. target port/adapter：clock、measurement、demand history、disconnect、limiter、product。
4. target 新组件：profile store、alarm、script、push、function。
5. 新协议组件：DLMS、M-Bus、IP。
6. 每步都保留旧产品契约测试；共享组件只在第 1 步允许加法式修改。
