# Measurement 详细设计

状态：设计草案 v0.1，2026-11-11。目标是给 IC3 寄存器、IC4 扩展寄存器和 IC5 平均量提供统一的瞬时量数据形状。

## 1. 现有代码

- `targets/stategrid_meter/app/metering/electrical_measurement.c:988` 读 RN8209，写 `mbase_control_block_t`。
- 单相字段：`voltage_ac`、`current_l`、`active_power`、`apparent_power`、`power_factor`、`frequency`、`current_n`。
- `domain/metering/metering_input.h` 只有温度和电池。
- 105 没有 L2/L3 字段，也没有三相聚合。

## 2. 数据形状

定义在 `domain/metering/measurement.h`，target port 只引用它。

```c
typedef enum {
    ND_MEASURE_VOLTAGE,
    ND_MEASURE_CURRENT,
    ND_MEASURE_ACTIVE_POWER,
    ND_MEASURE_REACTIVE_POWER,
    ND_MEASURE_APPARENT_POWER,
    ND_MEASURE_POWER_FACTOR,
    ND_MEASURE_FREQUENCY,
    ND_MEASURE_TOTAL_ACTIVE_POWER
} nd_measure_quantity_t; /* target port, not domain */

typedef enum {
    ND_MEASUREMENT_UNIT_NONE = 0,
    ND_MEASUREMENT_UNIT_VOLT,
    ND_MEASUREMENT_UNIT_AMPERE,
    ND_MEASUREMENT_UNIT_WATT,
    ND_MEASUREMENT_UNIT_VAR,
    ND_MEASUREMENT_UNIT_VA,
    ND_MEASUREMENT_UNIT_HERTZ
} nd_measurement_unit_t;

typedef struct {
    int64_t value;
    int8_t scaler;
    nd_measurement_unit_t unit; /* semantic; target maps to DLMS unit code */
    uint8_t phase;      /* 0 total, 1..3 L1..L3 */
    uint8_t status;
} nd_measurement_value_t;
```

104 用 phase 1；105 用 phase 1..3，合计量用 `ND_MEASURE_PHASE_TOTAL`。

## 3. Target port

```c
typedef struct {
    void *ctx;
    int (*read)(void *ctx, nd_measure_quantity_t quantity, uint8_t phase,
                nd_measurement_value_t *out);
} nd_measurement_port_t;
```

port 放 `targets/idis_ip_meter/cosem/nd_measurement_port.h`。target adapter 可以读 legacy 控制块或直接读 RN8209/三相前端。

## 4. Legacy 到 IDIS 的换算

| IDIS 量 | legacy 字段 | 104 换算 | 105 |
|---|---|---|---|
| voltage L1 | `voltage_ac` | 0.1 V -> 0.1 V，unit V | 每相 |
| current L1 | `current_l` | 0.001 A -> 0.001 A，unit A | 每相 |
| active power | `active_power` | 0.1 W -> 0.1 W，unit W | 每相 + 合计 |
| apparent power | `apparent_power` | 0.1 VA | 每相 + 合计 |
| power factor | `power_factor` | 0.001 -> 0.001 | 每相 + 合计 |
| frequency | `frequency` | 0.01 Hz | 任一相 |
| neutral current | `current_n` | 0.001 A | 三相合成 |

scalers 用 IDIS 对象模型的 `scaler_unit`，不要在每个类里重复换算。换算表放 target measurement adapter。

## 5. OBIS 映射

| OBIS | 量 | phase |
|---|---|---|
| `1-0:32.7.0.255` | voltage | 1 |
| `1-0:52.7.0.255` | voltage | 2 |
| `1-0:72.7.0.255` | voltage | 3 |
| `1-0:31.7.0.255` | current | 1 |
| `1-0:51.7.0.255` | current | 2 |
| `1-0:71.7.0.255` | current | 3 |
| `1-0:90.7.0.255` | current | 0 总 |
| `1-0:1.7.0.255` | active power | 1 |
| `1-0:2.7.0.255` | active power | 1 反向 |
| `1-0:15.7.0.255` | active power | 0 合计 |
| `1-0:13.7.0.255` | power factor | 0 |
| `1-0:14.7.0.255` | frequency | 0 |

## 6. 测试

1. fake port 返回 104 电压 2300 -> IDIS 230.0 V。
2. fake port 返回 105 三相电压/电流 -> 三个对象分别正确。
3. 缺失 L2/L3 时返回 `ND_ERR_OBJECT_UNDEFINED` 或 0，按 target 配置。
4. 合计功率等于三相之和。
5. 温度/电池不进入 measurement port，仍走 `metering_input`。

## 7. 未决问题

1. 105 三相计量前端型号、采样率和校准。
2. 无功/视在功率是芯片直接给，还是由 P/U/I 计算。
3. 功率因数符号和象限。
4. 频率是否每相独立。
5. 测量值更新周期和缓存一致性。
6. 瞬时量的 scaler 是否按对象固定，还是按测量芯片动态。

## 8. 当前原型

`targets/idis_ip_meter/cosem/classes/nd_ic_register.c` 已实现：

- 电压 L1/L2/L3。
- 电流 L1/L2/L3。
- 有功功率、功率因数、频率。
- attr 2 返回 `double-long-unsigned` 值。
- attr 3 返回 scaler/unit 两个字节。
- `tests/unit/test_idis_register.c` 用 fake measurement port 验证 104 电压、105 相电压/电流和功率映射。

限制：

1. scaler_unit 还是原始两字节，没有 A-XDR structure tag。阶段 1 补 tag。
2. 105 仍用 fake port，没有真实三相 adapter。
3. port ctx 还是单一指针，后续需要 target 对象容器。
4. 无功/视在功率、总电流、反向功率还没接。

## 9. 下一步

1. 给 scaler_unit 加 A-XDR structure 编码。
2. 扩展 register 类到无功/视在功率、总电流、反向功率。
3. 等 105 硬件确认后补三相 adapter。

## 6. 平均值链路

`domain/metering/measurement_average.h` 提供固定点累加器：

```c
void nd_measurement_average_init(nd_measurement_average_t *average);
int nd_measurement_average_add(nd_measurement_average_t *average,
                               const nd_measurement_value_t *value);
int nd_measurement_average_value(const nd_measurement_average_t *average,
                                 nd_measurement_value_t *out);
```

约定：

- 样本必须同 scaler/unit/phase，否则拒绝。
- status 按位 OR，保留任一样本异常。
- 平均值使用整数除法，不引入浮点。
- target `nd_idis_average.c` 按秒采样 Va/Vb/Vc、Ia/Ib/Ic，IC3 平均量 OBIS `*.24.0.255` 从这里取值。
