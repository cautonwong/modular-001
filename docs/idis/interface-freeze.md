# IDIS P3 接口冻结清单

状态：2026-11-11。接口冻结是准备工作的核心交付物，不是实现完成后的副产品。

## 1. 冻结规则

一个头文件满足以下条件才能标为 frozen：

1. 单独 include 能编译。
2. 不依赖 target/infra 具体实现。
3. 不动态分配内存。
4. 所有权、生命周期、错误码写清楚。
5. 有至少一个 host 测试或 fake 实现。
6. 后续改动只能加法，或按版本升级。

## 2. 当前状态

| 头文件 | 状态 | 未决问题 |
|---|---|---|
| `nd_axdr.h` | draft | 只有原始字节编码，缺 A-XDR tag |
| `nd_cosem_port.h` | freeze candidate | `ctx` 单指针需要 target 对象容器；错误码映射待评审 |
| `nd_dlms_server.h` | freeze candidate | APDU 解析未接入 |
| `nd_dlms_assoc.h` | draft | HLS 真实验证、SAP 表、security 策略矩阵 |
| `nd_dlms_apdu.h` | draft | AARE 失败向量、SN referencing、ciphered context |
| `nd_dlms_security.h` | draft | 密钥所有权、ESAM 容量、GCM 接口 |
| `nd_ip_port.h` | draft | endpoint 语义、连接生命周期 |
| `nd_mbus.h` | draft | wired/wireless 帧、超时、缓冲区 |
| `nd_clock_port.h` | draft | 时区/DST 是否属于 port |
| `nd_measurement_port.h` | draft | 105 相数据、无功/视在、校准 |
| `nd_profile_store.h` | freeze candidate | slot size、容量、flash 擦除、版本迁移 |

## 3. 冻结顺序

1. `nd_cosem_port.h` 和 `nd_cosem_result_t`。
2. `nd_clock_port.h`、`nd_measurement_port.h`、`nd_profile_store.h`。
3. `nd_dlms_server.h`、`nd_dlms_security.h`。
4. `nd_ip_port.h`、`nd_mbus.h`。
5. `nd_dlms_assoc.h`、`nd_dlms_apdu.h` 在安全决策后冻结。
6. `nd_axdr.h` 在 A-XDR tag 实现后冻结。

## 3.1 Domain 契约

| 头文件 | 状态 | 未决问题 |
|---|---|---|
| `domain/metering/measurement.h` | draft | 105 相量、无功/视在、校准 |
| `domain/events/event_record.h` | draft | 事件 kind 枚举、severity、日志 |
| `domain/freeze/capture.h` | draft | capture 类型覆盖、嵌套结构、profile 顺序 |
| `domain/metering/energy.h` | existing | 四象限、分相、结算快照 |
| `domain/tariff/tariff.h` | existing | Activity Calendar 动作和激活 |
| `domain/load_control/load_control.h` | existing | 语义拉闸状态，不复用 command 位 |
| `domain/load_control/disconnect.h` | draft | control_mode 矩阵、本地触发优先级 |
| `domain/common/clock_value.h` | draft | 时区/DST、deviation 符号 |
| `domain/metering/energy_set.h` | draft | 四象限、apparent、结算快照 |
| `domain/metering/demand_history.h` | draft | 掉电恢复、reset 语义 |
| `domain/tariff/activity_calendar.h` | draft | 容量、activation 原子性 |
| `targets/idis_ip_meter/cosem/nd_idis_profile.h` | draft | capture 列表、slot、period |
| `targets/idis_ip_meter/cosem/nd_idis_profiles.h` | draft | 22 profile 容器、配置表、绑定 port |
| `targets/idis_ip_meter/cosem/classes/nd_ic_profile_generic.h` | draft | class 7 属性/方法覆盖 |
| `targets/idis_ip_meter/cosem/nd_idis_event.h` | draft | event code/counter/log 语义 |
| `targets/idis_ip_meter/cosem/classes/nd_ic_data.h` | draft | event object/alarm register/status 映射 |
| `domain/events/event_log.h` | draft | 容量、持久化、覆盖策略 |
| `domain/common/profile_status.h` | draft | IDIS 表 20 位定义 |
| `targets/idis_ip_meter/cosem/nd_idis_capture.h` | draft | A-XDR 到 domain capture 的适配 |
| `targets/idis_ip_meter/cosem/classes/nd_ic_demand.h` | draft | IC5 属性/方法覆盖 |
| `targets/idis_ip_meter/cosem/classes/nd_ic_disconnect.h` | draft | IC70 属性/方法覆盖 |

Domain 契约冻结前必须满足同样的规则：单独编译、无 OBIS、无动态分配、有 host 测试。`tools/check_domain_contracts.py` 检查 domain 头文件是否泄漏 COSEM/DLMS/target。

## 4. 冻结检查表

- [ ] 头文件能单独编译。
- [ ] 注释写清 ownership 和 lifetime。
- [ ] 错误码和返回值一致。
- [ ] 没有 `void *` 之外的隐式状态。
- [ ] 没有动态分配。
- [ ] 至少一个 host 测试。
- [ ] 结构体大小和 ABI 记录在 `resource-budget.md`。
- [ ] 变更策略写明：只加法或版本升级。

## 5. 当前不能冻结的原因

1. A-XDR 已有 tag 和 skip 语义，仍需补完整复杂类型和 delta 编解码测试。
2. `nd_cosem_port_t` 的 `ctx` 是单指针，clock/register 等类需要不同状态；target 对象容器还没定。
3. 安全边界未定，`nd_dlms_security.h` 的密钥所有权和 GCM 接口不能冻结。
4. 105 和网络/M-Bus 硬件未定，相关 port 只能保持 draft。

准备完成的标志是前五个头文件 frozen，后六个有明确 owner 和冻结日期。
