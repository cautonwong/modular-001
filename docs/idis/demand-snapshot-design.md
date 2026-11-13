# Demand Snapshot 详细设计

状态：原型 v0.1，2026-11-11。代码在 `domain/metering/demand.c`。

## 1. 目标

给 IC5 Demand Register 和 IC4 Extended Register 提供当前需量、周期和 reset/next_period，不改 `nd_demand_t` 的布局。

## 2. 现有状态

`nd_demand_t` 不透明，内部只有：

- `config.max_slide`、`config.sliding`、`config.slide_num`、`config.mode`
- `cumulative_seconds`、`cumulative_minute`
- `slide[]`、`value`、`fee_value`
- `minute_count`、`slide_index`、`slide_count`、`fee_count`

没有 last value、status、capture_time、start_time。

## 3. API

```c
typedef struct {
    uint32_t current_value;
    uint32_t current_fee_value;
    uint32_t period_seconds; /* config.sliding * 60 */
    uint16_t periods;        /* config.slide_num */
} nd_demand_snapshot_t;

int nd_demand_snapshot(const nd_demand_t *demand, nd_demand_snapshot_t *out);
int nd_demand_reset(nd_demand_t *demand);
int nd_demand_next_period(nd_demand_t *demand);
```

`nd_demand_reset` 保留 config，清空累计值、slide、value、fee_value 和计数。

`nd_demand_next_period` 复用 `nd_demand_on_minute`，返回 `nd_demand_update_t` 的整数值。它是原型语义，不保证和 IC5 `next_period` 的冻结边界完全一致。

## 4. IDIS 映射

| IC5 属性 | 来源 |
|---|---|
| current_average_value | `snapshot.current_value` |
| last_average_value | `domain/metering/demand_history.h`，不在本次 API |
| scaler_unit | target 配置 |
| status | `domain/metering/demand_history.h` |
| capture_time | `domain/metering/demand_history.h` |
| start_time_current | `domain/metering/demand_history.h` 的 `period_start` |
| period | `snapshot.period_seconds` |
| number_of_periods | `snapshot.periods` |

IC4 最大需量还需要 target 侧的 max value/capture_time/status，下一步补。

## 5. 测试

`tests/unit/test_demand.c` 增加：

1. 一分钟 100 功率后 snapshot current=33，period=60，periods=3。
2. reset 后 current=0。
3. next_period 返回 `ND_DEMAND_BOTH`。

现有 6 个需量测试继续通过，共 7 个。

## 6. 未决问题

1. `next_period` 是否要强制切窗，还是只按分钟推进。
2. last/status/capture_time 已放 `domain/metering/demand_history.h`，掉电恢复策略待定。
3. 105 三相需量是按相独立实例还是共享总需量。
4. reset 是否要同时清 EEPROM。
