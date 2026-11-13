# IDIS P3 资源和持久化预算

状态：2026-11-11。目标是把 RAM、flash 和持久化预算写成可检查的表，不追求最终数字。

## 1. 已测量的结构体

在 host x86_64 上测得，Cortex-M0 可能有对齐差异，但可作上限参考。

| 类型 | 大小 |
|---|---|
| `nd_dlms_security_ctx_t` | 116 B |
| `nd_dlms_assoc_t` | 24 B |
| `nd_cosem_port_t` | 32 B |
| `nd_dlms_datetime_t` | 14 B |
| `nd_profile_store_t` | 32 B |
| `nd_alarm_state_t` | 32 B |
| `nd_demand_snapshot_t` | 16 B |
| `nd_measurement_value_t` | 16 B |
| `nd_measurement_average_t` | 24 B |
| `nd_idis_average_state_t` | 152 B |
| `nd_idis_clock_state_t` | 48 B |
| `nd_pq_state_t` | 136 B |
| `nd_pq_config_t` | 36 B |
| `nd_register_activation_t` | 18 B |
| `nd_function_control_t` | 290 B |
| `nd_idis_mbus_t` | 1496 B |
| `nd_mbus_client_t` | 44 B |
| `nd_idis_mbus_value_t` | 16 B |
| `nd_mbus_readout_t` | 92 B |
| `nd_idis_push_t` | 3208 B |
| `nd_push_state_t` | 648 B |
| `nd_push_setup_t` | 80 B |
| `nd_idis_push_object_t` | 12 B |
| `nd_script_action_t` | 44 B |
| `nd_idis_calendar_state_t` | 1768 B |
| `nd_event_record_t` | 24 B |
| `nd_clock_value_t` | 14 B |
| `nd_disconnect_snapshot_t` | 20 B |
| `nd_energy_set_t` | 836 B |
| `nd_demand_history_t` | 28 B |
| `nd_activity_calendar_t` | 128 B |
| `nd_calendar_bank_t` | 56 B |
| `nd_idis_profile_config_t` | 240 B |
| `nd_idis_profile_state_t` | 232 B |
| `nd_idis_profiles_t` | 5112 B |
| `nd_idis_event_state_t` | 672 B |
| `nd_script_state_t` | 5664 B（含 RAM 脚表覆盖） |
| `nd_idis_scheduler_state_t` | 12 B |
| `nd_monitor_state_t` | 104 B |
| `nd_limiter_state_t` | 76 B |
| `nd_image_state_t` | 52 B |
| `nd_power_failure_state_t` | 24 B |
| `nd_event_log_t` | 412 B |
| `nd_idis_objects_t` | 27152 B（ARM bss）/ 28896 B（host sizeof） |
| `nd_idis_demand_state_t` | 44 B |
| `nd_idis_extended_state_t` | 16 B |
| `nd_capture_value_t` | 32 B |
| `nd_capture_snapshot_t` | 24 B |

## 2. RAM 预算

| 块 | 估计 | 依据 | 状态 |
|---|---|---|---|
| domain 状态 | 2 到 4 KB | metering 512 B、tariff 约 1 KB、demand、load control、event 检测器 | 待逐项 sizeof |
| IDIS target 状态 | 26.5 KB | `nd_idis_objects_t` 实测 27152 B，其中脚本 RAM 覆盖 5.6 KB、push 3.2 KB、日历 7.1 KB（4×1768 B）、22 个 profile 5.0 KB | 超出 16 KB 目标 |
| profile metadata | 5.1 KB | 22 个 profile × 232 B，捕获缓冲已改为局部栈 | 已知 |
| security | 116 B + 会话缓冲 | `nd_dlms_security_ctx_t` | 已知结构，缓冲待定 |
| 协议栈 RAM | 8 到 32 KB | lwIP/G3/PPP 另算 | 选型后测 |
| M-Bus RAM | 1 到 4 KB | 4 通道、缓冲 10 条消息 | 选型后测 |
| 任务栈 | 2 到 8 KB | 协议、秒任务、M-Bus | 待 RTOS 配置 |

目标：软件状态（不含网络/M-Bus 栈）不超过 16 KB。当前实测 45.1 KB，超出部分主要是
脚本表 RAM 覆盖（5.6 KB，每张表 12 条动作）和 push 对象列表（2.2 KB）。超过时先砍
`ND_SCRIPT_RAM_ACTIONS` 到 8（省约 1.7 KB），或把脚本覆盖放到参数区 flash。

产品镜像实测（2026-11-13，`targets/idis_ip_meter/app`）：bss 32761 B、data 40 B、
8 KiB 栈，合计 40993 B；64 KiB RAM 余约 23 KB。ROM 97225 B。FreeRTOS 副本：
bss 45285 B、data 44 B、8 KiB 栈，合计 53521 B；ROM 100863 B。`nd_idis_objects_t`
仍约 27 KB，主要是 22 个 profile 状态、脚本 RAM 覆盖、push、4 个日历和 M-Bus。
setup 的 162 个参数值已改为按需读写 EEPROM，不再常驻 RAM；profile 的 256 B
捕获缓冲改为单次捕获栈缓冲。

## 3. flash 预算

| 区 | 估计 | 依据 |
|---|---|---|
| 参数区 | 8 KB | System Title、LDN、Device ID、时钟、网络、Push、脚本、功能 |
| 电能区 | 1 KB | `metering_state_t` 快照 |
| 告警区 | 4 KB | Alarm Register/Filter/Descriptor、事件计数器 |
| Billing | 4 KB | 13 条 |
| LP1 | 128 KB | 960 条，128 B slot |
| LP2 | 32 KB | 240 条，128 B slot |
| PQ | 160 KB | 1152 条，128 B slot，12 个捕获对象 |
| 事件日志 | 7 x 16 KB | Standard/Fraud/Disconnector/M-Bus/PQ/Communication/Communication details |
| Power failure log | 4 KB | 10 条 |
| M-Bus load profile | 4 x 32 KB | 4 通道，240 条 |
| M-Bus control log | 4 x 4 KB | 4 通道，10 条 |
| Display profile | 2 x 4 KB | 2 个显示 profile |
| 固件 | 剩余 | MX25L3206E 4 MB |

Profile 区域总计约 592 KB（`nd_idis_profile_table.c` 的固定偏移），SPI flash 4 MB 足够。128 B slot 是当前统一值，擦除块和写入寿命待测。

## 4. 持久化顺序

1. 参数写 EEPROM，双副本或 CRC。
2. 电能/需量/告警/计数器写 EEPROM，掉电前刷。
3. Profile 先写 record，再写 metadata 主副本和备份。
4. 帧计数器 TX 发送前持久化，RX 校验后、处理前持久化。
5. 升级镜像校验签名后切启动标志。

## 5. 待测量

1. 每个 domain 状态的 `sizeof` 和 arena 实际占用。
2. 每个 target 的 `.bss`、`.data`、stack、heap 使用。
3. AES-GCM、SHA-256、ECDSA 的时间和临时 RAM。
4. lwIP/G3/PPP/M-Bus 栈的 RAM 和 flash。
5. Profile slot size 和擦除时间。
6. ARM Cortex-M0 对齐后的结构体大小差异。
