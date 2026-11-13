# IDIS P3 domain 状态模型

状态：2026-11-11。本文定义 domain 需要维护的状态和转换，不实现完整业务。

## 1. Activity Calendar

IDIS 用 class 20。Blue Book 区分 active/passive 两组属性。

| 组 | 内容 |
|---|---|
| active | calendar_name、season_profile、week_profile_table、day_profile_table |
| passive | 同名字段，等待激活 |
| 激活 | `activate_passive_calendar_time` + `activate_passive_calendar` 方法 |

状态：

```c
/* domain/tariff/activity_calendar.h */
typedef struct {
    uint8_t len;
    uint8_t data[ND_CALENDAR_NAME_MAX]; /* 8, per object model */
} nd_calendar_name_t;

typedef struct {
    uint16_t year;
    uint8_t month, day, hour, minute, second;
    uint8_t wildcard_mask; /* ND_CALENDAR_WILD_* */
} nd_calendar_datetime_t;

typedef struct {
    nd_calendar_name_t name;
    nd_calendar_datetime_t start;
    nd_calendar_name_t week;
} nd_calendar_season_t;

typedef struct {
    nd_calendar_name_t name;
    uint8_t day_ids[7]; /* Monday..Sunday */
} nd_calendar_week_t;

typedef struct {
    nd_time_of_day_t start;
    uint8_t script_ln[6];
    uint16_t script_selector;
} nd_calendar_action_t;

typedef struct {
    uint8_t day_id;
    uint8_t action_count;
    const nd_calendar_action_t *actions;
} nd_calendar_day_t;

typedef struct {
    nd_calendar_name_t name;
    uint8_t season_count, week_count, day_count;
    const nd_calendar_season_t *seasons;
    const nd_calendar_week_t *weeks;
    const nd_calendar_day_t *days;
} nd_calendar_bank_t;

typedef struct {
    nd_calendar_bank_t active;
    nd_calendar_bank_t passive;
    nd_calendar_datetime_t activate_time;
    uint8_t has_passive;
} nd_activity_calendar_t;
```

数组由 target 提供存储，domain 不分配。容量由对象模型和 RAM 预算决定，不在头文件里写死。


转换：

1. 设置 passive 不改变当前执行。
2. `activate_time` 到点或收到方法，整组 passive 复制到 active。
3. 选择顺序：日期 -> season -> weekday -> day_id -> start_time -> script。
4. 跨季、跨日、夏令时由 clock 提供本地时间。
5. 激活必须原子：先写新 active 的持久化副本，再切指针/标志。

## 2. Demand 历史

现有 `nd_demand_snapshot_t` 只有 current。IDIS 还需要 last/status/capture_time/period_start。target 保留 4 个 IC5 demand register 实例。契约在 `domain/metering/demand_history.h`。`nd_demand_history_capture()` 在需量周期结束时复制 current 到 last，并记录 capture_time、period_start、status；period_start 传 NULL 时由 domain 用 capture_time - period_seconds 计算。

```c
typedef struct {
    uint32_t last_value;
    uint32_t last_fee_value;
    nd_datetime_t last_capture_time;
    nd_datetime_t period_start;
    uint8_t status;
} nd_demand_history_t;
```

转换：

1. 周期结束：`last = current`，`last_capture_time = now`，`period_start = now`，current 清零。
2. `reset`：current 清零，last 不变，记录 reset 时间。
3. `next_period`：立即结束当前周期，按 1 处理。
4. 掉电恢复：last 和 period_start 必须持久化；current 可按配置重建或清零。`nd_ic_demand_save/load` 持久化 4 个 IC5 实例。

## 3. Disconnect Control

契约在 `domain/load_control/disconnect.h`。Blue Book class 70 只有三个状态：

| 值 | 状态 | output_state |
|---|---|---|
| 0 | Disconnected | FALSE |
| 1 | Connected | TRUE |
| 2 | Ready_for_reconnection | FALSE |

触发：

| 触发 | 来源 |
|---|---|
| remote_disconnect | 远程 |
| remote_reconnect | 远程 |
| manual_disconnect | 按钮 |
| manual_reconnect | 按钮 |
| local_disconnect | limiter/prepayment |
| local_reconnect | limiter/prepayment |

`control_mode` 0 到 6 决定哪些触发允许。完整矩阵以 Blue Book 表 25 为准，已按表实现 `nd_disconnect_request`。

状态：

```c
typedef struct {
    uint8_t control_state; /* 0/1/2 */
    uint8_t output_state;  /* physical relay feedback */
    uint8_t control_mode;  /* 0..6 */
    uint8_t last_trigger;
    nd_datetime_t last_change;
} nd_disconnect_snapshot_t;
```

Domain 只维护状态和允许性；继电器动作由 target `relay_control_port` 执行。C1 熔丝监督冲突未决，不把 IC21/IC5 逻辑塞进这个状态。

## 4. Clock 值

契约在 `domain/common/clock_value.h`。现有 `nd_datetime_t` 没有 hundredths/deviation/status。

```c
typedef struct {
    nd_datetime_t time;
    uint8_t day_of_week;
    uint8_t hundredths;
    int16_t deviation; /* minutes from UTC */
    uint8_t status;    /* invalid, doubtful, DST, etc. */
} nd_clock_value_t;
```

待定：

1. 时区/DST 归 domain 还是 target clock port。
2. deviation 的符号和范围。
3. 时钟设置权限和时钟同步事件由谁产生。

## 4.1 PQ 检测
`domain/events/pq.h` 按秒输入三相电压和频率，输出暂降、暂升、频率低/高、电压不平衡事件。阈值和 debounce 在 `nd_pq_config_t`，事件记录写 `nd_event_record_t`，target 再映射到 IDIS event code。

## 5. Event Log

```c
#define ND_EVENT_LOG_CAPACITY 100

typedef struct {
    nd_event_record_t records[ND_EVENT_LOG_CAPACITY];
    uint16_t head;
    uint16_t count;
    uint32_t total_counter;
} nd_event_log_t;
```

规则：

1. 只有任务上下文写日志，ISR 投递事件。
2. 日志满时覆盖最旧记录，total_counter 不回绕。
3. 事件码和告警位由 target 映射，domain 只存 kind/time/source/severity。
4. 掉电恢复由 target 持久化，domain 不直接写 flash。`nd_idis_event_desc.c` 由 `event_codes.csv` 生成，按 Standard/Fraud/M-Bus/Communication/PQ/Disconnector 日志归类 kind/source/severity。`nd_idis_event_save/load` 已持久化 ring、event code、counters、profile_status。

容量按日志类型不同，Billing/Event/Communication 各自配置，不能共用一个常量。

## 5.1 Activity Calendar 转换
已落地 `activity_calendar.c`：季节按 start 最晚且不晚于当前时间选择；week 按 weekday 取 day_id；special day 优先于 week；day action 取 start 最晚且不晚于当前时间；`set_passive`/`activate`/`activation_due` 完成 active/passive 切换。

## 5.2 Disconnect 转换
已落地 `disconnect.c`。`control_mode` 0..6 按 Blue Book 表 25 过滤触发；remote_disconnect 从 Connected/Ready 进 Disconnected，manual/local disconnect 从 Connected 进 Ready，remote reconnect 在 mode 2/4 直接进 Connected，其余 mode 进 Ready，manual/local reconnect 从 Ready 进 Connected。`nd_disconnect_set_output` 只更新物理反馈，不改控制状态。

## 6. Profile capture

契约在 `domain/freeze/capture.h`。

- `nd_capture_value_t` 是标签联合：signed、unsigned、clock、scaler_unit、octets、structure、array。
- `nd_capture_snapshot_t` 带 capture_time、status、count 和按 capture 对象顺序排列的 values。
- target `nd_idis_capture.c` 把 port 的 A-XDR 值解析成 `nd_capture_value_t`，profile 填 `nd_capture_snapshot_t` 后再序列化；profile store 只存字节。
- capture 顺序必须与 profile 的 capture_objects 顺序一致，不能按 OBIS 排序。

## 7. 这些状态支撑的 OBIS

| 状态 | 主要 OBIS/IC |
|---|---|
| Activity Calendar | IC20、IC11 的费率切换 |
| Demand history | IC5、IC4 需量属性 |
| Disconnect | IC70、IC71 |
| Clock value | IC8、IC1 时间属性 |
| Event log | IC1 事件计数器、IC7 Profile |
| Measurement | IC3、IC4、IC3 的瞬时量 |
| Energy value | IC3 电能寄存器 |

## 8. 待确认

1. Activity Calendar 的容量和脚本选择器范围。
2. Disconnect control_mode 完整矩阵和本地触发优先级。
3. Demand 掉电后 current 重建策略。
4. Clock 时区/DST 归属。
5. Event log 每类容量和持久化分区。
