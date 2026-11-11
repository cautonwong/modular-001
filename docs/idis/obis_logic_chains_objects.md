# IDIS P3 OBIS 对象逻辑链索引

362 个 OBIS，1979 条属性/方法行。逐成员明细见 `obis_logic_chains.csv`。

状态说明：domain 可复用 = 现有 domain API 已能支撑；domain 部分可复用 = 有领域逻辑但缺 IDIS 状态/接口；无现有实现 = 需要新 domain 或 target 状态；被冲突阻塞 = 需先解决标准冲突。


## association

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:40.0.0.255` | 15 | Current association | 11A/6M | ASSOCIATION | 无现有实现 | components/protocol/dlms association + target association class | No runtime DLMS association/SAP |
| `0-0:41.0.0.255` | 17 | SAP Assignment | 2A/1M | SAP | 无现有实现 | components/protocol/dlms association + target SAP table | SAP table and connect method absent |

## common.clock

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:1.0.0.255` | 8 | Clock | 9A/0M | CLOCK | domain 部分可复用 | target clock adapter + domain/common/calendar | No clock port, no timezone/DST object state, RTC error status not exposed |
| `1-0:0.9.1.255` | 1 | Local Time | 2A/0M | LOCAL_TIME | domain 部分可复用 | target clock adapter + domain/common/calendar | No timezone/DST state; local time/date are not derived from clock object |
| `1-0:0.9.11.255` | 3 | Clock Time Shift Limit | 3A/1M | TIME_SHIFT_LIMIT | domain 部分可复用 | target clock config | No IDIS parameter id/record layout |
| `1-0:0.9.2.255` | 1 | Local Date | 2A/0M | LOCAL_TIME | domain 部分可复用 | target clock adapter + domain/common/calendar | No timezone/DST state; local time/date are not derived from clock object |

## common.clock+services.time

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:25.10.0.255` | 100 | NTP setup | 7A/3M | NTP | 无现有实现 | target NTP client + domain/common/calendar | Optional; no NTP stack |

## display

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:21.0.1.255` | 7 | General display | 8A/4M | DISPLAY_PROFILE | 无现有实现 | target display model + profile buffer | Display objects optional; no LCD model |
| `0-0:21.0.2.255` | 7 | Alternate display | 8A/4M | DISPLAY_PROFILE | 无现有实现 | target display model + profile buffer | Display objects optional; no LCD model |

## display/protocol

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:96.13.0.255` | 1 | Consumer Message Text - Consumer Information | 2A/0M | CONSUMER_MSG | 无现有实现 | target display/CIP state | Optional; no display/CIP model |
| `0-0:96.13.1.255` | 1 | Consumer Message Code - Meter Display | 2A/0M | CONSUMER_MSG | 无现有实现 | target display/CIP state | Optional; no display/CIP model |

## events

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:16.1.0.255` | 21 | Alarm Monitor 1 / Alarm monitor 1 | 4A/0M | ALARM_MONITOR | domain 部分可复用 | target alarm state + domain/events | Threshold/action mapping and alarm register/descriptor integration missing |
| `0-0:16.1.1.255` | 21 | Alarm Monitor 2 / Alarm monitor 2 | 4A/0M | ALARM_MONITOR | domain 部分可复用 | target alarm state + domain/events | Threshold/action mapping and alarm register/descriptor integration missing |
| `0-0:96.11.0.255` | 1 | Event Object - Standard Event Log | 2A/0M | EVENT_OBJECT | domain 部分可复用 | target event engine + domain/events | No event code mapping or event object state |
| `0-0:96.11.1.255` | 1 | Event Object - Fraud Detection Log | 2A/0M | EVENT_OBJECT | domain 部分可复用 | target event engine + domain/events | No event code mapping or event object state |
| `0-0:96.11.2.255` | 1 | Event Object - Disconnector Control log | 2A/0M | EVENT_OBJECT | domain 部分可复用 | target event engine + domain/events | No event code mapping or event object state |
| `0-0:96.11.3.255` | 1 | Event Object - M-Bus Event Log | 2A/0M | EVENT_OBJECT | domain 部分可复用 | target event engine + domain/events | No event code mapping or event object state |
| `0-0:96.11.4.255` | 1 | Event Object - Power Quality Log | 2A/0M | EVENT_OBJECT | domain 部分可复用 | target event engine + domain/events | No event code mapping or event object state |
| `0-0:96.11.5.255` | 1 | Event Object - Communication Log | 2A/0M | EVENT_OBJECT | domain 部分可复用 | target event engine + domain/events | No event code mapping or event object state |
| `0-0:96.11.6.255` | 1 | Event Object - Communication Details Log / Event Object – Communication Details Log | 2A/0M | EVENT_OBJECT | domain 部分可复用 | target event engine + domain/events | No event code mapping or event object state |
| `0-0:96.15.0.255` | 1 | Event Counter Object 1 - E-Meter Maintenance Total / Event Counter Object 1 – E-Meter Global Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.15.1.255` | 1 | Event Counter Object 2 - E-Meter Configuration Total / Event Counter Object 2 – E-Meter Billing Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.15.10.255` | 1 | Event Counter Object 11 – M-Bus Device 4 Billing Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.15.11.255` | 1 | Event Counter Object 12 – M-Bus Device 4 Load Profile Reading Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.15.2.255` | 1 | Event Counter Object 3 – E-Meter Billing Total / Event Counter Object 3 - E-Meter Load Profile Reading Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.15.3.255` | 1 | Event Counter Object 4 – E-Meter Load Profile Reading Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.15.4.255` | 1 | Event Counter Object 5 – M-Bus Device 1 Billing Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.15.5.255` | 1 | Event Counter Object 6 – M-Bus Device 1 Load Profile Reading Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.15.6.255` | 1 | Event Counter Object 7 – M-Bus Device 2 Billing Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.15.7.255` | 1 | Event Counter Object 8 – M-Bus Device 2 Load Profile Reading Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.15.8.255` | 1 | Event Counter Object 9 – M-Bus Device 3 Billing Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.15.9.255` | 1 | Event Counter Object 10 – M-Bus Device 3 Load Profile Reading Total | 2A/0M | EVENT_COUNTER | 无现有实现 | target event engine | No event counters |
| `0-0:96.7.19.255` | 3 | Duration of last long power failure in any phase | 3A/1M | POWER_FAILURE | domain 部分可复用 | domain/events + target counters | Long/short power failure classification and counters absent |
| `0-0:96.7.20.255` | 3 | Time threshold for long power failure | 3A/1M | POWER_FAILURE | domain 部分可复用 | domain/events + target counters | Long/short power failure classification and counters absent |
| `0-0:96.7.21.255` | 1 | Number of power failures in any phase | 2A/0M | POWER_FAILURE | domain 部分可复用 | domain/events + target counters | Long/short power failure classification and counters absent |
| `0-0:96.7.9.255` | 1 | Number of long power failures in any phase | 2A/0M | POWER_FAILURE | domain 部分可复用 | domain/events + target counters | Long/short power failure classification and counters absent |
| `0-0:97.97.0.255` | 1 | Error Register / Error Register14 | 2A/0M | ERROR_REGISTER | domain 部分可复用 | domain/events + target status | Bit mapping incomplete |
| `0-0:97.98.0.255` | 1 | Alarm Register 1 | 2A/0M | ALARM_REGISTER | 无现有实现 | target alarm engine | No alarm register/bit mapping |
| `0-0:97.98.1.255` | 1 | Alarm Register 2 | 2A/0M | ALARM_REGISTER | 无现有实现 | target alarm engine | No alarm register/bit mapping |
| `0-0:97.98.10.255` | 1 | Alarm Filter 1 | 2A/0M | ALARM_FILTER | 无现有实现 | target alarm engine | No alarm filter |
| `0-0:97.98.11.255` | 1 | Alarm Filter 2 | 2A/0M | ALARM_FILTER | 无现有实现 | target alarm engine | No alarm filter |
| `0-0:97.98.20.255` | 1 | Alarm Descriptor 1 | 2A/0M | ALARM_DESCRIPTOR | 无现有实现 | target alarm engine | No alarm descriptor/capture mapping |
| `0-0:97.98.21.255` | 1 | Alarm Descriptor 2 | 2A/0M | ALARM_DESCRIPTOR | 无现有实现 | target alarm engine | No alarm descriptor/capture mapping |
| `1-0:12.31.0.255` | 3 | Threshold for voltage sag | 3A/1M | PQ_THRESHOLD | 无现有实现 | target PQ detector config | No PQ detector/threshold state |
| `1-0:12.35.0.255` | 3 | Threshold for voltage swell | 3A/1M | PQ_THRESHOLD | 无现有实现 | target PQ detector config | No PQ detector/threshold state |
| `1-0:12.39.0.255` | 3 | Threshold for missing voltage (voltage cut) | 3A/1M | PQ_THRESHOLD | 无现有实现 | target PQ detector config | No PQ detector/threshold state |
| `1-0:12.43.0.255` | 3 | Time threshold for voltage sag | 3A/1M | PQ_THRESHOLD | 无现有实现 | target PQ detector config | No PQ detector/threshold state |
| `1-0:12.44.0.255` | 3 | Time threshold for voltage swell | 3A/1M | PQ_THRESHOLD | 无现有实现 | target PQ detector config | No PQ detector/threshold state |
| `1-0:12.45.0.255` | 3 | Time threshold for voltage cut | 3A/1M | PQ_THRESHOLD | 无现有实现 | target PQ detector config | No PQ detector/threshold state |
| `1-0:32.32.0.255` | 1 | Number of voltage sags in phase L1 | 2A/0M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:32.33.0.255` | 3 | Duration of last voltage sag in phase L1 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:32.34.0.255` | 3 | Magnitude of last voltage sag in phase L1 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:32.36.0.255` | 1 | Number of voltage swells in phase L1 | 2A/0M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:32.37.0.255` | 3 | Duration of last voltage swell in phase L1 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:32.38.0.255` | 3 | Magnitude of last voltage swell in phase L1 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:52.32.0.255` | 1 | Number of voltage sags in phase L2 | 2A/0M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:52.33.0.255` | 3 | Duration of last voltage sag in phase L2 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:52.34.0.255` | 3 | Magnitude of last voltage sag in phase L2 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:52.36.0.255` | 1 | Number of voltage swells in phase L2 | 2A/0M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:52.37.0.255` | 3 | Duration of last voltage swell in phase L2 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:52.38.0.255` | 3 | Magnitude of last voltage swell in phase L2 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:72.32.0.255` | 1 | Number of voltage sags in phase L3 | 2A/0M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:72.33.0.255` | 3 | Duration of last voltage sag in phase L3 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:72.34.0.255` | 3 | Magnitude of last voltage sag in phase L3 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:72.36.0.255` | 1 | Number of voltage swells in phase L3 | 2A/0M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:72.37.0.255` | 3 | Duration of last voltage swell in phase L3 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |
| `1-0:72.38.0.255` | 3 | Magnitude of last voltage swell in phase L3 | 3A/1M | PQ_EVENT | 无现有实现 | target PQ detector + domain/events | No PQ event counters/duration/magnitude |

## events+freeze

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `1-0:99.14.0.255` | 7 | Power Quality Profile | 8A/2M | PQ_PROFILE | 无现有实现 | target profile store + domain/events | No PQ profile/storage |

## events/freeze

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:96.10.1.255` | 1 | Profile status - Load profile with period 1 | 2A/0M | PROFILE_STATUS | 无现有实现 | target profile buffer | Profile status/header format not implemented |
| `0-0:96.10.2.255` | 1 | Profile status - Load profile with period 2 | 2A/0M | PROFILE_STATUS | 无现有实现 | target profile buffer | Profile status/header format not implemented |
| `0-0:96.10.4.255` | 1 | Power Quality Profile status | 2A/0M | PROFILE_STATUS | 无现有实现 | target profile buffer | Profile status/header format not implemented |
| `0-0:99.98.0.255` | 7 | Standard Event Log | 8A/2M | EVENT_LOG | domain 部分可复用 | target profile store + domain/events | IDIS event log format/capture mapping absent |
| `0-0:99.98.1.255` | 7 | Fraud Detection Log | 8A/2M | EVENT_LOG | domain 部分可复用 | target profile store + domain/events | IDIS event log format/capture mapping absent |
| `0-0:99.98.2.255` | 7 | Disconnector Control Log | 8A/2M | EVENT_LOG | domain 部分可复用 | target profile store + domain/events | IDIS event log format/capture mapping absent |
| `0-0:99.98.3.255` | 7 | M-Bus Event Log | 8A/2M | EVENT_LOG | domain 部分可复用 | target profile store + domain/events | IDIS event log format/capture mapping absent |
| `0-0:99.98.4.255` | 7 | Power Quality Log | 8A/2M | EVENT_LOG | domain 部分可复用 | target profile store + domain/events | IDIS event log format/capture mapping absent |
| `0-0:99.98.5.255` | 7 | Communication Log | 8A/2M | EVENT_LOG | domain 部分可复用 | target profile store + domain/events | IDIS event log format/capture mapping absent |
| `0-0:99.98.6.255` | 7 | Communication Details Log | 8A/2M | EVENT_LOG | domain 部分可复用 | target profile store + domain/events | IDIS event log format/capture mapping absent |
| `1-0:96.10.1.255` | 1 | Profile status - Power Quality Profile | 2A/0M | PROFILE_STATUS | 无现有实现 | target profile buffer | Profile status/header format not implemented |
| `1-0:99.97.0.255` | 7 | Power Failure Event Log | 8A/2M | EVENT_LOG | domain 部分可复用 | target profile store + domain/events | IDIS event log format/capture mapping absent |

## freeze

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:15.0.0.255` | 22 | End of billing period 1 scheduler | 4A/0M | SCHEDULER | domain 部分可复用 | target scheduler + script engine | Scheduler table/trigger mapping not implemented |
| `0-0:98.1.0.255` | 7 | Data of billing period 1 | 8A/2M | BILLING_PROFILE | domain 部分可复用 | target profile store + domain/freeze | IDIS profile format, capture dispatcher, selective access, compression absent |

## load_control

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:10.0.103.255` | 9 | Load Mgmt script table | 2A/1M | LOAD_SCRIPT | 无现有实现 | target script engine + domain/load_control | Remote execute must be denied; script/action list and M-Bus variants need storage |
| `0-0:10.0.106.255` | 9 | Disconnector script table | 2A/1M | LOAD_SCRIPT | 无现有实现 | target script engine + domain/load_control | Remote execute must be denied; script/action list and M-Bus variants need storage |
| `0-0:15.0.1.255` | 22 | Disconnect control scheduler | 4A/0M | SCHEDULER | domain 部分可复用 | target scheduler + script engine | Scheduler table/trigger mapping not implemented |
| `0-0:17.0.0.255` | 71 | Limiter | 11A/0M | LIMITER | domain 部分可复用 | target limiter state + domain/load_control | Limiter thresholds/actions not implemented |
| `0-0:96.3.10.255` | 70 | Disconnect control | 4A/2M | DISCONNECT | domain 部分可复用 | domain/load_control + target disconnect class | IC70 output/control state mapping, remote methods, mode semantics missing |
| `0-1:96.3.10.255` | 70 | Load Mgmt - Relay control 1 | 4A/2M | DISCONNECT | domain 部分可复用 | domain/load_control + target disconnect class | IC70 output/control state mapping, remote methods, mode semantics missing |
| `0-2:96.3.10.255` | 70 | Load Mgmt - Relay control 2 | 4A/2M | DISCONNECT | domain 部分可复用 | domain/load_control + target disconnect class | IC70 output/control state mapping, remote methods, mode semantics missing |

## m-bus

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:24.6.0.255` | 74 | M-Bus master port setup 1 | 2A/0M | MBUS_PORT | 无现有实现 | target M-Bus link + nd_mbus_link_t | No M-Bus transceiver/hardware |
| `0-1:10.0.106.255` | 9 | M-Bus Disconnector script table | 2A/1M | LOAD_SCRIPT | 无现有实现 | target script engine + domain/load_control | Remote execute must be denied; script/action list and M-Bus variants need storage |
| `0-1:10.0.111.255` | 9 | M-Bus function control script table | 2A/1M | FUNCTION_SCRIPT | 无现有实现 | target script engine + function-control state | Function list/activation status semantics not implemented |
| `0-1:11.0.1.255` | 11 | M-Bus Disconnect Control Special Days Table | 2A/0M | SPECIAL_DAYS | domain 部分可复用 | target tariff/load-control calendar state | Max 20 vs 30 entries; IDIS day_id mapping not implemented |
| `0-1:13.0.1.255` | 20 | M-Bus Disconnect Control Activity Calendar | 10A/1M | ACTIVITY_CALENDAR | domain 部分可复用 | target tariff/load-control calendar state | No passive table, week profile, or activate method; 4 calendar objects |
| `0-1:15.0.1.255` | 22 | M-Bus Disconnect control scheduler | 4A/0M | SCHEDULER | domain 部分可复用 | target scheduler + script engine | Scheduler table/trigger mapping not implemented |
| `0-1:15.0.7.255` | 22 | M-Bus function control scheduler | 4A/0M | SCHEDULER | domain 部分可复用 | target scheduler + script engine | Scheduler table/trigger mapping not implemented |
| `0-1:24.1.0.255` | 72 | M-Bus client channel 1 | 14A/8M | MBUS_CLIENT | 无现有实现 | target M-Bus client + components/protocol/mbus | No M-Bus hardware/protocol; 4 channels |
| `0-1:24.2.1.255` | 4 | M-Bus Value channel 1, instance 1 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.2.2.255` | 4 | M-Bus Value channel 1, instance 2 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.2.3.255` | 4 | M-Bus Value channel 1, instance 3 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.2.4.255` | 4 | M-Bus Value channel 1, instance 4 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.2.5.255` | 4 | M-Bus Value channel 1, instance 5 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.2.5.256` | 4 | M-Bus Value channel 1, instance 5 / OBIS with invalid field 256 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.2.6.255` | 4 | M-Bus Value channel 1, instance 6 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.2.6.256` | 4 | M-Bus Value channel 1, instance 6 / OBIS with invalid field 256 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.2.7.255` | 4 | M-Bus Value channel 1, instance 7 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.2.7.256` | 4 | M-Bus Value channel 1, instance 7 / OBIS with invalid field 256 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.2.8.255` | 4 | M-Bus Value channel 1, instance 8 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.2.8.256` | 4 | M-Bus Value channel 1, instance 8 / OBIS with invalid field 256 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-1:24.3.0.255` | 7 | M-Bus Master Load profile for channel 1 | 8A/2M | MBUS_PROFILE | 无现有实现 | target M-Bus profile + components/protocol/mbus | No M-Bus profile storage |
| `0-1:24.4.0.255` | 70 | M-Bus Master Disconnect control object 1 | 4A/2M | DISCONNECT | domain 部分可复用 | domain/load_control + target disconnect class | IC70 output/control state mapping, remote methods, mode semantics missing |
| `0-1:24.5.0.255` | 7 | M-Bus Master Control log object 1 | 8A/2M | MBUS_CONTROL_LOG | 无现有实现 | target M-Bus profile + components/protocol/mbus | No M-Bus control log |
| `0-1:24.6.0.255` | 74 | M-Bus master port setup 2 | 2A/0M | MBUS_PORT | 无现有实现 | target M-Bus link + nd_mbus_link_t | No M-Bus transceiver/hardware |
| `0-1:44.1.0.255` | 122 | M-Bus function control | 3A/1M | FUNCTION_CONTROL | 无现有实现 | target function-control state | Function list/activation status and capture gates absent |
| `0-1:96.1.0.255` | 1 | M-Bus Device ID 1 channel 1 | 2A/0M | MBUS_DEVICE_ID | 无现有实现 | target M-Bus client | No M-Bus hardware/protocol |
| `0-1:96.1.1.255` | 1 | M-Bus Device ID 2 channel 1 | 2A/0M | MBUS_DEVICE_ID | 无现有实现 | target M-Bus client | No M-Bus hardware/protocol |
| `0-1:96.10.3.255` | 1 | Profile status for M-Bus Master Load profile 1 | 2A/0M | PROFILE_STATUS | 无现有实现 | target profile buffer | Profile status/header format not implemented |
| `0-1:96.11.4.255` | 1 | Event Objects - M-Bus Master Control logs 1 | 2A/0M | EVENT_OBJECT | domain 部分可复用 | target event engine + domain/events | No event code mapping or event object state |
| `0-2:24.1.0.255` | 72 | M-Bus client channel 2 | 14A/8M | MBUS_CLIENT | 无现有实现 | target M-Bus client + components/protocol/mbus | No M-Bus hardware/protocol; 4 channels |
| `0-2:24.2.1.255` | 4 | M-Bus Value channel 2, instance 1 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-2:24.2.2.255` | 4 | M-Bus Value channel 2, instance 2 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-2:24.2.3.255` | 4 | M-Bus Value channel 2, instance 3 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-2:24.2.4.255` | 4 | M-Bus Value channel 2, instance 4 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-2:24.2.5.255` | 4 | M-Bus Value channel 2, instance 5 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-2:24.2.6.255` | 4 | M-Bus Value channel 2, instance 6 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-2:24.2.7.255` | 4 | M-Bus Value channel 2, instance 7 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-2:24.2.8.255` | 4 | M-Bus Value channel 2, instance 8 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-2:24.3.0.255` | 7 | M-Bus Master Load profile for channel 2 | 8A/2M | MBUS_PROFILE | 无现有实现 | target M-Bus profile + components/protocol/mbus | No M-Bus profile storage |
| `0-2:24.4.0.255` | 70 | M-Bus Master Disconnect control object 2 | 4A/2M | DISCONNECT | domain 部分可复用 | domain/load_control + target disconnect class | IC70 output/control state mapping, remote methods, mode semantics missing |
| `0-2:24.5.0.255` | 7 | M-Bus Master Control log object 2 | 8A/2M | MBUS_CONTROL_LOG | 无现有实现 | target M-Bus profile + components/protocol/mbus | No M-Bus control log |
| `0-2:96.1.0.255` | 1 | M-Bus Device ID 1 channel 2 | 2A/0M | MBUS_DEVICE_ID | 无现有实现 | target M-Bus client | No M-Bus hardware/protocol |
| `0-2:96.1.1.255` | 1 | M-Bus Device ID 2 channel 2 | 2A/0M | MBUS_DEVICE_ID | 无现有实现 | target M-Bus client | No M-Bus hardware/protocol |
| `0-2:96.10.3.255` | 1 | Profile status for M-Bus Master Load profile 2 | 2A/0M | PROFILE_STATUS | 无现有实现 | target profile buffer | Profile status/header format not implemented |
| `0-2:96.11.4.255` | 1 | Event Objects - M-Bus Master Control logs 2 | 2A/0M | EVENT_OBJECT | domain 部分可复用 | target event engine + domain/events | No event code mapping or event object state |
| `0-3:24.1.0.255` | 72 | M-Bus client channel 3 | 14A/8M | MBUS_CLIENT | 无现有实现 | target M-Bus client + components/protocol/mbus | No M-Bus hardware/protocol; 4 channels |
| `0-3:24.2.1.255` | 4 | M-Bus Value channel 3, instance 1 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-3:24.2.2.255` | 4 | M-Bus Value channel 3, instance 2 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-3:24.2.3.255` | 4 | M-Bus Value channel 3, instance 3 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-3:24.2.4.255` | 4 | M-Bus Value channel 3, instance 4 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-3:24.2.5.255` | 4 | M-Bus Value channel 3, instance 5 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-3:24.2.6.255` | 4 | M-Bus Value channel 3, instance 6 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-3:24.2.7.255` | 4 | M-Bus Value channel 3, instance 7 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-3:24.2.8.255` | 4 | M-Bus Value channel 3, instance 8 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-3:24.3.0.255` | 7 | M-Bus Master Load profile for channel 3 | 8A/2M | MBUS_PROFILE | 无现有实现 | target M-Bus profile + components/protocol/mbus | No M-Bus profile storage |
| `0-3:24.4.0.255` | 70 | M-Bus Master Disconnect control object 3 | 4A/2M | DISCONNECT | domain 部分可复用 | domain/load_control + target disconnect class | IC70 output/control state mapping, remote methods, mode semantics missing |
| `0-3:24.5.0.255` | 7 | M-Bus Master Control log object 3 | 8A/2M | MBUS_CONTROL_LOG | 无现有实现 | target M-Bus profile + components/protocol/mbus | No M-Bus control log |
| `0-3:96.1.0.255` | 1 | M-Bus Device ID 1 channel 3 | 2A/0M | MBUS_DEVICE_ID | 无现有实现 | target M-Bus client | No M-Bus hardware/protocol |
| `0-3:96.1.1.255` | 1 | M-Bus Device ID 2 channel 3 | 2A/0M | MBUS_DEVICE_ID | 无现有实现 | target M-Bus client | No M-Bus hardware/protocol |
| `0-3:96.10.3.255` | 1 | Profile status for M-Bus Master Load profile 3 | 2A/0M | PROFILE_STATUS | 无现有实现 | target profile buffer | Profile status/header format not implemented |
| `0-3:96.11.4.255` | 1 | Event Objects - M-Bus Master Control logs 3 | 2A/0M | EVENT_OBJECT | domain 部分可复用 | target event engine + domain/events | No event code mapping or event object state |
| `0-4:24.1.0.255` | 72 | M-Bus client channel 4 | 14A/8M | MBUS_CLIENT | 无现有实现 | target M-Bus client + components/protocol/mbus | No M-Bus hardware/protocol; 4 channels |
| `0-4:24.2.1.255` | 4 | M-Bus Value channel 4, instance 1 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-4:24.2.2.255` | 4 | M-Bus Value channel 4, instance 2 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-4:24.2.3.255` | 4 | M-Bus Value channel 4, instance 3 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-4:24.2.4.255` | 4 | M-Bus Value channel 4, instance 4 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-4:24.2.5.255` | 4 | M-Bus Value channel 4, instance 5 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-4:24.2.6.255` | 4 | M-Bus Value channel 4, instance 6 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-4:24.2.7.255` | 4 | M-Bus Value channel 4, instance 7 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-4:24.2.8.255` | 4 | M-Bus Value channel 4, instance 8 | 5A/1M | MBUS_VALUE | 无现有实现 | target M-Bus client + domain/metering | No M-Bus values; VIF/VIFE conversion absent |
| `0-4:24.3.0.255` | 7 | M-Bus Master Load profile for channel 4 | 8A/2M | MBUS_PROFILE | 无现有实现 | target M-Bus profile + components/protocol/mbus | No M-Bus profile storage |
| `0-4:24.4.0.255` | 70 | M-Bus Master Disconnect control object 4 | 4A/2M | DISCONNECT | domain 部分可复用 | domain/load_control + target disconnect class | IC70 output/control state mapping, remote methods, mode semantics missing |
| `0-4:24.5.0.255` | 7 | M-Bus Master Control log object 4 | 8A/2M | MBUS_CONTROL_LOG | 无现有实现 | target M-Bus profile + components/protocol/mbus | No M-Bus control log |
| `0-4:96.1.0.255` | 1 | M-Bus Device ID 1 channel 4 | 2A/0M | MBUS_DEVICE_ID | 无现有实现 | target M-Bus client | No M-Bus hardware/protocol |
| `0-4:96.1.1.255` | 1 | M-Bus Device ID 2 channel 4 | 2A/0M | MBUS_DEVICE_ID | 无现有实现 | target M-Bus client | No M-Bus hardware/protocol |
| `0-4:96.10.3.255` | 1 | Profile status for M-Bus Master Load profile 4 | 2A/0M | PROFILE_STATUS | 无现有实现 | target profile buffer | Profile status/header format not implemented |
| `0-4:96.11.4.255` | 1 | Event Objects - M-Bus Master Control logs 4 | 2A/0M | EVENT_OBJECT | domain 部分可复用 | target event engine + domain/events | No event code mapping or event object state |

## metering

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `1-0:0.8.2.255` | 3 | Measurement Period 3 for Instantaneous values | 3A/1M | METER_CONST | domain 可复用 | domain/metering | No writable meter constant object |
| `1-0:1.8.0.255` | 3 | Active energy import (+A) | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:1.8.1.255` | 3 | Active energy import (+A) rate 1 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:1.8.2.255` | 3 | Active energy import (+A) rate 2 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:1.8.3.255` | 3 | Active energy import (+A) rate 3 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:1.8.4.255` | 3 | Active energy import (+A) rate 4 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:10.8.0.255` | 3 | Apparent energy export (-VA) | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:10.8.1.255` | 3 | Apparent energy export (-VA) rate 1 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:10.8.2.255` | 3 | Apparent energy export (-VA) rate 2 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:10.8.3.255` | 3 | Apparent energy export (-VA) rate 3 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:10.8.4.255` | 3 | Apparent energy export (-VA) rate 4 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:15.8.0.255` | 3 | Active energy (|+A|+|-A|) / Active energy (|+A|+|-A|) Combined total | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:15.8.1.255` | 3 | Active energy Combined total (|+A|+|-A|) rate 1 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:15.8.2.255` | 3 | Active energy Combined total (|+A|+|-A|) rate 2 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:15.8.3.255` | 3 | Active energy Combined total (|+A|+|-A|) rate 3 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:15.8.4.255` | 3 | Active energy Combined total (|+A|+|-A|) rate 4 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:16.8.0.255` | 3 | Active energy (|+A|-|-A|) / Active energy (|+A|-|-A|) Combined total | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:2.8.0.255` | 3 | Active energy export (−A) | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:2.8.1.255` | 3 | Active energy export (−A) rate 1 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:2.8.2.255` | 3 | Active energy export (−A) rate 2 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:2.8.3.255` | 3 | Active energy export (−A) rate 3 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:2.8.4.255` | 3 | Active energy export (−A) rate 4 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:3.8.0.255` | 3 | Reactive energy import (+R) / Reactive energy import (+R) (QI+QII) | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:3.8.1.255` | 3 | Reactive energy (+R) rate 1 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:3.8.2.255` | 3 | Reactive energy (+R) rate 2 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:3.8.3.255` | 3 | Reactive energy (+R) rate 3 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:3.8.4.255` | 3 | Reactive energy (+R) rate 4 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:4.8.0.255` | 3 | Reactive energy export (-R) / Reactive energy export (-R) (QIII+QIV) | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:4.8.1.255` | 3 | Reactive energy (-R) rate 1 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:4.8.2.255` | 3 | Reactive energy (-R) rate 2 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:4.8.3.255` | 3 | Reactive energy (-R) rate 3 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:4.8.4.255` | 3 | Reactive energy (-R) rate 4 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:5.8.0.255` | 3 | Reactive energy QI (+Ri) | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:5.8.1.255` | 3 | Reactive energy (QI) rate 1 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:5.8.2.255` | 3 | Reactive energy (QI) rate 2 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:5.8.3.255` | 3 | Reactive energy (QI) rate 3 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:5.8.4.255` | 3 | Reactive energy (QI) rate 4 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:6.8.0.255` | 3 | Reactive energy QII (+Rc) | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:6.8.1.255` | 3 | Reactive energy (QII) rate 1 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:6.8.2.255` | 3 | Reactive energy (QII) rate 2 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:6.8.3.255` | 3 | Reactive energy (QII) rate 3 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:6.8.4.255` | 3 | Reactive energy (QII) rate 4 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:7.8.0.255` | 3 | Reactive energy QIII (-Ri) | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:7.8.1.255` | 3 | Reactive energy (QIII) rate 1 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:7.8.2.255` | 3 | Reactive energy (QIII) rate 2 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:7.8.3.255` | 3 | Reactive energy (QIII) rate 3 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:7.8.4.255` | 3 | Reactive energy (QIII) rate 4 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:8.8.0.255` | 3 | Reactive energy QIV (-Rc) | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:8.8.1.255` | 3 | Reactive energy (QIV) rate 1 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:8.8.2.255` | 3 | Reactive energy (QIV) rate 2 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:8.8.3.255` | 3 | Reactive energy (QIV) rate 3 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:8.8.4.255` | 3 | Reactive energy (QIV) rate 4 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:9.8.0.255` | 3 | Apparent energy import (+VA) | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:9.8.1.255` | 3 | Apparent energy import (+VA) rate 1 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:9.8.2.255` | 3 | Apparent energy import (+VA) rate 2 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:9.8.3.255` | 3 | Apparent energy import (+VA) rate 3 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |
| `1-0:9.8.4.255` | 3 | Apparent energy import (+VA) rate 4 | 3A/1M | ENERGY | domain 可复用 | domain/metering + target register class | Combined/phase mapping and IDIS scaler units need table; legacy adapter imports mbase control block |

## metering+freeze

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `1-0:99.1.0.255` | 7 | Load profile with period 1 / Load profile with period 1 i.e. General Load Profile | 8A/2M | LOAD_PROFILE | domain 部分可复用 | target profile store + domain/metering + domain/freeze | IDIS profile format/capture dispatcher/selective access absent |
| `1-0:99.2.0.255` | 7 | Load profile with period 2 / Load profile with period 2 i.e. Daily Values Profile | 8A/2M | LOAD_PROFILE | domain 部分可复用 | target profile store + domain/metering + domain/freeze | IDIS profile format/capture dispatcher/selective access absent |

## metering+load_control

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `1-0:31.4.0.255` | 21/5 | Supervision monitor 1 - Fuse supervision L1 / Sliding Average current L1 (for fuse supervision) | 13A/2M | FUSE | 被冲突阻塞 | domain/events + domain/metering/demand (conflict) | Hard blocker C1; no class assignment |
| `1-0:51.4.0.255` | 21/5 | Supervision monitor 2 - Fuse supervision L2 / Sliding Average current L2 (for fuse supervision) | 13A/2M | FUSE | 被冲突阻塞 | domain/events + domain/metering/demand (conflict) | Hard blocker C1; no class assignment |
| `1-0:71.4.0.255` | 21/5 | Supervision monitor 3 - Fuse supervision L3 / Sliding Average current L3 (for fuse supervision) | 13A/2M | FUSE | 被冲突阻塞 | domain/events + domain/metering/demand (conflict) | Hard blocker C1; no class assignment |

## metering.demand

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `1-0:1.24.0.255` | 5 | Average Import Power (+A) / Average Instantaneous Import Power (+A) | 9A/2M | AVG_MEASUREMENT | domain 部分可复用 | target measurement adapter | Only active power average; no voltage/current/average per phase |
| `1-0:1.4.0.255` | 5 | Demand Register 1 - Active energy import (+A) | 9A/2M | DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | No last average/status/capture time/period API; reset/next_period semantics missing |
| `1-0:1.5.0.255` | 4 | Last Average Demand Register 1 - Active energy import (+A) | 5A/1M | LAST_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Last average value/capture_time not stored |
| `1-0:10.4.0.255` | 5 | Demand Register 6 - Apparent energy export (-VA) | 9A/2M | DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | No last average/status/capture time/period API; reset/next_period semantics missing |
| `1-0:10.5.0.255` | 4 | Last Average Demand Register 6 - Apparent energy export (-VA) | 5A/1M | LAST_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Last average value/capture_time not stored |
| `1-0:2.4.0.255` | 5 | Demand Register 2 - Active energy export (−A) | 9A/2M | DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | No last average/status/capture time/period API; reset/next_period semantics missing |
| `1-0:2.5.0.255` | 4 | Last Average Demand Register 2 - Active energy export (−A) | 5A/1M | LAST_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Last average value/capture_time not stored |
| `1-0:3.4.0.255` | 5 | Demand Register 3 - Reactive energy import (+R) | 9A/2M | DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | No last average/status/capture time/period API; reset/next_period semantics missing |
| `1-0:3.5.0.255` | 4 | Last Average Demand Register 3 - Reactive energy import (+R) | 5A/1M | LAST_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Last average value/capture_time not stored |
| `1-0:4.4.0.255` | 5 | Demand Register 4 - Reactive energy export (-R) | 9A/2M | DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | No last average/status/capture time/period API; reset/next_period semantics missing |
| `1-0:4.5.0.255` | 4 | Last Average Demand Register 4 - Reactive energy export (-R) | 5A/1M | LAST_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Last average value/capture_time not stored |
| `1-0:9.4.0.255` | 5 | Demand Register 5 - Apparent energy import (+VA) | 9A/2M | DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | No last average/status/capture time/period API; reset/next_period semantics missing |
| `1-0:9.5.0.255` | 4 | Last Average Demand Register 5 - Apparent energy import (+VA) | 5A/1M | LAST_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Last average value/capture_time not stored |

## metering.demand+freeze

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `1-0:1.6.0.255` | 4 | Maximum Demand Register 1 - Active energy import (+A) | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:1.6.1.255` | 4 | Maximum Demand Register 2 - Active energy import (+A) - rate 1 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:1.6.2.255` | 4 | Maximum Demand Register 3 - Active energy import (+A) - rate 2 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:1.6.3.255` | 4 | Maximum Demand Register 4 - Active energy import (+A) - rate 3 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:1.6.4.255` | 4 | Maximum Demand Register 5 - Active energy import (+A) - rate 4 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:10.6.0.255` | 4 | Maximum Demand Register 26 - Apparent energy export (-VA) | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:10.6.1.255` | 4 | Maximum Demand Register 27 - Apparent energy export (-VA) - rate 1 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:10.6.2.255` | 4 | Maximum Demand Register 28 - Apparent energy export (-VA) - rate 2 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:10.6.3.255` | 4 | Maximum Demand Register 29 - Apparent energy export (-VA) - rate 3 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:10.6.4.255` | 4 | Maximum Demand Register 30 - Apparent energy export (-VA) - rate 4 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:2.6.0.255` | 4 | Maximum Demand Register 6 - Active energy export (−A) / Maximum Demand Register 6 - Active energy export (-A) | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:2.6.1.255` | 4 | Maximum Demand Register 7 - Active energy export (−A) - rate 1 / Maximum Demand Register 7 - Active energy export (-A) - rate 1 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:2.6.2.255` | 4 | Maximum Demand Register 8 - Active energy export (−A) - rate 2 / Maximum Demand Register 8 - Active energy export (-A) - rate 2 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:2.6.3.255` | 4 | Maximum Demand Register 9 - Active energy export (−A) - rate 3 / Maximum Demand Register 9 - Active energy export (-A) - rate 3 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:2.6.4.255` | 4 | Maximum Demand Register 10 - Active energy export (−A) - rate 4 / Maximum Demand Register 10 - Active energy export (-A) - rate 4 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:3.6.0.255` | 4 | Maximum Demand Register 11 - Reactive energy import (+R) | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:3.6.1.255` | 4 | Maximum Demand Register 12 - Reactive energy import (+R) - rate 1 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:3.6.2.255` | 4 | Maximum Demand Register 13 - Reactive energy import (+R) - rate 2 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:3.6.3.255` | 4 | Maximum Demand Register 14 - Reactive energy import (+R) - rate 3 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:3.6.4.255` | 4 | Maximum Demand Register 15 - Reactive energy import (+R) - rate 4 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:4.6.0.255` | 4 | Maximum Demand Register 16 - Reactive energy export (-R) | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:4.6.1.255` | 4 | Maximum Demand Register 17 - Reactive energy export (-R) - rate 1 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:4.6.2.255` | 4 | Maximum Demand Register 18 - Reactive energy export (-R) - rate 2 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:4.6.3.255` | 4 | Maximum Demand Register 19 - Reactive energy export (-R) - rate 3 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:4.6.4.255` | 4 | Maximum Demand Register 20 - Reactive energy export (-R) - rate 4 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:9.6.0.255` | 4 | Maximum Demand Register 21 - Apparent energy import (+VA) | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:9.6.1.255` | 4 | Maximum Demand Register 22 - Apparent energy import (+VA) - rate 1 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:9.6.2.255` | 4 | Maximum Demand Register 23 - Apparent energy import (+VA) - rate 2 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:9.6.3.255` | 4 | Maximum Demand Register 24 - Apparent energy import (+VA) - rate 3 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |
| `1-0:9.6.4.255` | 4 | Maximum Demand Register 25 - Apparent energy import (+VA) - rate 4 | 5A/1M | MAX_DEMAND | domain 部分可复用 | domain/metering/demand + target demand class | Max value/capture_time/status not stored |

## metering.measurement

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `1-0:1.7.0.255` | 3 | Instantaneous active import power (+A) | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:10.7.0.255` | 3 | Instantaneous apparent export power (-VA) | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:13.3.0.255` | 4 | Minimum Power factor (+A/+VA) | 5A/1M | POWER_FACTOR | 无现有实现 | target measurement adapter | No min/last power-factor state |
| `1-0:13.5.0.255` | 4 | Last Average Power factor (+A/+VA) | 5A/1M | POWER_FACTOR | 无现有实现 | target measurement adapter | No min/last power-factor state |
| `1-0:13.7.0.255` | 3 | Instantaneous Power factor (+A/+VA) | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:14.7.0.255` | 3 | Instantaneous net frequency; any phase | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:15.24.0.255` | 5 | Average Total Power (|+A|+|-A|) / Average Instantaneous Total Power (|+A|+|-A|) | 9A/2M | AVG_MEASUREMENT | domain 部分可复用 | target measurement adapter | Only active power average; no voltage/current/average per phase |
| `1-0:15.7.0.255` | 3 | Instantaneous active power (|+A|+|-A|) | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:16.24.0.255` | 5 | Average Net Power (|+A|-|-A|) / Average Instantaneous Net Power (|+A|-|-A|) | 9A/2M | AVG_MEASUREMENT | domain 部分可复用 | target measurement adapter | Only active power average; no voltage/current/average per phase |
| `1-0:2.7.0.255` | 3 | Instantaneous active export power (-A) | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:3.7.0.255` | 3 | Instantaneous reactive import power (+R) | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:31.24.0.255` | 3 | Average current L1 | 3A/1M | AVG_MEASUREMENT | domain 部分可复用 | target measurement adapter | Only active power average; no voltage/current/average per phase |
| `1-0:31.7.0.255` | 3 | Instantaneous current L1 | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:32.24.0.255` | 3 | Average voltage L1 | 3A/1M | AVG_MEASUREMENT | domain 部分可复用 | target measurement adapter | Only active power average; no voltage/current/average per phase |
| `1-0:32.7.0.255` | 3 | Instantaneous voltage L1 | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:4.7.0.255` | 3 | Instantaneous reactive export power (-R) | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:51.24.0.255` | 3 | Average current L2 | 3A/1M | AVG_MEASUREMENT | domain 部分可复用 | target measurement adapter | Only active power average; no voltage/current/average per phase |
| `1-0:51.7.0.255` | 3 | Instantaneous current L2 | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:52.24.0.255` | 3 | Average voltage L2 | 3A/1M | AVG_MEASUREMENT | domain 部分可复用 | target measurement adapter | Only active power average; no voltage/current/average per phase |
| `1-0:52.7.0.255` | 3 | Instantaneous voltage L2 | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:71.24.0.255` | 3 | Average current L3 | 3A/1M | AVG_MEASUREMENT | domain 部分可复用 | target measurement adapter | Only active power average; no voltage/current/average per phase |
| `1-0:71.7.0.255` | 3 | Instantaneous current L3 | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:72.24.0.255` | 3 | Average voltage L3 | 3A/1M | AVG_MEASUREMENT | domain 部分可复用 | target measurement adapter | Only active power average; no voltage/current/average per phase |
| `1-0:72.7.0.255` | 3 | Instantaneous voltage L3 | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:9.7.0.255` | 3 | Instantaneous apparent import power (+VA) | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |
| `1-0:90.7.0.255` | 3 | Instantaneous current (sum over all phases) | 3A/1M | INSTANTANEOUS | domain 部分可复用 | target measurement adapter + board RN8209 | No domain measurement API; single-phase only; no L2/L3; signed/quadrant/scaler mapping incomplete |

## network

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:2.0.0.255` | 27 | Modem configuration | 4A/0M | MODEM | 无现有实现 | target modem config | No modem hardware/driver |
| `0-0:2.1.0.255` | 29 | Auto connect | 6A/1M | AUTO_CONNECT | 无现有实现 | target auto-connect state + nd_ip_port | No IP stack; modes 101..104 undefined in code |
| `0-0:2.2.0.255` | 28 | Auto answer | 7A/0M | AUTO_ANSWER | 无现有实现 | target auto-answer state | No modem hardware/driver |
| `0-0:2.2.1.255` | 29 | Auto connect (IP profile 8.3 typo) | 6A/1M | AUTO_CONNECT | 无现有实现 | target auto-connect state + nd_ip_port | No IP stack; modes 101..104 undefined in code |
| `0-0:25.0.0.255` | 41 | TCP-UDP setup | 6A/0M | TCP_UDP | 无现有实现 | target IP config + nd_ip_port | No IP stack |
| `0-0:25.1.0.255` | 42 | IPv4 setup | 10A/3M | IPV4 | 无现有实现 | target IPv4 config + nd_ip_port | No IPv4 stack; method mapping undefined |
| `0-0:25.2.0.255` | 43 | MAC address setup M-E|M-G3 M-E|M-G3 | 2A/0M | MAC | 无现有实现 | target board MAC + nd_ip_port | No MAC/PHY hardware |
| `0-0:25.3.0.255` | 44 | PPP setup | 5A/0M | PPP | 无现有实现 | target PPP config + nd_ip_port | No PPP stack |
| `0-0:25.4.0.255` | 45 | GPRS modem setup | 4A/0M | GPRS | 无现有实现 | target GPRS config + nd_ip_port | No GPRS hardware |
| `0-0:25.6.0.255` | 47 | GSM Diagonstic / GSM diagnostic | 8A/0M | GSM | 无现有实现 | target GSM diagnostic + nd_ip_port | No GSM hardware |
| `0-0:25.7.0.255` | 48 | IPv6 setup | 10A/2M | IPV6 | 无现有实现 | target IPv6 config + nd_ip_port | No IPv6/G3 6LoWPAN stack |
| `0-0:29.0.0.255` | 90 | G3-PLC MAC layer counters | 10A/1M | G3_COUNTERS | 无现有实现 | target G3 MAC counters | No G3 hardware/stack |
| `0-0:29.1.0.255` | 91 | G3-PLC MAC setup | 22A/1M | G3_MAC | 无现有实现 | target G3 MAC config | No G3 hardware/stack |
| `0-0:29.2.0.255` | 92 | G3-PLC MAC 6LoWPAN adaptation layer setup | 19A/0M | G3_ADP | 无现有实现 | target G3 6LoWPAN config | No G3 hardware/stack |

## product

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:42.0.0.255` | 1 | COSEM logical device name | 2A/0M | LDN | 无现有实现 | target product config | No LDN record |
| `0-0:96.1.0.255` | 1 | Device ID 1, manufacturing number | 2A/0M | DEVICE_ID | 无现有实现 | target product config | No device ID manufacturing record |
| `0-0:96.1.1.255` | 1 | Device ID 2 | 2A/0M | DEVICE_ID | 无现有实现 | target product config | No device ID manufacturing record |
| `0-0:96.1.2.255` | 1 | Device ID 3 | 2A/0M | DEVICE_ID | 无现有实现 | target product config | No device ID manufacturing record |
| `0-0:96.1.3.255` | 1 | Device ID 4 | 2A/0M | DEVICE_ID | 无现有实现 | target product config | No device ID manufacturing record |
| `0-0:96.1.4.255` | 1 | Device ID 5 | 2A/0M | DEVICE_ID | 无现有实现 | target product config | No device ID manufacturing record |
| `0-0:96.1.5.255` | 1 | Device ID 6, IDIS certification number / Device ID 6: IDIS certification number | 2A/0M | DEVICE_ID | 无现有实现 | target product config | No device ID manufacturing record |

## protocol.function

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:10.0.111.255` | 9,19 | IDIS function control script table | 2A/1M | FUNCTION_SCRIPT | 无现有实现 | target script engine + function-control state | Function list/activation status semantics not implemented |
| `0-0:15.0.7.255` | 22 | IDIS function control scheduler | 4A/0M | SCHEDULER | domain 部分可复用 | target scheduler + script engine | Scheduler table/trigger mapping not implemented |
| `0-0:44.1.0.255` | 122 | IDIS function control | 3A/1M | FUNCTION_CONTROL | 无现有实现 | target function-control state | Function list/activation status and capture gates absent |

## protocol.link

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:20.0.0.255` | 19 | IEC local port setup - IEC Optical port | 9A/0M | LOCAL_PORT | 无现有实现 | target local port config + nd_dlms_link | Passwords/P1/P2/P3 and IEC handshake not implemented |
| `0-0:22.0.0.255` | 23 | IEC HDLC setup - HDLC Optical port | 9A/0M | HDLC_SETUP | 无现有实现 | target HDLC config + nd_dlms_link | HDLC link not implemented |
| `0-1:20.0.0.255` | 19 | IEC local port setup - consumer information interface | 9A/0M | LOCAL_PORT | 无现有实现 | target local port config + nd_dlms_link | Passwords/P1/P2/P3 and IEC handshake not implemented |
| `0-1:22.0.0.255` | 23 | IEC HDLC setup - Consumer Information Interface | 9A/0M | HDLC_SETUP | 无现有实现 | target HDLC config + nd_dlms_link | HDLC link not implemented |

## protocol.push

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:10.0.108.255` | 9 | Push script table | 2A/1M | PUSH_SCRIPT | 无现有实现 | target script engine + push engine | No Push object or Data Notification path |
| `0-0:25.9.0.255` | 40 | Push setup - On Connectivity | 11A/1M | PUSH | 无现有实现 | target push engine | Push object, destination encoding, windows/retries, Data Notification absent |
| `0-1:15.0.4.255` | 22 | Push action scheduler - Interval_1 | 4A/0M | PUSH_SCHEDULER | 无现有实现 | target scheduler + push engine | Push scheduler interval semantics missing |
| `0-1:25.9.0.255` | 40 | Push setup - Interval_1 | 11A/1M | PUSH | 无现有实现 | target push engine | Push object, destination encoding, windows/retries, Data Notification absent |
| `0-2:15.0.4.255` | 22 | Push action scheduler - Interval_2 | 4A/0M | PUSH_SCHEDULER | 无现有实现 | target scheduler + push engine | Push scheduler interval semantics missing |
| `0-2:25.9.0.255` | 40 | Push setup - Interval_2 | 11A/1M | PUSH | 无现有实现 | target push engine | Push object, destination encoding, windows/retries, Data Notification absent |
| `0-3:15.0.4.255` | 22 | Push action scheduler - Interval_3 | 4A/0M | PUSH_SCHEDULER | 无现有实现 | target scheduler + push engine | Push scheduler interval semantics missing |
| `0-3:25.9.0.255` | 40 | Push setup - Interval_3 | 11A/1M | PUSH | 无现有实现 | target push engine | Push object, destination encoding, windows/retries, Data Notification absent |
| `0-4:15.0.4.255` | 22 | Push action scheduler - Consumer Information | 4A/0M | PUSH_SCHEDULER | 无现有实现 | target scheduler + push engine | Push scheduler interval semantics missing |
| `0-4:25.9.0.255` | 40 | Push setup - On Alarm | 11A/1M | PUSH | 无现有实现 | target push engine | Push object, destination encoding, windows/retries, Data Notification absent |
| `0-5:25.9.0.255` | 40 | Push setup - On Power down | 11A/1M | PUSH | 无现有实现 | target push engine | Push object, destination encoding, windows/retries, Data Notification absent |
| `0-6:25.9.0.255` | 40 | Push setup - Consumer Information | 11A/1M | PUSH | 无现有实现 | target push engine | Push object, destination encoding, windows/retries, Data Notification absent |
| `0-7:25.9.0.255` | 40 | Push setup - On Installation | 11A/1M | PUSH | 无现有实现 | target push engine | Push object, destination encoding, windows/retries, Data Notification absent |

## security

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:43.0.0.255` | 64 | Security setup | 6A/8M | SECURITY_SETUP | 无现有实现 | components/protocol/dlms security + target security class | No DLMS security association, key transfer, certificates |
| `0-0:43.0.1.255` | 64 | Security setup - Consumer Information | 5A/2M | SECURITY_SETUP | 无现有实现 | components/protocol/dlms security + target security class | No DLMS security association, key transfer, certificates |
| `0-0:43.1.0.255` | 1 | Security - Receive frame counter - unicast key | 2A/0M | SECURITY_COUNTER | 无现有实现 | components/protocol/dlms security + target persistence | No DLMS security runtime |
| `0-0:43.1.1.255` | 1 | Security - Receive frame counter - broadcast key | 2A/0M | SECURITY_COUNTER | 无现有实现 | components/protocol/dlms security + target persistence | No DLMS security runtime |

## tariff

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:10.0.1.255` | 9 | Predefined Scripts - MDI reset / end of billing period | 2A/1M | TARIFF_SCRIPT | 无现有实现 | target script engine + domain/tariff | Script table storage and validation absent; MDI reset action list unresolved |
| `0-0:10.0.100.255` | 9 | Tariffication script table | 2A/1M | TARIFF_SCRIPT | 无现有实现 | target script engine + domain/tariff | Script table storage and validation absent; MDI reset action list unresolved |
| `0-0:11.0.0.255` | 11 | Special Days Table | 2A/0M | SPECIAL_DAYS | domain 部分可复用 | target tariff/load-control calendar state | Max 20 vs 30 entries; IDIS day_id mapping not implemented |
| `0-0:11.0.1.255` | 11 | Disconnect Control Special Days Table | 2A/0M | SPECIAL_DAYS | domain 部分可复用 | target tariff/load-control calendar state | Max 20 vs 30 entries; IDIS day_id mapping not implemented |
| `0-0:11.0.2.255` | 11 | Load Mgmt Special Days Table | 2A/0M | SPECIAL_DAYS | domain 部分可复用 | target tariff/load-control calendar state | Max 20 vs 30 entries; IDIS day_id mapping not implemented |
| `0-0:13.0.0.255` | 20 | Activity Calendar | 10A/1M | ACTIVITY_CALENDAR | domain 部分可复用 | target tariff/load-control calendar state | No passive table, week profile, or activate method; 4 calendar objects |
| `0-0:13.0.1.255` | 20 | Disconnect Control Activity Calendar | 10A/1M | ACTIVITY_CALENDAR | domain 部分可复用 | target tariff/load-control calendar state | No passive table, week profile, or activate method; 4 calendar objects |
| `0-0:13.0.2.255` | 20 | Load Mgmt Activity Calendar | 10A/1M | ACTIVITY_CALENDAR | domain 部分可复用 | target tariff/load-control calendar state | No passive table, week profile, or activate method; 4 calendar objects |
| `0-0:14.0.1.255` | 6 | Register activation - Energy | 4A/0M | REGISTER_ACTIVATION | 无现有实现 | target tariff/register activation state | No assignment/mask state or add/remove mask methods |
| `0-0:14.0.2.255` | 6 | Register activation - Maximum Demand | 4A/0M | REGISTER_ACTIVATION | 无现有实现 | target tariff/register activation state | No assignment/mask state or add/remove mask methods |
| `0-0:96.14.0.255` | 1 | Currently active energy tariff | 2A/0M | ACTIVE_TARIFF | domain 可复用 | target tariff state + domain/tariff | No IDIS active tariff cache/wiring |

## upgrade

| OBIS | IC | 对象 | 成员 | 链路模板 | 状态 | 数据/状态所有者 | 主要缺口 |
|---|---|---|---|---|---|---|---|
| `0-0:10.0.107.255` | 9 | Predefined Scripts - Image activation | 2A/1M | IMAGE_SCRIPT | 无现有实现 | target script engine + image transfer | Image activation action list missing from IDIS object model |
| `0-0:15.0.2.255` | 22 | Image transfer activation scheduler | 4A/0M | SCHEDULER | domain 部分可复用 | target scheduler + script engine | Scheduler table/trigger mapping not implemented |
| `0-0:44.0.0.255` | 18 | Image transfer | 7A/4M | IMAGE | 无现有实现 | target image transfer | No IDIS image transfer object; deferred |
| `1-0:0.2.0.255` | 1 | Active firmware identifier / Active firmware version | 2A/0M | FIRMWARE | 无现有实现 | target upgrade/bootloader | Firmware version/signature mapping absent |
| `1-0:0.2.8.255` | 1 | Active firmware signature / Active firmware version signature | 2A/0M | FIRMWARE | 无现有实现 | target upgrade/bootloader | Firmware version/signature mapping absent |
| `1-1:0.2.0.255` | 1 | Active firmware identifier 1 | 2A/0M | FIRMWARE | 无现有实现 | target upgrade/bootloader | Firmware version/signature mapping absent |
| `1-1:0.2.8.255` | 1 | Active firmware signature 1 | 2A/0M | FIRMWARE | 无现有实现 | target upgrade/bootloader | Firmware version/signature mapping absent |
| `1-2:0.2.0.255` | 1 | Active firmware identifier 2 | 2A/0M | FIRMWARE | 无现有实现 | target upgrade/bootloader | Firmware version/signature mapping absent |
| `1-2:0.2.8.255` | 1 | Active firmware signature 2 | 2A/0M | FIRMWARE | 无现有实现 | target upgrade/bootloader | Firmware version/signature mapping absent |
