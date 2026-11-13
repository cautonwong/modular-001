# IDIS P3 domain 准备

状态：2026-11-11。本文回答一个问题：1979 条 OBIS 成员背后的属性和方法，由哪个 domain 状态和契约支撑。

## 1. 结论

domain 是语义来源。target 的 COSEM 类只做三件事：按 OBIS 选对象、调用 domain/port、把结果编码成 A-XDR。DLMS 只负责线格式。只做 DLMS 接口，属性和方法没有状态可读、没有逻辑可执行。

按 `obis_logic_chains.csv` 统计，明细见 `domain_coverage.csv` 和 `domain_coverage.md`：

| domain | 成员 | 对象 | 现有支撑 | 结论 |
|---|---:|---:|---|---|
| m-bus | 475 | 77 | new/partial | 没有 domain 模型，新建有界上下文 |
| metering | 228 | 57 | reuse | 账本可用，缺四象限、分相、结算快照 |
| metering.demand+freeze | 180 | 30 | partial | 需量有 snapshot，缺历史、状态、capture |
| events | 156 | 56 | partial/new | 有检测器，缺事件记录、日志、计数器 |
| network | 128 | 14 | new | 协议/平台，不是 domain |
| metering.measurement | 122 | 26 | partial | 没有 domain 值对象和换算契约 |
| protocol.push | 115 | 13 | new | target/协议，不是 domain |
| metering.demand | 113 | 13 | partial | 有 snapshot，缺 last/status/capture_time |
| events/freeze | 88 | 12 | new/partial | 事件日志和 profile 记录未定 |
| tariff | 55 | 11 | new/partial/reuse | 有表，缺 Activity Calendar 动作和激活 |
| metering+load_control | 45 | 3 | blocked | C1 冲突未决 |
| load_control | 39 | 7 | new/partial | 有 legacy 命令，缺语义拉闸状态 |
| protocol.link | 36 | 4 | new | 协议，不是 domain |
| upgrade | 30 | 9 | new | target/协议，不是 domain |
| security | 25 | 4 | new | target/安全，不是 domain |
| display | 24 | 2 | new | 新显示模型 |
| association | 20 | 2 | new | 协议，不是 domain |
| metering+freeze | 20 | 2 | partial | 电能 capture |
| common.clock | 17 | 4 | partial | 有 datetime，缺 hundredths/deviation/status |
| freeze | 14 | 2 | partial | 有调度，缺 capture 值契约 |
| product | 14 | 7 | new | target 产品配置 |
| protocol.function | 11 | 3 | new/partial | target 功能位图 |
| common.clock+services.time | 10 | 1 | new | NTP，平台 |
| events+freeze | 10 | 1 | new | PQ 事件日志 |
| display/protocol | 4 | 2 | new | Consumer Message |

只有 `metering` 的 228 条和 `tariff` 的 2 条是纯复用。其余 1749 条需要 domain 补契约、target 补适配或协议实现。domain 准备不能省。

## 2. 分层责任

| 层 | 责任 |
|---|---|
| domain | 电能、需量、测量值、费率日历、事件、冻结、拉闸、时钟的语义和状态 |
| target COSEM | OBIS 到 domain 调用的映射，A-XDR 编解码 |
| components/protocol | APDU、A-XDR、关联、安全、链路，不含 OBIS |
| target adapter | 硬件、ESAM、网络、M-Bus、持久化 |

规则：

1. domain 不出现 OBIS、class_id、attribute_id、A-XDR。
2. target 类不自己算电能、需量、费率、事件，只调用 domain。
3. 一个属性如果需要跨多个 domain，target 做组合，domain 不互相 include。
4. domain 新增只做加法，不改旧结构、旧默认值、旧持久化布局。

状态模型和转换见 `domain-state-models.md`，逐对象嵌入见 `obis_domain_embedding.csv`，跨 domain 链见 `domain_logic_chains.md`。

## 3. 各 domain 的缺口

### 3.1 电能计量

已落地：`nd_energy_set_t` 及 `nd_energy_set_init/add_pulses/read/read_raw`，支持 active import/export、Q1 到 Q4、apparent；派生组合由 target 负责。

现有：

- `nd_energy_book_t`：forward/reverse、13 个费率、combined、month。
- `nd_energy_read`、`nd_energy_read_combined`、`nd_energy_add_pulses`。

缺口：

1. IDIS 的四象限 Q1 到 Q4、net、export/import 组合。
2. 105 的三相总电能和分相测量；IDIS 没有分相电能寄存器。
3. 结算快照：上一结算值、结算时间、结算周期。
4. 分辨率 0.01/0.0001 kWh 之外的 IDIS 单位。

建议契约：`domain/metering/energy_set.h`。

```c
typedef struct {
    nd_energy_channel_t active_import;
    nd_energy_channel_t active_export;
    nd_energy_channel_t reactive_q1;
    nd_energy_channel_t reactive_q2;
    nd_energy_channel_t reactive_q3;
    nd_energy_channel_t reactive_q4;
    nd_energy_channel_t apparent_import;
    nd_energy_channel_t apparent_export;
    uint32_t meter_const;
} nd_energy_set_t;
```

存储 Q1 到 Q4，`+R`/`-R`、active combined/净值由 domain 计算，不重复持久化。105 没有分相电能寄存器，分相数据只用于瞬时量。

### 3.2 瞬时量测量

现有：没有 domain API，只有 target `nd_measurement_port_t`。

缺口：

1. 值对象在 target，不在 domain，语义归属错误。
2. 缺无功、视在、总功率、分相。
3. 缺换算、校准、状态位、越限。
4. 105 的三相数据形状。

建议契约：

- `domain/metering/measurement.h`：`nd_measurement_value_t`；`nd_measure_quantity_t` 属于 target 测量端口。
- target `nd_measurement_port_t` 只负责从 RN8209/三相前端填值。
- 换算和单位选择放 domain。

### 3.3 需量

已落地：`nd_demand_history_t` 及 `nd_demand_history_init/capture/reset`，保存 last value、last fee、capture time、period start、status；period_start 可由 domain 自动计算。

现有：`nd_demand_snapshot_t` 只有 current/fee/period/periods。

缺口：

1. last demand、last fee、status、capture_time、period_start。
2. reset/next_period 的返回状态。
3. 多路需量、分相需量、需量 profile 的 capture。
4. 需量历史。

建议契约：

- 不改 `nd_demand_snapshot_t`。
- 新增 `domain/metering/demand_history.h` 的 `nd_demand_history_t`。
- target 维护历史和持久化。
- 明确 IC5 的 last/status/capture_time 来源。

### 3.4 费率与日历

现有：`nd_tariff_table_t` 支持 season/day table/period/holiday。

缺口：

1. Activity Calendar 的 action：new/delete/activate。
2. activation_time、calendar name、season profile、week profile、day profile 的持久化。
3. Special Days 表和激活。
4. 当前费率、下一费率切换、费率切换事件。

建议契约：

- 新增 `domain/tariff/activity_calendar.h` 的 `nd_activity_calendar_t`，保存 active/passive 原始条目和激活时间。
- `nd_tariff_table_t` 作为运行时展开结果，不直接持久化 IDIS 结构。
- domain 提供 `nd_calendar_activate` 和 `nd_calendar_select`。

### 3.5 事件

现有：`domain/events` 有 cover_open、over_current、neutral_current、power_off、duration、generic 检测器。

缺口：

1. 没有统一事件记录：事件码、时间、来源、持续时间、值、状态。
2. 没有事件日志、事件计数器、最近事件。
3. IDIS 事件码和告警位映射在 target，domain 只应产生语义事件。

已落地契约：`domain/events/event_record.h`。

```c
typedef struct {
    nd_event_kind_t kind; /* domain event kind, not IDIS code */
    nd_datetime_t time;
    uint8_t source;
    uint8_t severity;
    uint32_t duration_seconds;
    int32_t value;
} nd_event_record_t;
```

target 把 `kind` 映射到 IDIS event code 和 alarm bit。domain 不 include IDIS 表。

### 3.6 冻结与 profile

现有：`nd_freeze_period_due`、`nd_freeze_bill_due`、`nd_freeze_instant_*`。

缺口：

1. 只有调度，没有 capture 值契约。
2. 没有 capture 对象列表的值快照。
3. 没有 capture_time、capture_period、sort method、entries 的语义。
4. 没有事件触发冻结和 PQ capture。

已落地契约：`domain/freeze/capture.h`。

- `nd_capture_value_t`：类型、状态、值联合。
- `nd_capture_snapshot_t`：capture_time + 值数组。
- target profile store 只负责记录格式和持久化，不负责取值。
- 取值由 target 按 capture_objects 调 domain/port。

### 3.7 负荷控制与拉闸

现有：`load_control_state_t`、命令、定时器、反馈；legacy 语义。

缺口：

1. 没有 IDIS 的 disconnect state：mode、threshold、delay、relay state、reason、restore。
2. 没有外部控制、远程连接/断开、预付费拉闸的语义。
3. C1 熔丝监督 IC21/IC5 冲突未决。

建议契约：

- 新增 `nd_disconnect_state_t`，不复用 legacy command 位。
- target 把 IC70/IC71 映射到 domain 状态。
- C1 关闭前不做熔丝监督。

### 3.8 时钟

现有：`nd_datetime_t`、BCD 转换、日期校验、星期。

缺口：

1. hundredths、deviation、status。
2. 时区、DST、本地时间与 UTC。
3. 时钟设置权限、时钟同步事件。

建议契约：

- `nd_datetime_t` 不加字段，避免破坏旧结构。
- 新增 `nd_clock_value_t` 带 hundredths/deviation/status。
- 时区/DST 归属 target clock port 或新 domain 模块，先决策。

### 3.9 M-Bus

现有：没有 domain 模型。只有 target/component 的传输计划。

缺口：

1. M-Bus 设备、通道、地址、密钥、capture 对象。
2. M-Bus 事件和设备状态。
3. 有线/无线差异。

建议：M-Bus 是独立有界上下文，不塞进 metering。wire 放 `components/protocol/mbus`，设备/profile 放 target，domain 只保留通用事件/值对象。

### 3.10 非 domain 标签

以下不是 domain 缺口，不应硬塞：

- network、protocol.link、association：协议/平台。
- protocol.push、protocol.function：target/协议。
- security：target 安全适配器 + DLMS 组件。
- product：target 配置。
- display：新显示模型，可独立 domain。
- upgrade：target/协议。

## 4. domain 准备顺序

### P1 值契约

1. 已完成：`domain/metering/measurement.h` 测量值类型。
2. 已完成：`domain/events/event_record.h` 事件记录。
3. 已完成：`domain/metering/energy_set.h` 四象限和 apparent 值。
4. 待做：`domain/freeze/capture.h` capture 值和快照。

每个只加类型和只读契约，不加业务逻辑，不加 OBIS。

### P2 状态模型

1. 已完成：`domain/tariff/activity_calendar.h` 类型；active/passive 激活逻辑待评审。
2. 已完成：`domain/metering/demand_history.h` last/status/capture_time。
3. 已完成：`domain/load_control/disconnect.h` 拉闸状态。
4. 已完成：`domain/common/clock_value.h` 时间偏差和状态。

每个状态模型先写状态表和转换图，再写头文件。P2 的类型和主要转换函数已落地；持久化仍待实现。

### P3 映射

1. 每个 OBIS 成员标 domain 调用或 target/协议归属。
2. 目标类只做 OBIS 到 domain 的 `switch`。
3. 已生成 `domain_coverage.csv` 按 domain 聚合，`domain_member_coverage.csv` 逐成员 owner。

### P4 可行性

1. fake measurement -> register 属性 2/3。
2. fake event -> event record -> alarm bit。
3. fake capture -> profile record。
4. fake calendar -> tariff period。
5. fake disconnect -> IC70/71。

## 5. 验收

1. 1979 条成员每条有 domain 或非 domain 的明确 owner，见 `domain_member_coverage.csv`。
2. domain 头文件不出现 OBIS、class_id、A-XDR，由 `tools/check_domain_contracts.py` 检查。
3. P1 头文件能单独编译，有 host 测试。
4. 105 的测量和电能形状有结构体或明确 blocked。
5. C1、Q1 到 Q9 没关闭的，标 blocked，不假装完成。

## 6. 现在先做

1. 已完成：`nd_measurement_value_t` 移到 `domain/metering/measurement.h`，target 只保留 port。
2. 已完成：`domain/events/event_record.h` 和 host 测试。
3. 已完成：`domain/tariff/activity_calendar.h`、`domain/metering/energy_set.h`、`domain/metering/demand_history.h`。
4. 已完成：`tools/build_domain_coverage.py` 生成 `domain_coverage.csv`。
5. 已完成：`domain/freeze/capture.h` 的 capture 值和快照。

这些步骤已经包含主要状态转换函数和 profile domain capture 适配；持久化和部分 OBIS 映射仍待完成。
