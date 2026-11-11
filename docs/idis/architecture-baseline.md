# IDIS P3 架构基线

状态：草案 v0.1，2026-11-11。适用对象：`targets/idis_ip_meter` 的 104/105 六个 target。

本文是概要设计。逐 OBIS 的成员链路见 `obis_logic_chains.md`，逐 domain 的扩展点见 `domain_extension_points.md`。

## 1. 目标

把 IDIS P3 的对象模型、IP profile 和 M-Bus 扩展落进现有 modular-001 架构，同时不改变 698/645 产品的默认行为、结构体大小、持久化布局和协议默认值。

首期范围：

- 104 单相和 105 三相。
- Ethernet、G3、GPRS 三种 medium。
- M-Bus wired 和 wireless，作为扩展 M。
- 362 个 OBIS，1979 条属性/方法。

## 2. 硬约束

1. 所有 COSEM 类、class_id 常量和 OBIS 数值只在 `targets/idis_ip_meter/`。
2. `components/protocol/dlms` 只定义 A-XDR、APDU、关联、安全、链路和 `nd_cosem_port_t`。
3. 没有对象表，没有 class_id 索引，没有按 OBIS 的二分查找。port 按 `switch (class_id)` 分派，类处理器按 OBIS 分支。
4. `components/`、`domain/`、`application/` 不能 include `infra` 或 `targets`。
5. target 类可以调 domain、端口或 infra。infra 只放板级、存储、安全设施。
6. 现有 domain/component 只做加法扩展、新模块或 target adapter；不为 IDIS 改旧结构体和默认值。
7. 产品差异放 target 组合根和构建配置，不放共享组件的 `#ifdef`。

## 3. 组件关系

```text
DLMS APDU
  -> components/protocol/dlms
       nd_dlms_assoc / nd_dlms_security / nd_dlms_apdu / nd_dlms_link
       nd_cosem_port_t
  -> targets/idis_ip_meter/cosem/nd_cosem_port.c
       switch (class_id)
  -> targets/idis_ip_meter/cosem/classes/nd_ic_*.c
       OBIS branch
  -> domain API / service port / infra
  -> target adapter -> board / EEPROM / SPI flash / ESAM / RN8209 / relay
```

组件职责：

| 组件 | 职责 | 不做什么 |
|---|---|---|
| `protocol.dlms` | A-XDR、APDU、关联、安全、HDLC/wrapper、port 声明 | 不定义类、对象表、OBIS |
| `protocol.mbus` | M-Bus 帧、链路、安全 | 不定义 IC72 类 |
| `services.ip` | IP 端口类型 | 不实现 lwIP/G3/PPP |
| `domain/*` | 业务状态和规则 | 不 include 平台头 |
| `targets/idis_ip_meter` | 类、port 实现、组合根、板级适配、持久化 | 不把 IDIS 状态塞进旧 domain |

## 4. 运行模型

### GET

1. 关联层确认 SAP、认证和安全策略。
2. APDU 层解析 class_id、logical_name、attribute_id、selective access。
3. DLMS 服务层调用 `nd_cosem_port_t.get`。
4. target port 按 class_id 进入类处理器。
5. 类处理器检查 OBIS 和 SAP，读 domain/target/infra。
6. `nd_axdr_writer_t` 编码，返回 DLMS 错误码。

### SET

1. 前三步同 GET。
2. 类处理器校验可写性、SAP、值域。
3. 写 domain/target，必要时写 EEPROM。
4. 返回错误码。

### ACTION

1. 前三步同 GET。
2. 类处理器按 method_id 分派。
3. 调 domain、脚本引擎、profile capture、安全服务或别的 COSEM 对象。
4. 返回 ACTION-response。

## 5. 状态所有权

| 状态 | 所有者 | 生命周期 | 持久化 |
|---|---|---|---|
| `metering_state_t` | domain/metering | 进程级 | EEPROM 电能区 |
| `nd_demand_t` | domain/metering/demand | 进程级 | EEPROM/SPI |
| `nd_demand_history_t` | domain/metering | 进程级 | EEPROM，target 写 |
| `nd_tariff_table_t` | domain/tariff | 进程级 | EEPROM |
| `nd_activity_calendar_t` | domain/tariff | 进程级 | EEPROM，target 写 |
| event detector state | domain/events | 进程级 | 不持久化 |
| `nd_measurement_value_t` | domain/metering | 瞬时 | 不持久化 |
| `nd_energy_set_t` | domain/metering | 进程级 | EEPROM，target 写 |
| `nd_capture_snapshot_t` | domain/freeze | 一次冻结 | 由 profile store 写 |
| event counters/alarm state | target event engine | 进程级 | EEPROM |
| profile ring | target profile store | 进程级 | SPI flash |
| script tables/schedulers | target script engine | 进程级 | EEPROM |
| push config | target push engine | 进程级 | EEPROM |
| network config | target net adapters | 进程级 | EEPROM |
| M-Bus client/value/profile | target M-Bus | 进程级 | EEPROM/SPI |
| security counters/keys | target security + ESAM | 进程级 | EEPROM/ESAM |
| product config | target product config | 只读/启动加载 | EEPROM |

详细表见 `state-ownership.md`。

## 6. 持久化

| 区 | 介质 | 内容 |
|---|---|---|
| 参数区 | EEPROM | System Title、LDN、Device ID、时钟配置、网络配置、Push、脚本、功能开关 |
| 电能区 | EEPROM | `metering_state_t` 快照 |
| 告警区 | EEPROM | Alarm Register/Filter/Descriptor、事件计数器 |
| 事件日志 | SPI flash | Standard/Fraud/Disconnector/M-Bus/PQ/Communication 日志 |
| Billing | SPI flash | 13 条 |
| LP1/LP2 | SPI flash | 960/240 条 |
| PQ | SPI flash | 1152 条 |
| 固件 | SPI flash | Image Transfer 暂存 |

所有记录带版本和 CRC。新记录写成功后再更新头指针；掉电最多丢最后一条。

## 7. 错误和并发

错误码使用 `nd_cosem_result_t`：`ND_OK`、`ND_ERR_OBJECT_UNDEFINED`、`ND_ERR_ACCESS_DENIED`、`ND_ERR_ATTRIBUTE_UNDEFINED`、`ND_ERR_TYPE_MISMATCH`、`ND_ERR_OPERATION_NOT_POSSIBLE`。

并发规则：

1. ISR 只把事件投递到队列，不直接改 domain/target 状态。
2. 秒任务和协议任务共享的状态，由 target 组合根串行化，或使用短临界区。
3. profile 写入只在任务上下文执行。
4. EEPROM/SPI 写操作不可重入，同一时刻只允许一个写者。

## 8. 构建和测试

| 层 | 检查 |
|---|---|
| host | `ctest`，每个类和 port 有单元测试 |
| 契约 | 接口头单独编译，fake port 测试 |
| ARM | `tools/check-arm.sh`，Cortex-M0 |
| 组件 | `tools/check_components.py` |
| 层规则 | `tools/check_layers.sh` |
| 内存 | 每个 target 的 RAM/flash 预算 |

首个 walking skeleton：

- `components/protocol/dlms/include/nd_axdr.h`
- `components/protocol/dlms/include/nd_cosem_port.h`
- `components/protocol/dlms/include/nd_dlms_server.h`
- `targets/idis_ip_meter/cosem/nd_cosem_port.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_clock.c`
- `tests/unit/test_idis_port_skeleton.c`

测试证明 AARQ 之后的 GET 形状可以走通：`nd_dlms_server_get -> nd_cosem_port_get -> nd_ic_clock_get -> clock port -> A-XDR`。它不实现完整 APDU，也不接硬件。

## 9. 已定决策

1. DLMS 只定义 port，target 实现 port。
2. COSEM 类和 OBIS 数值只在 target。
3. 不用对象表，port 用 `switch (class_id)`，类用 OBIS 分支。
4. 现有 domain/component 只做加法 API、新模块或 target adapter。
5. 直接 infra 调用只允许 target。
6. IDIS profile 记录与 698 冻结记录分离。
7. 105 三相状态和 104 单相共用类，数据形状按 phase 扩展。

## 10. 待定决策

1. `nd_demand_history_t` 已进 domain；掉电恢复和 current 重建策略待定。
2. `nd_activity_calendar_t` 已进 domain；激活原子性和容量待定。
3. profile record 的具体二进制布局和压缩规则。
4. 事件码映射表的所有者和生成方式。
5. 105 三相 board、Ethernet/G3/GPRS 模块、M-Bus 收发器型号。
6. EN 13757-2/3/4/7 标准和 IDIS 一致性测试套件的获取。
