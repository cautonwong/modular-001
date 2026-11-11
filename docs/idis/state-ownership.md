# IDIS P3 状态所有权和持久化

状态：草案 v0.1，2026-11-11。配合 `architecture-baseline.md` 使用。

规则：

1. 一个状态只有一个所有者。跨 owner 只传值对象或通过 port。
2. domain 状态只由 domain API 修改；target 不直接改不透明结构。
3. target 状态只由 target 类、adapter 或组合根修改。
4. ISR 不直接改共享状态，只投递事件。
5. 持久化记录带版本和 CRC；读路径负责旧版本迁移。

## 1. Domain 状态

| 状态 | 所有者 | 类型/API | 生命周期 | RAM | 持久化 | 并发 |
|---|---|---|---|---|---|---|
| 电能账本 | `domain/metering` | `metering_state_t`，`nd_energy_book_t` | 进程级 | 约 0.5 KB/实例 | EEPROM 电能区 | 秒任务 |
| 需量 | `domain/metering/demand` | `nd_demand_t` 不透明 | 进程级 | 约 100 B/实例 | EEPROM/SPI | 秒/分钟任务 |
| 费率表 | `domain/tariff` | `nd_tariff_table_t` | 进程级 | 约 1 KB | EEPROM | 秒任务 |
| 负荷控制 | `domain/load_control` | `load_control_state_t`、`nd_disconnect_snapshot_t` | 进程级 | 约 84 B | EEPROM（snapshot） | 秒任务 |
| 事件检测器 | `domain/events` | `nd_*_state_t`、`nd_event_log_t` | 进程级 | 512 B | 不持久化 | 秒任务 |
| 冻结调度 | `domain/freeze` | `nd_freeze_*` 纯函数 + 调用方状态 | 进程级 | 调用方 | 调用方 | 秒任务 |
| 日历 | `domain/common/calendar` | 纯函数，`nd_datetime_t` | 无状态 | 0 | 无 | 任意 |

## 2. Target 状态

| 状态 | 所有者 | 建议类型 | 生命周期 | RAM | 持久化 | 并发 |
|---|---|---|---|---|---|---|
| IDIS 类状态 | `targets/idis_ip_meter/cosem/classes` | 每类一个 `nd_idis_*_state_t` | 进程级 | TBD | 按类 | 协议任务 |
| 需量历史 | `domain/metering` | `nd_demand_history_t` | 进程级 | 28 B/实例 | EEPROM（4 实例） | 秒任务 |
| Max demand | target extended register | `nd_idis_extended_state_t` | 进程级 | 16 B/实例，20 实例 | EEPROM | 分钟/冻结任务 |
| Activity Calendar | `domain/tariff` | `nd_activity_calendar_t` | 进程级 | 128 B | EEPROM（含 special days） | 协议/秒任务 |
| Special Days | target calendar | `nd_special_day_t[]` | 进程级 | TBD | EEPROM | 协议任务 |
| Register Activation | target tariff | `nd_register_activation_t` | 进程级 | TBD | EEPROM | 协议任务 |
| Alarm Register/Filter/Descriptor | target alarm engine | `nd_alarm_state_t` | 进程级 | TBD | EEPROM | 秒/协议任务 |
| Event counters | target event engine | `uint32_t[]`、`nd_event_log_t` | 进程级 | 520 B | EEPROM（含 ring/status） | 秒任务 |
| Event code map | target event engine | 静态 `nd_idis_event_rule_t[]` | 编译期 | flash | 无 | 只读 |
| Profile ring | target profile store | `nd_idis_profile_state_t` | 进程级 | 360 B/profile | SPI flash | 协议/冻结任务 |
| Script tables | target script engine | `nd_script_table_t` | 启动加载 | TBD | EEPROM | 协议/调度任务 |
| Scheduler | target scheduler | `nd_single_action_schedule_t` | 进程级 | TBD | EEPROM | 秒任务 |
| Push config | target push engine | `nd_push_setup_t` | 启动加载 | TBD | EEPROM | 协议任务 |
| Function flags | target function control | `nd_function_state_t[]` | 进程级 | 几 B | EEPROM | 协议/秒任务 |
| Network config | target net adapters | `nd_ip_config_t` 等 | 启动加载 | TBD | EEPROM | 协议任务 |
| M-Bus client | target M-Bus | `nd_mbus_client_t` | 进程级 | TBD | EEPROM | M-Bus 任务 |
| M-Bus value/profile | target M-Bus | `nd_mbus_value_t`/`nd_idis_profile_state_t` | 进程级 | TBD | EEPROM/SPI | M-Bus 任务 |
| Security counters/keys | target security | `nd_dlms_security_ctx_t` + key store | 进程级 | TBD | EEPROM/ESAM | 协议任务 |
| Product config | target product | `nd_product_config_t` | 启动加载 | 几十 B | EEPROM | 只读 |
| Clock config | target clock | `nd_clock_config_t` | 启动加载 | 几十 B | EEPROM | 协议/秒任务 |
| Clock value | `domain/common` | `nd_clock_value_t` | 进程级 | 14 B | RTC + EEPROM | 秒任务 |

## 3. 持久化映射

| 介质 | 区 | 内容 | 写者 |
|---|---|---|---|
| EEPROM | 产品参数 | System Title、LDN、Device ID、CTI | 工装/协议 |
| EEPROM | 时钟 | timezone、DST、clock_base、time shift | 协议 |
| EEPROM | 电能 | `metering_state_t` 快照 | 秒任务/冻结 |
| EEPROM | 需量 | demand config/history | 秒/分钟任务 |
| EEPROM | 日历 | activity/special days/activation | 协议 |
| EEPROM | 告警 | alarm registers/filters/descriptors/counters | 事件任务 |
| EEPROM | 脚本/调度 | script tables/schedulers | 协议 |
| EEPROM | 网络 | IP/G3/GPRS/M-Bus 配置 | 协议 |
| EEPROM | 安全 | keys、frame counters、SAP、association secret | 安全任务 |
| SPI flash | Billing | 13 条 | 冻结 |
| SPI flash | LP1/LP2 | 960/240 条 | 冻结 |
| SPI flash | PQ | 1152 条 | 冻结 |
| SPI flash | Event logs | 100/10 条 | 事件 |
| SPI flash | M-Bus profiles | 240/10 条 | M-Bus |
| SPI flash | Firmware | image transfer | 升级 |

## 4. 掉电和恢复

1. 电能、需量、告警、事件计数器在掉电前刷 EEPROM。
2. Profile 记录先写数据，再更新 head/entries；恢复时校验 CRC，失败回退。
3. 帧计数器持久化后才能发送新帧，防止重放。
4. 升级镜像分区写完后校验签名，再切启动标志。
5. 任何持久化记录都带版本字节；读路径按版本迁移。

## 5. 并发和锁

1. 秒任务拥有 domain 状态写权；协议任务只通过 domain API 读写。
2. target profile store 只允许一个写者，读写用短临界区或任务串行化。
3. EEPROM/SPI 驱动不可重入，统一由 target persistence 串行化。
4. ISR 只投递事件，不改状态。
5. 协议任务和秒任务共享的 target 状态，使用快照或短临界区；不做长临界区。

## 6. 待确认

1. 每个 target 的 RAM/flash 预算。
2. 105 三相状态是数组还是每相独立实例。
3. profile record 的最大长度和压缩后长度。
4. 事件计数器/告警位是全局还是每日志。
5. EEPROM 参数区是否沿用现有 16 位 ID 记录。
