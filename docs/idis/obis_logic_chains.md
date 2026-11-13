# IDIS P3：每个 OBIS 的数据结构与逻辑链

本文回答三个问题。

1. 每个 OBIS 的每个属性和方法，背后是什么数据结构和状态。
2. 这个属性或方法的 GET、SET、ACTION 从 DLMS 线到领域代码、板级代码和持久化，走什么链路。
3. 链路跨哪些 domain 组件，怎样嵌入现有 `modular-001` 架构，哪些能复用，哪些要新增。

配套文件：

| 文件 | 内容 |
|---|---|
| `docs/idis/obis_logic_chains.csv` | 1979 行，逐 OBIS、逐属性/方法一行，22 列 |
| `docs/idis/obis_logic_chains_objects.md` | 362 个 OBIS 的对象级索引，按 domain 分组 |
| `docs/idis/domain_extension_points.md` | 每个 domain 的现有契约、扩展点、建议接口和 OCP 分类 |
| `docs/idis/domain_logic_chains.md` | 12 条跨 domain 链和代码嵌入 |
| `docs/idis/obis_domain_embedding.csv` | 362 个 OBIS 的对象级数据结构、domain 组件和代码锚点 |
| `docs/idis/chain_templates.csv` | 74 个链路模板索引 |
| `docs/idis/idis-pack3-plan.md` | 开发和阶段计划 |
| `docs/idis/obis_members.csv` | 原始成员矩阵，本文的输入 |

统计：

| 项 | 数量 |
|---|---|
| 具体 OBIS | 362 |
| 属性/方法行 | 1979 |
| 属性行 | 1631 |
| 方法行 | 348 |
| 链路模板 | 74 |
| 覆盖的 domain | 25 |
| 现有 domain 可直接复用 | 230 行 / 58 对象 |
| 现有 domain 部分可复用 | 703 行 / 122 对象 |
| 没有现有实现 | 1001 行 / 179 对象 |
| 被标准冲突阻塞 | 45 行 / 3 对象 |

“可复用”指现有 domain API 或数据结构能支撑语义，不代表 target 类已经存在。所有 COSEM 类、port 分派和 IDIS 对象代码仍然要新写。

## 1. 统一链路

### 1.1 分层

```text
DLMS APDU
  |
  v
components/protocol/dlms/
  nd_dlms_assoc / nd_dlms_security / nd_dlms_apdu / nd_dlms_link
  nd_cosem_port_t 声明
  |
  v
targets/idis_ip_meter/cosem/nd_cosem_port.c
  switch (class_id) -> nd_ic_*_get / set / action
  |
  v
targets/idis_ip_meter/cosem/classes/nd_ic_*.c
  按 ND_OBIS_* 分支
  |
  +--> domain/metering、domain/tariff、domain/events、domain/freeze、
  |    domain/load_control、domain/common/calendar
  |
  +--> nd_ip_port_t、nd_dlms_link_t、nd_mbus_link_t、nd_crypto_port_t
  |
  +--> infra（仅 target）：board / EEPROM / SPI flash / ESAM / RN8209
  |
  v
target adapter -> board / EEPROM / SPI flash / ESAM / RN8209 / relay
```

没有对象表，没有 class_id 到对象的索引，也没有按 OBIS 的二分查找。`nd_idis_ids.h` 只提供 OBIS 数值常量，类处理器按常量做 `if` 或 `switch` 分支。

类处理器可以直接调 `infra`，但只限 target 组合根可见的板级、存储和安全设施。跨 target 复用或需要 host 测试时，加一层 target adapter/port，不要让类处理器直接 include 具体 board 头。

### 1.2 GET

1. 关联层确认 SAP、认证状态和安全策略。
2. APDU 层解析 class_id、logical_name、attribute_id、selective access 和 invoke-id。
3. DLMS 服务层调用 `nd_cosem_port_t.get(ctx, client_sap, class_id, ln, attr, selector, out)`。
4. `nd_cosem_port.c` 按 class_id 进入对应类处理器。
5. 类处理器检查 logical_name 和 SAP 访问权限，读 domain 状态、target 状态或服务端口。
6. 类处理器用 `nd_axdr_writer_t` 写属性值，返回 DLMS 错误码。

### 1.3 SET

1. 前三步同 GET。
2. 类处理器校验属性是否可写、SAP 是否有权限、值域是否合法。
3. 写 domain API 或 target 状态。
4. 需要持久化的参数写 EEPROM 或参数区。
5. 返回错误码，DLMS 编码 SET-response。

### 1.4 ACTION

1. 前三步同 GET。
2. 类处理器按 method_id 分派。
3. 方法可以调用 domain API、另一个 COSEM 对象、脚本引擎、profile 捕获或安全服务。
4. 返回 ACTION-response，必要时带返回值。

### 1.5 数据形状约定

| COSEM 类型 | C 表示 | 所有者 |
|---|---|---|
| `logical_name` | `nd_obis_t`，6 字节 | `mapper_idis/nd_idis_ids.h` 定义，类处理器返回 |
| `scaler_unit` | `nd_scaler_unit_t`，scaler + unit | domain 或 target 类常量 |
| `date-time` | `nd_datetime_t`，12 字节 wire form 由 A-XDR 处理 | `domain/common/calendar` |
| `array` / `structure` | 直接写 A-XDR，不建动态值树 | 类处理器 |
| `octet-string` / `visible-string` | 指针 + 长度或固定数组 | target 状态或 domain 值 |
| `enum` / `boolean` / 整数 | C 的 `uint8_t`、`int16_t`、`uint32_t`、`int64_t` | domain 或 target |
| `bit-string` | 字节数组 + bit 长度 | target 状态 |
| `null-data` | A-XDR 标签，不占负载 | Profile 压缩路径 |

## 2. 数据和寄存器类

### 2.1 IC 1 Data

共 148 行，74 个对象。IC 1 不是一种数据结构，而是一组按 OBIS 分派的单值对象。

| 对象组 | 数据/状态 | 读取链路 | 写/动作 |
|---|---|---|---|
| LDN、Device ID 1..6 | target product config，固定字节串 | `nd_ic_data_get` -> target config -> A-XDR | 只读 |
| 事件对象 `0-0:96.11.*` | `uint8_t event_code`，初值 255 | target event engine -> event code | 只读 |
| 事件计数器 `0-0:96.15.*` | `uint32_t counter[12]` | target event engine -> counter | 只读 |
| 告警寄存器 `0-0:97.98.0/1` | `uint32_t alarm_bits[2]` | target alarm engine -> bits | 只读 |
| 告警过滤/描述符 | `uint32_t filter_mask[2]`、capture object 数组 | target alarm engine | SET 配置 |
| Profile status `0-0:96.10.*` | profile header 的 status 字节 | target profile store -> status | 只读 |
| Active tariff | `uint8_t fee` | `tariff_lookup_fee` -> fee | 只读 |
| M-Bus Device ID | M-Bus client 的 4 元组 | M-Bus client state -> octets | 只读 |
| 安全帧计数器 | `uint32_t fc_tx/fc_rx_*` | security ctx -> counter | 只读 |
| Consumer message | octet-string 文本/代码 | target display/CIP state | 只读 |

IC 1 的 `value` 类型很多，不能用一个 union 覆盖全部。类处理器必须按 OBIS 选择目标状态和编码方式；`obis_logic_chains.csv` 的 `data_structure` 列逐行给出具体状态。

### 2.2 IC 3 Register

共 400 行，100 个对象。

| 属性/方法 | 数据 | 链路 |
|---|---|---|
| attr 1 logical_name | `nd_obis_t` | 类处理器返回 `ND_OBIS_*` |
| attr 2 value | `int64_t` 领域值，底层可能是 `nd_energy_amount_t`、`uint32_t` 瞬时量或 threshold | 类处理器 -> domain read -> A-XDR |
| attr 3 scaler_unit | `nd_scaler_unit_t` | domain 常量或 target 配置 |
| method 1 reset | 无参数 | `metering_clear`、target reset 或只读寄存器拒绝 |

电能寄存器：

```text
DLMS GET 1-0:1.8.0.255 attr 2
  -> nd_cosem_port.get
  -> nd_ic_register_get
  -> logical_name == ND_OBIS_ACTIVE_ENERGY_IMPORT
  -> target metering adapter
  -> metering_read(state, ND_ENERGY_FORWARD, tariff, resolution)
  -> nd_energy_book_t.forward.slots[tariff]
  -> int64_t + scaler_unit
  -> nd_axdr double-long-unsigned
```

现有 `domain/metering/metering.h:38` 提供 `metering_read`，`:42` 提供 `metering_read_combined`，`:45` 提供 `metering_clear`。`domain/metering/energy.h:57` 提供 `nd_energy_read_amount`。target 侧 `targets/stategrid_meter/app/metering_energy_adapter.c:133` 已经演示了怎样把 legacy 数组导入 `metering_state_t`，但 IDIS target 应直接持有 `metering_state_t`，不要 include `kernel/legacy_control_block.h`。

缺口：每个 OBIS 到 direction、tariff、resolution 的映射表还没有；组合电能、无功/视在、105 三相的 scaler 需要逐项确认。

### 2.3 IC 4 Extended register

共 444 行，74 个对象。覆盖最大需量、上次需量、M-Bus value 和部分测量历史。

| 属性/方法 | 数据 | 链路 |
|---|---|---|
| attr 2 value | `int64_t` 或 `uint32_t`，由 domain 提供 | 类处理器 -> domain/ target state |
| attr 3 scaler_unit | `nd_scaler_unit_t` | domain 常量 |
| attr 4 status | `uint8_t` 状态位 | target state |
| attr 5 capture_time | `nd_datetime_t` | target state 或 profile header |
| method 1 reset | 无参数 | 清最大值/历史，或只读拒绝 |

最大需量需要 `value + capture_time + status` 三件套。现有 `nd_demand_t` 只有 `value` 和 `fee_value`，没有上次值、capture_time、status、period 起点的公开 API，见 `domain/metering/demand.h:30-41` 和 `domain/metering/demand.c:71-126`。IDIS 需要新增 demand snapshot API，或在 target 侧维护 `nd_demand_register_state_t`。

### 2.4 IC 5 Demand register

共 99 行，9 个对象。属性 2 到 9 是当前平均值、上次平均值、scaler_unit、status、capture_time、start_time_current、period、number_of_periods。

现有 `nd_demand_t` 是滑动窗口聚合：

- `nd_demand_on_second` 累计功率；
- `nd_demand_on_minute` 生成滑差窗口；
- `nd_demand_value` / `nd_demand_fee_value` 只返回当前值和当前费率值。

缺口：

1. 没有 `last_average_value`。
2. 没有 `status`、`capture_time`、`start_time_current`。
3. `period` 和 `number_of_periods` 需要由 `nd_demand_config_t` 的 `sliding` / `slide_num` 推导，或新增字段；当前没有 period API。
4. 没有 `reset` 方法。
5. `next_period` 只能通过 `nd_demand_on_minute` 间接触发，语义不等价。

嵌入方式：扩展 `domain/metering/demand.h`，增加 `nd_demand_snapshot_t` 和 `nd_demand_reset`，target 的 demand adapter 按 OBIS 维护每个需量对象的 snapshot。

### 2.5 IC 6 Register activation

共 8 行，2 个对象：电能和最大需量的 register activation。

数据：

```c
typedef struct {
    nd_register_assignment_t assignment[...];
    nd_mask_entry_t mask_list[...];
    uint8_t active_mask[8];
} nd_register_activation_t;
```

当前代码只有 legacy `mbase_cb->TOUNo` 和 `metering_add_pulses` 的 tariff 参数，没有对象级的 assignment、mask_list、active_mask。新增 target 状态，SET 写 EEPROM，`add_mask` / `delete_mask` 修改 `active_mask`。

## 3. 时钟、日历、调度和脚本

### 3.1 IC 8 Clock

9 个属性：

| 属性 | 数据 | 链路 |
|---|---|---|
| time | `nd_datetime_t` + 12 字节 date-time | target clock adapter -> RTC |
| time_zone | `int16_t` 分钟 | target clock config -> EEPROM |
| status | `uint8_t` | RTC 状态 |
| DST begin/end | `nd_datetime_t` | target clock config |
| DST deviation | `int8_t` 分钟 | target clock config |
| DST enabled | `bool` | target clock config |
| clock_base | `enum` | target clock config |

现有 `domain/common/calendar.h:24-39` 提供日期/时间校验、总天数、总分钟、weekday 和 RTC 格式转换。target 目前通过 `instance->time` 和 `targets/stategrid_meter/app/driver_entry.c:118,374` 的 RTC 中断维护时间。没有 clock port，也没有时区/DST 对象状态。

嵌入方式：新增 target clock adapter，读 RTC 到 `nd_datetime_t`，写前调用 `nd_calendar_date_valid/time_valid`；时区、DST 和 clock_base 放 EEPROM 参数区。

### 3.2 IC 11 Special days

IDIS 是 `array[0..30]` 的 day_id 条目。现有 `nd_tariff_table_t` 有 `nd_tariff_holiday_t holidays[20]`，见 `domain/tariff/tariff.h:20-28`。缺口是 20 项上限、day_id 语义和 IDIS 记录格式。target 新增 special-days 状态，复用现有节假日查找逻辑。

### 3.3 IC 20 Activity calendar

4 个对象：费率、拉闸、负荷管理、M-Bus。每个对象有 active/passive 两套 season、week、day profile，以及 `activate_passive_calendar` 方法。

现有 `nd_tariff_table_t` 是扁平化后的季节/日表/时段表，`nd_tariff_select_day_table`、`nd_tariff_select_period`、`nd_tariff_select_fee` 见 `domain/tariff/tariff.h:47-55`。它能支持 active 查找，但不能表达完整的 passive/active 四层日历。

嵌入方式：在 `domain/tariff` 增加 `nd_activity_calendar_t`，或扩展 `nd_tariff_table_t`；target 的 calendar class 负责 passive 写入和 activate 交换。现有 `tariff_lookup.c:16,21` 继续作为 active 查找入口。

### 3.4 IC 22 Single action schedule

10 个对象，属性为 executed_script、type、execution_time。现有 `domain/freeze/schedule.h:34,39,43` 只提供周期/月/结算到期判断，不是通用 scheduler。

target 新增 `nd_single_action_schedule_t`，到点后调用脚本表。脚本表再通过 `nd_script_execute` 调 `nd_cosem_port`。

### 3.5 IC 9 Script table

8 个对象，共 24 行。每个表有 `scripts` 属性和 `execute` 方法。

数据结构：

```c
typedef struct {
    uint16_t script_id;
    uint8_t service_id;      /* 1 SET, 2 ACTION */
    uint16_t class_id;
    nd_obis_t logical_name;
    uint8_t member_id;
    nd_axdr_value_t parameter;
} nd_action_spec_t;

typedef struct {
    uint16_t script_id;
    const nd_action_spec_t *actions;
    uint8_t action_count;
} nd_script_t;
```

现有代码没有通用脚本引擎。`targets/stategrid_meter/mapper_698/map_698_action` 是 698 专用动作表，不能直接复用。IDIS 需要 target `nd_idis_script.c`，执行时逐条调用 `nd_cosem_port.set/action`。拉闸和负荷管理脚本的远程 `execute` 必须拒绝。

## 4. Profile Generic 和日志

IC 7 共 224 行，22 个对象。所有 profile 共用同一个 target 数据结构：

```c
typedef struct {
    uint32_t capture_period;
    uint16_t profile_entries;
    uint16_t entries_in_use;
    uint8_t sort_method;
    nd_capture_object_t sort_object;
    const nd_capture_object_t *capture;
    uint8_t capture_count;
    nd_store_t *store;
    uint32_t base_offset;
    uint16_t head;
    uint16_t tail;
} nd_cosem_profile_t;
```

每个对象只是 `profile_entries`、`capture`、`base_offset` 和 status 不同。

| 对象组 | 容量 | 捕获内容 |
|---|---|---|
| Billing profile `0-0:98.1.0.255` | 13 | 电能、费率、需量、事件计数 |
| LP1 `1-0:99.1.0.255` | 960 | 电能、瞬时量 |
| LP2 `1-0:99.2.0.255` | 240 | 日值 |
| PQ profile `1-0:99.14.0.255` | 1152 | 12 个 PQ 捕获对象 |
| Standard/Fraud/Disconnector/M-Bus/PQ/Communication 日志 | 100 或 10 | 事件码、时间、事件参数 |
| M-Bus load profile | 240 | 子表值 |
| M-Bus control log | 10 | 拉闸记录 |
| Display profiles | 按对象 | 显示列表 |

读取链路：

```text
GET buffer
  -> nd_cosem_port.get
  -> nd_ic_profile_get
  -> target profile store
  -> 按 range/index 选择记录
  -> 逐 capture_object 调 nd_cosem_port.get 取当前值或解码记录
  -> A-XDR array
```

捕获链路：

```text
ACTION capture
  -> nd_ic_profile_action
  -> 遍历 capture_objects
  -> 每个 capture_object 调 nd_cosem_port.get
  -> 写 profile header + 值
  -> 更新 head/entries_in_use
  -> SPI flash
```

现有 `domain/freeze/schedule.h` 提供周期、月、结算到期判断，`domain/freeze/backfill.h` 提供掉电补冻结。`targets/stategrid_meter/app/freeze/legacy/gs_freeze.c` 和 `events/legacy/gs_record.c` 是 698 记录格式，不能作为 IDIS Profile Generic 的存储格式。

缺口：

1. IDIS profile 记录格式（status、timestamp、null-data 压缩）。
2. capture object 解析、校验和跨类读取。
3. selective access 的 range/index 编码。
4. profile status 的 8 位语义。
5. Profile v0 的 method 3/4。
6. 掉电恢复和 CRC。

## 5. 事件、告警、拉闸和功能控制

### 5.1 事件链

```text
板级/计量输入
  -> domain/events 检测器
  -> nd_event_transition_t
  -> target event engine
  -> 事件码映射
  -> 事件对象、事件计数器、事件日志
  -> 告警寄存器 -> 告警描述符 -> Alarm Monitor -> Push
```

现有检测器：

| 检测器 | 文件 |
|---|---|
| 掉电 | `domain/events/power_off.h:22` |
| 过流 | `domain/events/over_current.h:18` |
| 开盖 | `domain/events/cover_open.h:18` |
| 零线电流 | `domain/events/neutral_current.h:19` |
| 通用去抖 | `domain/events/generic.h:14` |

缺口：没有 IDIS 事件码映射、事件对象状态、事件计数器、告警位、告警过滤、告警描述符、Alarm Monitor 和事件日志。`obis_members.csv` 有 180 个事件码和 52 个告警位，映射表要按 `event_codes.csv` / `alarm_bits.csv` 建立。

### 5.2 Alarm Register / Filter / Descriptor / Monitor

| 对象 | 数据 | 现有 |
|---|---|---|
| Alarm Register 1/2 | `uint32_t alarm_bits[2]` | 无 |
| Alarm Filter 1/2 | `uint32_t filter_mask[2]` | 无 |
| Alarm Descriptor 1/2 | capture object 数组 | 无 |
| Alarm Monitor 1/2 | thresholds、monitored_value、actions；`nd_generic_event_state_t` 或过流状态 | `domain/events` 去抖原语 |

告警顺序：事件 -> Alarm Register 置位 -> Alarm Descriptor 复制 -> Monitor 触发 -> Push。HES SET Alarm Descriptor 清位后，下一次同事件才能再次触发。

### 5.3 Disconnect control IC 70

数据：

```c
typedef struct {
    bool output_state;
    uint8_t control_state;  /* connected / ready / disconnected */
    uint8_t control_mode;   /* remote / local / ... */
} nd_disconnect_state_t;
```

现有 `load_control_state_t` 有 command、relay_true、定时器和误动作状态，`domain/load_control/load_control.h:61,80` 提供命令和秒处理。`targets/stategrid_meter/app/relay_control_adapter.c:35` 把旧控制块接到 `load_control_state_t`，`:105` 处理反馈和 LED。

缺口：IC 70 的 output_state/control_state/control_mode 与 `ND_LOAD_REMOTE_*` 命令不是一一对应，需要 target 映射层；`remote_disconnect` / `remote_connect` 方法要落到 `load_control_set_command`。

### 5.4 Limiter IC 71

11 个属性：monitored_value、threshold_active/normal/emergency、持续时间、emergency profile、actions。现有 load control 只有 protection current/time 和 relay 命令，没有完整 limiter 状态。新增 target limiter 状态，动作复用继电器控制。

### 5.5 Function control IC 122

6 个属性和 1 个方法。`function_list` 包含 `LPCAP_1`、`LPCAP_2`、`LPCAP_M1..M4` 等。`set_function_status` 修改 profile 捕获门控。现有代码没有 function control 状态，新增 target 位图和 EEPROM 配置。

## 6. 关联、安全和升级

### 6.1 IC 15 Association LN

11 个属性、6 个方法：object_list、associated_partners_id、application_context_name、xDLMS_context_info、auth_mechanism、secret、association_status、security_setup_reference、user_list、current_user，以及 HLS 认证、改密、增删对象/用户。

现有 `application/adapters/dlms` 只是 staging，没有运行时关联。`components/protocol/dlms` 计划提供 `nd_dlms_assoc_t`，见 `docs/idis/idis-pack3-plan.md` 的 4.5 节。target 的 Association 类负责 object list、secret、user list 和 EEPROM。

### 6.2 IC 17 SAP assignment

SAP_assignment_list 和 `connect_logical_device`。target 新增 SAP 表，持久化 SAP 到逻辑设备映射；方法调用 `nd_dlms_assoc`。

### 6.3 IC 64 Security setup

Security policy、suite、client/server system title、certificates，以及 activate、key_transfer、key_agreement、证书方法。

现有 `infra/security/crypto`、`infra/security/esam/esam_status.h` 和 `targets/stategrid_meter/security/esam_pro.c` 提供加密和 ESAM 能力，但没有 DLMS 安全上下文。IDIS target 的 Security setup 类调用 `nd_dlms_security_ctx_t` 和 `nd_crypto_port_t`，密钥写 EEPROM/ESAM。

### 6.4 IC 18 Image transfer

7 个属性、4 个方法。现有 `targets/stategrid_meter/upgrade/upgrade.c` 和 `infra/boot/Updata` 提供 flash/升级基础，但不是 IDIS Image Transfer 对象。首期延期。

## 7. IP、G3 和 GPRS

### 7.1 共用

所有网络对象共用 `nd_ip_port_t`（`components/services/ip`）。target 网络适配器绑定 lwIP、G3 6LoWPAN 或 PPP。当前没有 IP 栈，也没有 Ethernet/G3/GPRS 硬件。

### 7.2 对象

| IC | 对象 | 数据 | 缺口 |
|---|---|---|---|
| 41 | TCP-UDP setup | port、IP_reference、MSS、连接数、timeout | 无 IP 栈 |
| 42 | IPv4 setup | IP、multicast、subnet、gateway、DHCP、DNS | 无 IPv4 |
| 48 | IPv6 setup | address_mode、unicast/multicast、gateway、DNS、traffic_class、neighbor | 无 IPv6/G3 |
| 43 | MAC address | MAC octet string | 无 MAC/PHY |
| 44 | PPP setup | LCP、IPCP、auth | 无 PPP |
| 45 | GPRS setup | APN、PIN、QoS | 无 modem |
| 47 | GSM diagnostic | operator、status、cell info | 无 modem |
| 27/28/29 | Modem、Auto answer、Auto connect | 串口/呼叫/连接配置 | 无 modem/IP |
| 90/91/92 | G3 counters/MAC/6LoWPAN | G3 配置和表 | 无 G3 |
| 100 | NTP | server、keys、synchronize | 可选 |

## 8. Push

IC 40 有 8 个对象：On Connectivity、Interval 1..3、On Alarm、On Power down、Consumer Information、On Installation。

数据：

```c
typedef struct {
    nd_capture_object_t push_object_list[...];
    nd_push_destination_t destination;
    nd_window_t communication_window[...];
    uint32_t randomisation_start_interval;
    uint8_t retries;
    uint32_t repetition_delay;
    nd_obis_t port_reference;
    uint8_t push_client_sap;
    nd_push_protection_t protection;
    uint8_t gateway_prefix[...];
} nd_push_setup_t;
```

`push` 方法链路：

```text
ACTION push
  -> nd_ic_push_action
  -> 遍历 push_object_list
  -> 每个对象调 nd_cosem_port.get 取值
  -> 组装 Data Notification APDU
  -> nd_dlms_security / nd_dlms_apdu
  -> nd_ip_port.send
```

现有代码没有 Push 引擎和 Data Notification。需要 target `nd_idis_push.c`，并复用 `nd_cosem_port` 和 `nd_ip_port`。

## 9. M-Bus

IC 72 有 4 个通道，88 行；IC 74 是 master port。每个通道有 14 个属性和 8 个方法：

- 属性：port_reference、capture_definition、capture_period、primary_address、identification_number、manufacturer_id、version、device_type、access_number、status、alarm、configuration、encryption_key_status。
- 方法：slave_install、slave_deinstall、capture、reset_alarm、synchronize_clock、data_send、set_encryption_key、transfer_key。

现有代码没有 M-Bus 组件和硬件，只有 UART board。计划新增 `components/protocol/mbus`（帧、链路、安全）和 target M-Bus client 类。M-Bus value（IC 4）、profile（IC 7）、disconnect（IC 70）、function control（IC 122）都复用对应通用类，只换数据源。

## 10. 产品、显示和本地口

| 对象组 | 数据 | 现有 |
|---|---|---|
| LDN `0-0:42.0.0.255` | 16 字节字符串 | 无 IDIS 产品配置 |
| Device ID `0-0:96.1.*` | 6 个字节串 | 无 IDIS 制造参数 |
| Consumer message `0-0:96.13.*` | 文本/代码 | 无显示模型 |
| Display profile `0-0:21.0.*` | 显示列表/profile | `domain/display` 只有背光 |
| IEC local port `0-0:20.0.0.255` | 模式、波特率、密码 | UART 驱动 |
| IEC HDLC setup `0-0:22.0.0.255` | 窗口、超时、地址 | 无 HDLC 链路 |

## 11. 跨 domain 的复合链

| 链路 | 起点 | 经过的 domain/组件 | 终点 |
|---|---|---|---|
| 结算捕获 | 结算调度 | `domain/freeze` -> `domain/metering` -> `domain/tariff` -> `domain/events` | Billing profile |
| LP1/LP2 | 周期调度 | `domain/metering` + 测量 -> profile store | Load profile |
| PQ profile | PQ 检测器 | `domain/events` -> profile store | PQ profile |
| 事件日志 | 事件检测 | `domain/events` -> event code -> profile store | Event log |
| 告警 Push | 事件/告警 | `domain/events` -> alarm register -> monitor -> push engine -> `nd_cosem_port` -> `nd_ip_port` | HES |
| 脚本执行 | 调度/日历/远程 | scheduler/calendar -> script table -> `nd_cosem_port` -> class -> domain | 目标对象 |
| 拉闸 | 脚本/远程 | script/IC70 -> `domain/load_control` -> relay adapter | 继电器 |
| 关联与安全 | AARQ | `nd_dlms_assoc` -> security setup -> `nd_crypto_port`/ESAM | 关联 |
| M-Bus 抄读 | M-Bus 调度 | M-Bus client -> `nd_mbus_link_t` -> value/profile/control | 子表 |
| 固件升级 | Image transfer | target image state -> flash -> signature -> bootloader | 升级 |

## 12. 跟现有代码的嵌入方式

### 12.1 现有 domain 直接复用

| domain | 现有数据/API | IDIS 用法 |
|---|---|---|
| `domain/metering` | `nd_energy_book_t`、`metering_read`/`metering_read_combined`/`metering_clear` | 电能、组合电能、reset |
| `domain/metering/demand` | `nd_demand_t`、`nd_demand_on_second/on_minute/value` | 需量、最大需量，需扩展 snapshot |
| `domain/tariff` | `nd_tariff_table_t`、`nd_tariff_select_*` | active 日历、费率、special days 基础 |
| `domain/events` | 去抖/过流/掉电/开盖/零线检测器 | 事件检测原语 |
| `domain/freeze` | `nd_freeze_*_due`、backfill、sequence | 周期/月/结算触发 |
| `domain/load_control` | `load_control_state_t`、`load_control_second` | 拉闸/负荷控制 |
| `domain/common/calendar` | 日期/时间校验和转换 | Clock、local time |
| `domain/common/store.h` | `nd_store_t` | profile/参数持久化 |
| `domain/common/parameter_store.h` | `nd_parameter_store_t` | EEPROM 参数记录 |

### 12.2 需要新增的 domain API

| 缺口 | 建议 API | 原因 |
|---|---|---|
| 瞬时量 | `nd_measurement_read(quantity, phase, *value, *scaler, *unit)` | 目前只有 `mbase_control_block_t` 字段 |
| 三相 | `nd_measurement_read_phase(phase, ...)` 或 per-phase 数组 | 105 需要 L1/L2/L3 |
| 需量快照 | `nd_demand_snapshot_t`、`nd_demand_reset` | IC5/IC4 需要 last/status/time/period |
| 完整日历 | `nd_activity_calendar_t`、passive/activate | IC20 四层日历 |
| 特殊日 | `nd_special_days_t` | IC11 day_id/30 项 |
| 事件码 | `nd_event_code_map_t`、`nd_event_counter_t` | IDIS 事件对象/计数器/日志 |
| 告警 | `nd_alarm_state_t` | 寄存器/过滤/描述符/Monitor |
| 限流 | `nd_limiter_state_t` | IC71 |

### 12.3 需要新增的 target 状态

| 状态 | 所有者 | 持久化 |
|---|---|---|
| `metering_state_t` | IDIS target composition root | EEPROM 电能区 |
| profile ring buffer | `targets/idis_ip_meter/cosem` | SPI flash |
| alarm registers/filters/descriptors | target alarm engine | EEPROM |
| event counters | target event engine | EEPROM |
| script tables/schedulers | target script engine | EEPROM |
| push setup | target push engine | EEPROM |
| network config | target net adapters | EEPROM |
| M-Bus client/value/profile | target M-Bus | EEPROM/SPI |
| security counters/keys | target security + ESAM | EEPROM/ESAM |
| product config (LDN/Device ID/System Title) | target product config | EEPROM |
| function control flags | target function control | EEPROM |

### 12.4 不要直接复用

1. `kernel/legacy_control_block.h` 的 `mbase_control_block_t`。它把计量、费率、事件、显示、继电器混在一起，IDIS target 不能把它作为类处理器状态。
2. `targets/stategrid_meter/app/freeze/legacy/gs_freeze.c` 和 `events/legacy/gs_record.c` 的记录格式。它们是 698 格式，不是 IDIS Profile Generic。
3. `application/adapters/dl698` 的对象映射。它是 698 OAD 映射，不是 COSEM port。
4. `mapper_698` 的动作表。脚本引擎要按 `nd_action_spec_t` 重建。

### 12.5 文件落点

```text
targets/idis_ip_meter/
  cosem/
    nd_cosem_classes.h
    nd_cosem_port.c
    classes/
      nd_ic_data.c
      nd_ic_register.c
      nd_ic_extended_register.c
      nd_ic_demand_register.c
      nd_ic_profile_generic.c
      nd_ic_clock.c
      nd_ic_script_table.c
      nd_ic_special_days.c
      nd_ic_activity_calendar.c
      nd_ic_single_action.c
      nd_ic_register_monitor.c
      nd_ic_association.c
      nd_ic_sap.c
      nd_ic_security_setup.c
      nd_ic_image.c
      nd_ic_local_port.c
      nd_ic_hdlc_setup.c
      nd_ic_modem.c
      nd_ic_auto_answer.c
      nd_ic_auto_connect.c
      nd_ic_tcp_udp.c
      nd_ic_ipv4.c
      nd_ic_ipv6.c
      nd_ic_mac.c
      nd_ic_ppp.c
      nd_ic_gprs.c
      nd_ic_gsm.c
      nd_ic_g3_counters.c
      nd_ic_g3_mac.c
      nd_ic_g3_adp.c
      nd_ic_ntp.c
      nd_ic_push.c
      nd_ic_disconnect.c
      nd_ic_limiter.c
      nd_ic_mbus_port.c
      nd_ic_mbus_client.c
      nd_ic_function_control.c
    nd_idis_alarm.c
    nd_idis_push.c
    nd_idis_function.c
    nd_idis_system.c
    nd_cosem_profile_store.c
    nd_cosem_log.c
  mapper_idis/
    nd_idis_ids.h
  common/
    idis_state.c
    idis_persistence.c
  adapters/
    metering_adapter.c
    measurement_adapter.c
    tariff_adapter.c
    relay_adapter.c
    clock_adapter.c
    net_ethernet.c
    net_g3.c
    net_gprs.c
    mbus_adapter.c
```

### 12.6 现有组件扩展和开闭原则

逐 domain 的现有契约、扩展点、建议接口和 OCP 分类见 `docs/idis/domain_extension_points.md`。本节给总规则。

现有 `domain/*` 和 `components/*` 已经被 698/645 产品使用。IDIS 不能为了自己的对象模型改动这些组件的默认行为、结构体大小、持久化布局或协议默认值。扩展顺序固定为：

1. **target adapter + 消费者定义的 port**。IDIS target 需要什么能力，就在 target（或新 domain 模块）声明 port，用 adapter 包住现有组件。现有组件不改。
2. **新模块/新聚合**。如果 IDIS 的状态生命周期和现有聚合不同，新建模块，不往旧结构体里塞字段。
3. **加法式查询 API**。如果能力对所有产品都成立、只是缺一个只读视图，给现有 domain 增加新的查询函数和新的 snapshot 结构；旧函数、旧结构、旧默认值不动。
4. **修改共享组件**。只用于修 bug、修安全、或所有产品都需要的通用能力；必须跑全部产品的契约测试。

决策表：

| 需求 | 推荐扩展方式 | 反例 |
|---|---|---|
| 缺一个派生值或只读视图 | 现有 domain 增加 additive query + snapshot | 给 `nd_demand_t` 加 IDIS 专用字段 |
| IDIS 状态生命周期不同 | 新 aggregate/module 或 target state | 在 `load_control_state_t` 里加 IC70 枚举 |
| 板级/存储/加密差异 | target adapter 包 `infra`，需要替换时升 port | 在 domain 里 `#ifdef` 产品 |
| 协议/记录格式不同 | 新组件或新 protocol adapter | 改 698 记录格式迁就 IDIS |
| 产品对象映射 | `targets/idis_ip_meter/mapper_idis/` | 把 OBIS 常量放进共享组件 |
| 横切能力 | decorator/adapter 包住 port | 修改每个组件加日志/安全分支 |

具体到本项目的建议：

- `domain/metering`：增加 `nd_demand_snapshot_t` 和 `nd_demand_reset` 作为新 API，不改 `nd_demand_t` 的布局；所有产品按需调用。
- 瞬时量：新建 `domain/metering/measurement` 模块和值对象，不把 IDIS 字段加进 `mbase_control_block_t`。
- `domain/tariff`：保留 `nd_tariff_table_t` 给现有产品；IDIS 的 passive/active 四层日历放新 `nd_activity_calendar_t` 或 target state，再用 adapter 喂现有 active 查找。
- `domain/events`：保持通用检测器；IDIS 事件码、告警位、事件对象映射放 target 的 event engine。
- `domain/load_control`：保持现有状态机；IC70 的 output/control state 在 target 做映射。
- `domain/freeze`：复用 `nd_freeze_*_due`、backfill、sequence；IDIS profile 记录格式放 target，不改 698 记录。
- `infra/security`：用 `nd_crypto_port_t` 包住，不改 ESAM 产品代码。
- 新组件 `protocol.dlms`、`protocol.mbus`、`services.ip`：从第一天就按通用契约设计，不出现 IDIS OBIS 或 IDIS 类。

直接调 `infra` 的边界：

- target 类处理器可以直接调 `infra` 的 board、EEPROM、SPI flash、ESAM、RN8209 等产品绑定设施。
- 如果这个类要被多个 target 复用，或需要 host 测试，就在 target 加一层 adapter/port，不要让类处理器直接 include 具体 board 头。
- `components/`、`domain/`、`application/` 仍然不能 include `infra` 或 `targets`。

判断是否该改共享组件，只问三个问题：

1. 这个能力是不是所有产品都成立，而不是 IDIS 特有？
2. 改动是否保持旧函数、旧结构、旧默认值、旧持久化布局不变？
3. 全部产品的契约测试是否能跑通？

三个都是“是”才改共享组件；否则用 adapter、新模块或 target state。

## 13. 对象级索引和逐成员矩阵

`docs/idis/obis_logic_chains_objects.md` 给出 362 个对象的对象级索引，字段是：

- OBIS、IC、对象名；
- 属性数/方法数；
- 链路模板；
- 现有 domain 复用状态；
- 数据/状态所有者；
- 主要缺口。

`docs/idis/obis_logic_chains.csv` 给出 1979 行逐成员矩阵，字段是：

CSV 由 `tools/build_obis_logic_chains.py` 从 `obis_members.csv` 和链路规则生成，不手工编辑。

| 列 | 含义 |
|---|---|
| `obis` / `ic` / `version` / `object` | 对象身份 |
| `domain` / `phase` | 归属上下文和实施阶段 |
| `kind` / `id` / `member` / `cosem_type` | 属性或方法及其 COSEM 类型 |
| `chain_id` | 链路模板编号 |
| `support` | domain 可复用 / 部分可复用 / 无现有实现 / 被冲突阻塞 |
| `state_owner` | 数据或状态的所有者 |
| `data_structure` | 具体 C 数据结构或状态 |
| `read_chain` | GET 链路 |
| `write_chain` | SET 链路 |
| `action_chain` | ACTION 链路 |
| `domain_deps` | 跨哪些 domain/组件 |
| `existing_code` | 现有代码锚点 |
| `embedding` | 嵌入方式 |
| `persistence` | 持久化介质 |
| `gap` | 缺口 |

示例：

| OBIS | 成员 | chain_id | data_structure | read_chain |
|---|---|---|---|---|
| `1-0:1.8.0.255` | value | ENERGY | `nd_energy_book_t.forward.slots[13]` | `nd_cosem_port.get -> nd_ic_register_get -> metering_read -> A-XDR` |
| `1-0:1.4.0.255` | current_average_value | DEMAND | `nd_demand_t.value` | `nd_demand_value -> A-XDR` |
| `0-0:98.1.0.255` | buffer | BILLING_PROFILE | `nd_cosem_profile_t` ring | `nd_ic_profile_get -> profile store -> array` |
| `0-1:24.1.0.255` | primary_address | MBUS_CLIENT | `nd_mbus_client_t.primary_address` | `nd_ic_mbus_client_get -> uint8_t` |
| `0-0:96.3.10.255` | remote_disconnect | DISCONNECT | `load_control_state_t.command` | `nd_ic_disconnect_action -> load_control_set_command` |

## 14. 缺口和优先级

### P0：不完成就无法跑通 IDIS 基本链路

1. `nd_cosem_port_t` 和 `nd_cosem_port.c` 的 class_id 分派。
2. Clock port、timezone/DST。
3. `nd_measurement` domain API 和 105 三相数据。
4. Demand snapshot、reset、last/max 状态。
5. Profile Generic 存储、capture dispatcher、selective access。
6. 事件码/告警位映射、Alarm Register/Descriptor/Monitor。
7. DLMS association/security 最小路径。

### P1：首期功能完整

1. 完整 Activity Calendar、Special Days、Register Activation。
2. 脚本引擎和调度器。
3. Push setup 和 Data Notification。
4. Ethernet/G3/GPRS 的 `nd_ip_port_t` 绑定。
5. 事件计数器、事件日志、Billing/LP/PQ profile。

### P2：扩展和可选

1. M-Bus wired/wireless。
2. Display profile、Consumer Message。
3. NTP。
4. Image Transfer。
5. 证书和完整安全套件。

### 阻塞项

1. `1-0:31/51/71.4.0.255` 的 IC21/IC5 冲突，45 行被标记为 blocked。
2. MDI reset 脚本 1 的动作列表缺失。
3. Image activation 脚本 1 的动作列表缺失。
4. M-Bus profile control 脚本 `0-b:10.0.110.255` 的内容缺失。

## 15. 对计划的修订点

1. 阶段 2 的类处理器必须按本文的类级链路实现，不能引入对象表。
2. 阶段 5 的 Profile Generic 必须先定 `nd_cosem_profile_t` 记录格式，再写类。
3. 阶段 6a 要先补 `nd_measurement` 和 demand snapshot，否则 IC3/IC4/IC5 只能返回 legacy 控制块字段。
4. 阶段 6b 要先建事件码/告警位映射，再写 Alarm Register/Descriptor/Monitor。
5. 阶段 7 的网络对象只做配置和 `nd_ip_port_t` 适配，不把 IP 栈放进 COSEM 类。
6. 阶段 9 的 M-Bus 类复用通用 IC4/IC7/IC70/IC122，只新增 IC72/IC74 和 M-Bus 链路。
