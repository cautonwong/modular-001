# IDIS P3 domain 逻辑链和代码嵌入

状态：2026-11-11。本文把 `obis_logic_chains.csv` 的链路落到具体 domain 数据结构、现有代码入口和 target 落点。

当前 worktree 已有纵向切片：`nd_idis_profile.c`、`nd_idis_profiles.c`、`classes/nd_ic_profile_generic.c`、`nd_idis_event.c`、`classes/nd_ic_data.c`，测试 `test_idis_profile_path.c`、`test_idis_event_path.c`，host `targets/host/idis_host_main.c`。多 profile 和自动 event log 已接上。

配套：

- `obis_domain_embedding.csv`：362 个 OBIS 的对象级数据结构、domain 组件、现有代码、嵌入方式和缺口。
- `domain_member_coverage.csv`：1979 条成员的 owner、契约、data_structure、domain_components。
- `chain_templates.csv`：74 个链路模板的索引。
- `domain-preparation.md`：domain 缺口和准备顺序。

## 1. 链路索引

| 链路 | 代表 OBIS | 经过的 domain/组件 | 关键契约 | 状态 |
|---|---|---|---|---|
| 电能寄存器 | `1-0:1.8.0.255` | metering -> target register -> EEPROM | `energy_set.h` | reuse + target mapping |
| 需量寄存器 | `1-0:1.6.0.255` | metering.demand -> history -> EEPROM | `demand.h` + `demand_history.h` | 更新+持久化 |
| 结算 profile | `0-0:98.1.0.255` | freeze -> metering/tariff/clock -> capture -> profile store | `capture.h` + `nd_profile_store` | partial |
| 负荷 profile | `1-0:99.1.0.255` | freeze -> metering/measurement -> capture -> profile store | `capture.h` | partial |
| PQ profile/log | `1-0:99.14.0.255` | PQ detector -> event engine；measurement average -> profile | `pq.h` + `capture.h` | 检测器 + profile 纵向切片 |
| 事件和告警 | `0-0:96.11.*`、`0-0:97.98.*` | events -> target event engine -> alarm/profile | `event_record.h` | 日志/状态/持久化 |
| 日历和脚本 | `0-0:13.0.0.255` | tariff -> special days -> calendar -> target action | `activity_calendar.h` | IC11/IC20 已接，脚本执行待补 |
| 拉闸和限流 | `0-0:96.3.10.255`、`0-0:17.0.0.255` | load_control -> disconnect -> relay | `disconnect.h` | partial/blocked |
| 时钟和本地时间 | `0-0:1.0.0.255` | clock config -> DST -> calendar -> RTC | `clock.h` + `clock_value.h` | 属性 1..9、方法 1..6 |
| M-Bus | `0-1:24.*` | M-Bus link -> client -> value/profile | `nd_mbus.h` | new |
| 关联和安全 | `0-0:43.0.0.255` | DLMS assoc/security -> crypto port -> ESAM | `nd_dlms_security.h` | new |
| 固件升级 | `0-0:44.0.0.255` | image -> flash -> bootloader | `nd_image_port_t` | new |

## 2. 电能寄存器

代表 OBIS：`1-0:1.8.0.255`、`1-0:2.8.0.255`、`1-0:3.8.0.255`、`1-0:4.8.0.255`、`1-0:5.8` 到 `1-0:8.8`、`1-0:9.8/10.8`、`1-0:15.8/16.8`。

数据：

```c
nd_energy_set_t set;
set.active_import.slots[tariff]   /* nd_energy_amount_t {integer, fraction} */
set.reactive_q1..q4.slots[tariff]
set.apparent_import/export.slots[tariff]
```

链路：

```text
GET 1-0:1.8.1.255 attr 2
  -> nd_cosem_port_get
  -> nd_ic_register_get
  -> nd_idis_energy_map(ln, &kind, &tariff)
  -> nd_energy_read_set(&set, kind, tariff, resolution)   /* 待实现 */
  -> nd_energy_read_amount(&amount, meter_const, resolution)
  -> A-XDR double-long-unsigned
```

现有代码：

- `domain/metering/energy.h:50-72`：`nd_energy_book_init`、`nd_energy_read`、`nd_energy_read_combined`。
- `domain/metering/metering.h:27-54`：`metering_create`、`metering_read`、`metering_export/import`。
- `targets/stategrid_meter/app/metering_energy_adapter.c`：legacy 控制块适配。
- `targets/stategrid_meter/persistence/legacy_energy_store.c`：698 电能切片。

嵌入：

- IDIS target 新建自己的 `metering_state_t`，内部用 `nd_energy_set_t`，不复用 `mbase_control_block_t`。
- 现有 `metering_state_t` 只支持 forward/reverse，不改布局；IDIS 用新集合。
- 费率、象限、apparent 的 OBIS 到物理通道组合的映射放 target `nd_idis_energy_map`；derived import/export/combined 在 target 组合。
- 持久化用 EEPROM 电能区，记录 `nd_energy_set_t` 的定长快照。
- `meter_const` 和 scaler/unit 必须进状态或 target 配置，否则 fraction 无法换算。

缺口：四象限和 apparent 的实测来源、结算快照、IDIS scaler/unit 表、105 三相总电能。

## 3. 需量寄存器

代表 OBIS：`1-0:1.4/5/6.*`、`1-0:9/10.4/5/6.*`、`1-0:3/4.4/5/6.*`。

数据：

```c
nd_demand_t *demand;              /* current value/fee/config */
nd_demand_history_t history;      /* last/capture_time/period_start/status */
```

链路：

```text
GET 1-0:1.6.1.255 attr 2
  -> nd_ic_demand_register_get
  -> nd_demand_snapshot / nd_demand_history
  -> A-XDR

ACTION reset/next_period
  -> nd_ic_demand_register_action
  -> nd_demand_reset / nd_demand_next_period
```

现有代码：

- `domain/metering/demand.h`：`nd_demand_create`、`nd_demand_on_second`、`nd_demand_on_minute`、`nd_demand_value`、`nd_demand_fee_value`。
- `domain/metering/demand.c:3-15`：内部 config、累计值、slides、value、fee_value。
- `application/metering/demand_registry.h`：多路需量和功率来源。

嵌入：

- `nd_demand_snapshot`、`nd_demand_reset`、`nd_demand_next_period` 是加法 API，不改 `nd_demand_t` 布局。
- `nd_demand_history_t` 由 target 维护和持久化。
- 105 三相需量按相独立实例还是共享总需量，未定。
- 费率需量如果存在，由 target 把 tariff 作为参数传入，不放进 `nd_demand_t`。

缺口：last/status/capture_time、最大需量历史、105 相需量、掉电重建。

## 4. 结算 Profile

代表 OBIS：`0-0:98.1.0.255` 到 `0-0:98.x.0.255`。

数据：

```c
nd_capture_snapshot_t snapshot;   /* capture_time, status, values[] */
nd_capture_value_t values[];      /* unsigned、clock、octets、scaler_unit... */
nd_profile_store_t store;         /* ring, metadata, CRC */
```

链路：

```text
结算调度 domain/freeze
  -> target capture dispatcher（按 capture_objects 顺序）
  -> domain/metering energy value
  -> domain/tariff current tariff/status
  -> domain/common clock
  -> nd_capture_snapshot_t
  -> nd_profile_store_append
  -> SPI flash

GET profile buffer
  -> nd_ic_profile_generic_get
  -> nd_profile_store_read
  -> A-XDR array/structure
```

现有代码：

- `domain/freeze/schedule.h`：`nd_freeze_period_due`、`nd_freeze_month_due`、`nd_freeze_bill_due`。
- `targets/idis_ip_meter/cosem/nd_profile_store.h/.c`：ring、metadata、CRC。
- `domain/metering`、`domain/tariff`、`domain/common/calendar`。

嵌入：

- `domain/freeze` 只决定何时冻结；capture dispatcher 在 target。
- capture 值来自 domain 值对象，profile store 只序列化，不取值。
- capture 顺序必须按 profile 的 capture_objects，不是按 OBIS 排序。
- 结算 profile 和 698 `gs_freeze` 记录格式分离。

缺口：capture_objects 解析、记录格式、压缩、容量、selective access、掉电恢复。

## 5. 负荷 Profile

代表 OBIS：`1-0:99.1.0.255`、`1-0:99.2.0.255`。

数据：同结算 profile，捕获项是 clock、status、energy registers。

链路：

```text
周期调度 domain/freeze
  -> target capture dispatcher
  -> domain/metering 电能和状态
  -> nd_capture_snapshot_t
  -> profile store append

GET with selective access
  -> nd_ic_profile_generic_get
  -> profile store range read
  -> A-XDR
```

现有代码：`domain/freeze`、`domain/metering`、`nd_profile_store`。

嵌入：

- 周期 300/600/900/1800/3600/86400 由 profile 参数决定。
- 排序 1/4 由 profile 参数决定。
- null-data 压缩只在值/状态不变时使用，不能跨 capture 顺序。

缺口：capture 周期校验、排序对象、容量、压缩、选择性访问。

## 6. PQ Profile 和 PQ 日志

代表 OBIS：`1-0:99.14.0.255`、`0-0:99.98.4.255`。

数据：

```c
nd_event_record_t event;          /* PQ 事件 */
nd_measurement_value_t voltage;   /* L1/L2/L3 */
nd_measurement_value_t current;
nd_capture_snapshot_t snapshot;
```

链路：

```text
电压/电流采样
  -> domain/metering/measurement
  -> PQ 检测器（events 或新 domain 模块）
  -> nd_event_record_t
  -> target event engine（event code/alarm）
  -> PQ profile capture 或 PQ event log
  -> profile store
```

现有代码：`domain/events` 检测器、`domain/metering/measurement.h`、`nd_alarm_state`。

嵌入：

- PQ 检测器新建，不塞进 legacy `domain/events` 的通用去抖器。
- 事件码和告警位在 target 映射，domain 只产生事件记录。
- PQ profile 的捕获对象有冲突 C3，先按 IP profile 的 `0-0:96.10.4.255`，等确认。

缺口：PQ 阈值/持续时间、检测器、C3、capture 列、1152 容量。

## 7. 事件和告警

代表 OBIS：`0-0:96.11.*`、`0-0:96.15.*`、`0-0:97.97.*`、`0-0:97.98.*`。

数据：

```c
nd_event_record_t event;          /* kind/time/source/severity/duration/value */
uint32_t event_counters[12];
nd_alarm_state_t alarm;          /* registers[2], filters[2], rules */
nd_idis_event_rule_t rules[];    /* 52 bits, 57 event rules */
```

链路：

```text
domain/events 检测器
  -> nd_event_record_t
  -> target event engine
       -> event code
       -> event counter
       -> alarm register bit
       -> event log profile
  -> COSEM IC1 event object / counter / alarm register
```

现有代码：

- `domain/events/cover_open.c`、`over_current.c`、`neutral_current.c`、`power_off.c`、`duration.c`、`generic.c`。
- `targets/idis_ip_meter/cosem/nd_alarm_state.h/.c`。
- `targets/idis_ip_meter/cosem/nd_idis_event_map.h/.c`，由 `tools/gen_idis_alarm_map.py` 生成。
- `docs/idis/event_codes.csv`、`alarm_bits.csv`。

嵌入：

- domain 只产生语义事件，不出现 IDIS event code。
- target event engine 是唯一做 event code、counter、alarm bit 映射的地方。
- Alarm Descriptor/Monitor/Push 是 target 新模块，不塞进 `nd_alarm_state`。
- 事件日志用 profile store，capture 项是 clock + event code。

缺口：事件记录接入检测器、计数器、Alarm Descriptor/Monitor、Push、事件日志。

## 8. Activity Calendar 和 Script

代表 OBIS：`0-0:13.0.0.255`、`0-0:13.0.1.255`、`0-0:10.0.100.255`、`0-0:11.0.0.255`、`0-0:15.0.0.255`。

数据：

```c
nd_activity_calendar_t calendar;  /* active/passive bank */
nd_tariff_table_t tariff;         /* runtime active table */
nd_script_table_t script;         /* target: script id -> action list */
nd_single_action_schedule_t schedule;
```

链路：

```text
秒任务/时钟
  -> nd_activity_calendar_select
       -> season -> week -> day_id -> start_time
  -> script logical name + selector
  -> target script table
  -> action（SET/ACTION 到目标 COSEM 对象或 domain）
       -> tariff switch / disconnect / display / push
```

现有代码：

- `domain/common/calendar.h`：日期/时间校验、weekday、总分钟。
- `domain/tariff/tariff.h`：`nd_tariff_table_t`、`nd_tariff_select_*`。
- `targets/stategrid_meter/app/tariff_lookup.c`：active 日表和费率查找。
- 没有 IDIS script table/scheduler。

嵌入：

- `nd_activity_calendar_t` 存 active/passive 原始条目，target 提供数组存储。
- `nd_tariff_table_t` 是运行时展开结果，不直接持久化 IDIS 结构。
- script table 和 scheduler 放 target，domain 只提供选择和领域动作。
- 日历激活必须原子：先写持久化副本，再切 active。

缺口：激活/选择函数、容量、特殊日、script action 规格、脚本执行器。

## 9. Disconnect 和 Limiter

代表 OBIS：`0-0:96.3.10.255`（IC70）、`0-0:17.0.0.255`（IC71）。

数据：

```c
nd_disconnect_snapshot_t disconnect; /* state/output/control_mode/last_trigger */
load_control_state_t legacy_control; /* 现有 698 负荷控制，不直接复用语义 */
nd_relay_status_port_t relay;        /* 现有反馈端口；动作由 target relay adapter */
```

链路：

```text
IC70 remote_disconnect/reconnect
  -> nd_ic_disconnect_action
  -> domain/load_control/disconnect
  -> target relay adapter
  -> 继电器反馈（nd_relay_status_port_t）-> output_state

IC71 threshold
  -> limiter 检测（待定）
  -> action -> disconnect/script
```

现有代码：

- `domain/load_control/load_control.h`：legacy 命令、定时器、反馈。
- `domain/load_control/relay_status.h`、`relay_control_port.h`。
- `targets/stategrid_meter/app/relay_control_adapter.c`。

嵌入：

- IC70 用 `domain/load_control/disconnect.h`，不复用 legacy command 位。
- `load_control_state_t` 保持给 698 产品。
- IC71 limiter 是新模块，和 IC70 分开。
- C1 熔丝监督冲突解决前，不实现 IC21/IC5 相关逻辑。

缺口：control_mode 完整矩阵、limiter 状态、C1、relay 反馈语义。

## 10. 时钟和本地时间

代表 OBIS：`0-0:1.0.0.255`、`1-0:0.9.1.255`、`1-0:0.9.2.255`。

数据：

```c
nd_clock_value_t clock;   /* time/hundredths/deviation/status */
nd_datetime_t local;      /* domain/common/calendar */
nd_clock_config_t config; /* timezone/DST，target */
```

链路：

```text
GET clock attr 2
  -> nd_ic_clock_get
  -> target clock port read
  -> domain clock_value
  -> A-XDR date-time

SET clock attr 2
  -> 校验时间/权限
  -> domain calendar 校验
  -> target clock port write
  -> RTC + EEPROM
```

现有代码：`domain/common/calendar.h`、`targets/stategrid_meter/app/driver_entry.c` 的 RTC 中断。

嵌入：

- `nd_datetime_t` 不加字段，新增 `nd_clock_value_t`。
- 时区/DST 归 target clock config，还是新 domain 模块，待定。
- local time/date 由 clock + timezone 派生，不单独存。

缺口：hundredths/deviation/status、时区/DST、时钟设置权限、时钟同步事件。

## 11. M-Bus

代表 OBIS：`0-1:24.*` 到 `0-4:24.*`。

数据：

```c
nd_mbus_link_t link;
nd_mbus_identity_t identity;
nd_mbus_client_t client;      /* target */
nd_mbus_value_t values[];     /* target */
nd_profile_store_t profiles;  /* 4 通道 */
```

链路：

```text
M-Bus 调度
  -> nd_mbus_link_t send/recv
  -> target M-Bus client
  -> 设备值/状态
  -> IC3/IC4/IC7 对象
  -> 事件 -> event record -> M-Bus event log
```

现有代码：`components/protocol/mbus/include/nd_mbus.h` 只有 link 形状，没有实现。

嵌入：

- wire/security 放 `components/protocol/mbus`。
- 设备模型、通道、profile 放 target。
- M-Bus 是独立有界上下文，不塞进 metering。
- 4 通道的 profile/control 共用 store，不同容量。

缺口：有线/无线模块、EN 13757-2/3/4/7、加密、设备模型、profile。

## 12. 关联和安全

代表 OBIS：`0-0:43.0.0.255`、`0-0:43.0.1.255`。

数据：

```c
nd_dlms_assoc_t assoc;
nd_dlms_security_ctx_t security;
nd_crypto_port_t crypto;
key_store_t keys;          /* target */
frame_counters_t counters; /* target persistence */
```

链路：

```text
AARQ
  -> nd_dlms_assoc
  -> security setup / HLS
  -> nd_crypto_port_t
  -> target key store / ESAM
  -> AARE

GET/SET security setup
  -> nd_ic_security_setup
  -> target key store / security ctx
  -> EEPROM/ESAM
```

现有代码：`components/protocol/dlms` 的 assoc/security/apdu skeleton；`nd_alarm_state` 无关。

嵌入：

- DLMS 只处理 APDU 安全头和 HLS 流程，密钥由 target 管。
- 长期密钥优先 ESAM，EEPROM 只放非密钥配置。
- 帧计数器按 D8 持久化。
- 安全实现阶段 4，不放进准备。

缺口：HLS/GCM、ESAM 容量、密钥注入、测试向量。

## 13. 固件升级

代表 OBIS：`0-0:44.0.0.255` 等 IC18 对象。

数据：

```c
image_state_t image;   /* target */
flash_partition_t slot;
signature_ctx_t sig;
```

链路：

```text
Image transfer action
  -> nd_ic_image
  -> target image state
  -> flash write
  -> signature verify
  -> boot flag
  -> bootloader
```

现有代码：`upgrade_file_handle` legacy，不是 COSEM Image Transfer。

嵌入：target 新模块 + `nd_image_port_t`；不复用 698 升级文件句柄。

缺口：镜像格式、签名、双分区、回滚、bootloader 接口。

## 14. 嵌入规则

1. domain 只放语义和状态，不出现 OBIS、class_id、attribute_id、A-XDR。
2. target 类只做 OBIS 到 domain/port 的映射和 A-XDR 编解码。
3. 现有 domain 能支撑的，加 snapshot/查询 API，不改旧结构。
4. 生命周期不同的状态，新建 domain 类型或 target 状态，不硬塞进旧结构。
5. 记录格式和持久化放 target，domain 只提供值。
6. 跨 domain 的组合在 target 做，domain 不互相 include。
7. infra 只允许 target 直接调用。

## 15. 下一步

1. 把 `energy_set`、`demand_history`、`activity_calendar`、`capture` 的纯函数补上，先做 host 测试。
2. 实现 target capture dispatcher 的 fake 版本，验证 billing/LP/PQ 三条链。
3. 把 event record 接到现有 `domain/events` 检测器，验证 event code/counter/alarm 映射。
4. 用 `obis_domain_embedding.csv` 逐对象检查 owner 和缺口，关闭一个改一个。
