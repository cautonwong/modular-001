# Domain enum 审计

状态：2026-11-11。规则：domain 只能枚举 domain 自己拥有的物理/状态概念；OBIS、class_id、DLMS 数据类型和派生组合不进 domain。

| enum | 位置 | 判定 | 说明 |
|---|---|---|---|
| `nd_energy_channel_id_t` | `domain/metering/energy_set.h` | 保留 | 物理通道：active import/export、Q1..Q4、apparent。新增 OBIS 别名或费率不改它。 |
| `nd_energy_direction_t` | `domain/metering/energy.h` | 保留 | forward/reverse 是 legacy 电能账本方向。 |
| `nd_energy_resolution_t` | `domain/metering/energy.h` | 保留但标 legacy | 698 账本已有的显示分辨率；IDIS 新代码走 `nd_energy_set_read_raw()` 返回 1e-4 kWh，由 target 除以 divisor。 |
| `nd_measure_quantity_t` | `targets/idis_ip_meter/cosem/nd_measurement_port.h` | 已移出 domain | 测量通道选择属于 target 端口。 |
| `nd_measurement_unit_t` | `domain/metering/measurement.h` | 保留 | 语义单位 V/A/W/var/VA/Hz；target 映射到 DLMS unit code 35/33/27/29/28/44。 |
| `nd_disconnect_state_t` | `domain/load_control/disconnect.h` | 保留 | 拉闸 domain 状态机；target `wire_state()` 显式映射到 IC70 wire enum，不直接复用数值。 |
| `nd_disconnect_trigger_t` | `domain/load_control/disconnect.h` | 保留 | remote/manual/local 是 domain 触发来源，不是 OBIS。 |
| `nd_event_kind_t` | `domain/events/event_record.h` | 保留 | 语义事件类别；target 把 IDIS event code 映射到 kind。 |
| `nd_event_transition_t` | `domain/events/duration.h` | 保留 | started/ended 消抖状态。 |
| `nd_demand_update_t` | `domain/metering/demand.h` | 保留 | value/fee 更新结果。 |
| `nd_capture_type_t` | `domain/freeze/capture.h` | 保留 | 语义捕获值：signed/unsigned/clock/measurement/bytes。已删除 STRUCTURE/ARRAY/list 这类 wire 形状。 |
| `nd_metering_input_t` | `domain/metering/metering_input.h` | 保留 | 温度/电池物理输入。 |
| `nd_report_action_t` | `domain/report/report_retry.h` | 保留 | 698 报表重试动作，不是 IDIS。 |

## 已删除

- `nd_energy_kind_t`：把 reactive import/export、combined sum/net 等 IDIS 派生组合塞进了 domain。
- `nd_capture_type_t` 的 `STRUCTURE`、`ARRAY`、`nd_capture_list_t`：DLMS 容器形状，没有 domain 语义。
- `ND_CAPTURE_SCALER_UNIT`/`ND_CAPTURE_OCTETS` 重命名为 `ND_CAPTURE_MEASUREMENT`/`ND_CAPTURE_BYTES`。

## 新增 OBIS 时的决策

1. 映射到已有物理通道/测量量/事件 kind：只改 target mapper。
2. 两个已有通道相加/相减：只改 target mapper。
3. 新物理通道/新测量量/新事件类别：才改 domain。
4. 不要为了一个 OBIS 的 class_id、attribute_id 或 A-XDR 类型往 domain 加 enum。
