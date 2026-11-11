# Alarm State 原型

状态：v0.1，2026-11-11。代码在 `targets/idis_ip_meter/cosem/nd_alarm_state.c`。

## 1. 目标

验证事件码到 Alarm Register 位的映射、Alarm Filter 门控和 HES 清位。不包含 Alarm Descriptor、Alarm Monitor 和 Push。

## 2. 状态

```c
typedef struct {
    uint32_t registers[2];
    uint32_t filters[2];
    const nd_idis_event_rule_t *rules;
    uint16_t rule_count;
} nd_alarm_state_t;
```

`rules` 是由 `alarm_bits.csv` 和事件码映射生成的静态表。原型用测试表，不绑定具体 IDIS 事件码。

## 3. 行为

- `nd_alarm_init`：清零寄存器，filter 默认全 1，表示所有位允许。
- `nd_alarm_raise(event_code)`：查规则，filter 位为 1 时置位。
- `nd_alarm_clear(register, mask)`：HES 写 Alarm Descriptor 后清位。
- `nd_alarm_filter_set(register, mask)`：写 Alarm Filter。
- `nd_alarm_bits(register)`：读当前寄存器。

## 4. 测试

`tests/unit/test_alarm_state.c`：

1. 两个事件分别置 Register 0/1。
2. filter 屏蔽一个位，另一个位仍可置位。
3. clear 清位。
4. 非法 register index 拒绝。

结果：3/3 通过。

## 5. 未做

1. 真实 180 个事件码和 52 个告警位的映射表。
2. Alarm Descriptor 捕获对象。
3. Alarm Monitor 阈值和动作。
4. 告警到 Push 的触发。
5. 掉电持久化和清位顺序。

## 6. 下一步

1. 从 `alarm_bits.csv` 和事件码表生成静态 `nd_idis_event_rule_t[]`。
2. 给 Alarm Descriptor 增加 capture object 数组。
3. 接 Alarm Monitor 和 Push 引擎。
