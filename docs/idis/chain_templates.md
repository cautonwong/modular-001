# IDIS P3 链路模板索引

由 `tools/build_chain_templates.py` 从 `obis_logic_chains.csv` 生成。
每个 OBIS 属于一个链路模板，模板列出成员数、domain 组件、代表 OBIS、数据结构和缺口。

- 模板数：74
- 成员总数：1979

| 模板 | 成员 | 对象 | domain | domain 组件 | 代表 OBIS |
|---|---:|---:|---|---|---|
| `ENERGY` | 224 | 56 | `metering` | domain/metering/energy.h + energy_set.h | `1-0:1.8.0.255; 1-0:1.8.1.255; 1-0:1.8.2.255` |
| `MBUS_VALUE` | 216 | 36 | `m-bus` | components/protocol/mbus + target M-Bus client + profile store | `0-1:24.2.1.255; 0-1:24.2.2.255; 0-1:24.2.3.255` |
| `MAX_DEMAND` | 180 | 30 | `metering.demand+freeze` | demand.h + demand_history.h + freeze/schedule.h + freeze/capture.h | `1-0:1.6.0.255; 1-0:1.6.1.255; 1-0:1.6.2.255` |
| `PUSH` | 96 | 8 | `protocol.push` | target push engine + nd_cosem_port + nd_ip_port | `0-0:25.9.0.255; 0-1:25.9.0.255; 0-2:25.9.0.255` |
| `MBUS_CLIENT` | 88 | 4 | `m-bus` | components/protocol/mbus + target M-Bus client + profile store | `0-1:24.1.0.255; 0-2:24.1.0.255; 0-3:24.1.0.255` |
| `EVENT_LOG` | 80 | 8 | `events/freeze` | event_record.h + freeze/capture.h + target profile store | `0-0:99.98.0.255; 0-0:99.98.1.255; 0-0:99.98.2.255` |
| `DEMAND` | 66 | 6 | `metering.demand` | domain/metering/demand.h + demand_history.h | `1-0:1.4.0.255; 1-0:10.4.0.255; 1-0:2.4.0.255` |
| `INSTANTANEOUS` | 64 | 16 | `metering.measurement` | domain/metering/measurement.h + target measurement port | `1-0:1.7.0.255; 1-0:10.7.0.255; 1-0:13.7.0.255` |
| `PQ_EVENT` | 60 | 18 | `events` | domain/events/* + event_record.h | `1-0:32.32.0.255; 1-0:32.33.0.255; 1-0:32.34.0.255` |
| `AVG_MEASUREMENT` | 57 | 9 | `metering.demand; metering.measurement` | domain/metering/demand.h + demand_history.h; domain/metering/measurement.h + target measurement port | `1-0:1.24.0.255; 1-0:15.24.0.255; 1-0:16.24.0.255` |
| `FUSE` | 45 | 3 | `metering+load_control` | blocked: C1 | `1-0:31.4.0.255; 1-0:51.4.0.255; 1-0:71.4.0.255` |
| `ACTIVITY_CALENDAR` | 44 | 4 | `m-bus; tariff` | components/protocol/mbus + target M-Bus client + profile store; domain/tariff/tariff.h + activity_calendar.h | `0-0:13.0.0.255; 0-0:13.0.1.255; 0-0:13.0.2.255` |
| `DISCONNECT` | 42 | 7 | `load_control; m-bus` | domain/load_control/load_control.h + disconnect.h + target relay adapter; components/protocol/mbus + target M-Bus client + profile store | `0-0:96.3.10.255; 0-1:24.4.0.255; 0-1:96.3.10.255` |
| `MBUS_CONTROL_LOG` | 40 | 4 | `m-bus` | components/protocol/mbus + target M-Bus client + profile store | `0-1:24.5.0.255; 0-2:24.5.0.255; 0-3:24.5.0.255` |
| `MBUS_PROFILE` | 40 | 4 | `m-bus` | components/protocol/mbus + target M-Bus client + profile store | `0-1:24.3.0.255; 0-2:24.3.0.255; 0-3:24.3.0.255` |
| `LAST_DEMAND` | 36 | 6 | `metering.demand` | domain/metering/demand.h + demand_history.h | `1-0:1.5.0.255; 1-0:10.5.0.255; 1-0:2.5.0.255` |
| `DISPLAY_PROFILE` | 24 | 2 | `display` | target display model | `0-0:21.0.1.255; 0-0:21.0.2.255` |
| `EVENT_COUNTER` | 24 | 12 | `events` | domain/events/* + event_record.h | `0-0:96.15.0.255; 0-0:96.15.1.255; 0-0:96.15.10.255` |
| `PQ_THRESHOLD` | 24 | 6 | `events` | domain/events/* + event_record.h | `1-0:12.31.0.255; 1-0:12.35.0.255; 1-0:12.39.0.255` |
| `SCHEDULER` | 24 | 6 | `freeze; load_control; m-bus; protocol.function; upgrade` | domain/freeze/schedule.h + capture.h + target profile store; domain/load_control/load_control.h + disconnect.h + target relay adapter; components/protocol/mbus + target M-Bus client + profile store; target function state; target image state + flash/bootloader | `0-0:15.0.0.255; 0-0:15.0.1.255; 0-0:15.0.2.255` |
| `G3_MAC` | 23 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:29.1.0.255` |
| `EVENT_OBJECT` | 22 | 11 | `events; m-bus` | domain/events/* + event_record.h; components/protocol/mbus + target M-Bus client + profile store | `0-0:96.11.0.255; 0-0:96.11.1.255; 0-0:96.11.2.255` |
| `SECURITY_SETUP` | 21 | 2 | `security` | components/protocol/dlms security + target security/ESAM | `0-0:43.0.0.255; 0-0:43.0.1.255` |
| `LOAD_PROFILE` | 20 | 2 | `metering+freeze` | energy_set.h + freeze/schedule.h + freeze/capture.h | `1-0:99.1.0.255; 1-0:99.2.0.255` |
| `G3_ADP` | 19 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:29.2.0.255` |
| `HDLC_SETUP` | 18 | 2 | `protocol.link` | target HDLC/local port + nd_dlms_link_t | `0-0:22.0.0.255; 0-1:22.0.0.255` |
| `LOCAL_PORT` | 18 | 2 | `protocol.link` | target HDLC/local port + nd_dlms_link_t | `0-0:20.0.0.255; 0-1:20.0.0.255` |
| `ASSOCIATION` | 17 | 1 | `association` | components/protocol/dlms association + target association class | `0-0:40.0.0.255` |
| `MBUS_DEVICE_ID` | 16 | 8 | `m-bus` | components/protocol/mbus + target M-Bus client + profile store | `0-1:96.1.0.255; 0-1:96.1.1.255; 0-2:96.1.0.255` |
| `PROFILE_STATUS` | 16 | 8 | `events/freeze; m-bus` | event_record.h + freeze/capture.h + target profile store; components/protocol/mbus + target M-Bus client + profile store | `0-0:96.10.1.255; 0-0:96.10.2.255; 0-0:96.10.4.255` |
| `PUSH_SCHEDULER` | 16 | 4 | `protocol.push` | target push engine + nd_cosem_port + nd_ip_port | `0-1:15.0.4.255; 0-2:15.0.4.255; 0-3:15.0.4.255` |
| `AUTO_CONNECT` | 14 | 2 | `network` | target net adapters + nd_ip_port_t | `0-0:2.1.0.255; 0-0:2.2.1.255` |
| `IPV4` | 13 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:25.1.0.255` |
| `DEVICE_ID` | 12 | 6 | `product` | target product config | `0-0:96.1.0.255; 0-0:96.1.1.255; 0-0:96.1.2.255` |
| `FIRMWARE` | 12 | 6 | `upgrade` | target image state + flash/bootloader | `1-0:0.2.0.255; 1-0:0.2.8.255; 1-1:0.2.0.255` |
| `IPV6` | 12 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:25.7.0.255` |
| `POWER_FACTOR` | 12 | 2 | `metering.measurement` | domain/metering/measurement.h + target measurement port | `1-0:13.3.0.255; 1-0:13.5.0.255` |
| `POWER_FAILURE` | 12 | 4 | `events` | domain/events/* + event_record.h | `0-0:96.7.19.255; 0-0:96.7.20.255; 0-0:96.7.21.255` |
| `G3_COUNTERS` | 11 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:29.0.0.255` |
| `IMAGE` | 11 | 1 | `upgrade` | target image state + flash/bootloader | `0-0:44.0.0.255` |
| `LIMITER` | 11 | 1 | `load_control` | domain/load_control/load_control.h + disconnect.h + target relay adapter | `0-0:17.0.0.255` |
| `BILLING_PROFILE` | 10 | 1 | `freeze` | domain/freeze/schedule.h + capture.h + target profile store | `0-0:98.1.0.255` |
| `NTP` | 10 | 1 | `common.clock+services.time` | clock_value.h + target NTP | `0-0:25.10.0.255` |
| `PQ_PROFILE` | 10 | 1 | `events+freeze` | event_record.h + freeze/capture.h + target profile store | `1-0:99.14.0.255` |
| `CLOCK` | 9 | 1 | `common.clock` | domain/common/calendar.h + clock_value.h + target clock port | `0-0:1.0.0.255` |
| `LOAD_SCRIPT` | 9 | 3 | `load_control; m-bus` | domain/load_control/load_control.h + disconnect.h + target relay adapter; components/protocol/mbus + target M-Bus client + profile store | `0-0:10.0.103.255; 0-0:10.0.106.255; 0-1:10.0.106.255` |
| `ALARM_MONITOR` | 8 | 2 | `events` | domain/events/* + event_record.h | `0-0:16.1.0.255; 0-0:16.1.1.255` |
| `FUNCTION_CONTROL` | 8 | 2 | `m-bus; protocol.function` | components/protocol/mbus + target M-Bus client + profile store; target function state | `0-0:44.1.0.255; 0-1:44.1.0.255` |
| `GSM` | 8 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:25.6.0.255` |
| `REGISTER_ACTIVATION` | 8 | 2 | `tariff` | domain/tariff/tariff.h + activity_calendar.h | `0-0:14.0.1.255; 0-0:14.0.2.255` |
| `SPECIAL_DAYS` | 8 | 4 | `m-bus; tariff` | components/protocol/mbus + target M-Bus client + profile store; domain/tariff/tariff.h + activity_calendar.h | `0-0:11.0.0.255; 0-0:11.0.1.255; 0-0:11.0.2.255` |
| `AUTO_ANSWER` | 7 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:2.2.0.255` |
| `FUNCTION_SCRIPT` | 6 | 2 | `m-bus; protocol.function` | components/protocol/mbus + target M-Bus client + profile store; target function state | `0-0:10.0.111.255; 0-1:10.0.111.255` |
| `TARIFF_SCRIPT` | 6 | 2 | `tariff` | domain/tariff/tariff.h + activity_calendar.h | `0-0:10.0.1.255; 0-0:10.0.100.255` |
| `TCP_UDP` | 6 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:25.0.0.255` |
| `PPP` | 5 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:25.3.0.255` |
| `ALARM_DESCRIPTOR` | 4 | 2 | `events` | domain/events/* + event_record.h | `0-0:97.98.20.255; 0-0:97.98.21.255` |
| `ALARM_FILTER` | 4 | 2 | `events` | domain/events/* + event_record.h | `0-0:97.98.10.255; 0-0:97.98.11.255` |
| `ALARM_REGISTER` | 4 | 2 | `events` | domain/events/* + event_record.h | `0-0:97.98.0.255; 0-0:97.98.1.255` |
| `CONSUMER_MSG` | 4 | 2 | `display/protocol` | target display/CIP state | `0-0:96.13.0.255; 0-0:96.13.1.255` |
| `GPRS` | 4 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:25.4.0.255` |
| `LOCAL_TIME` | 4 | 2 | `common.clock` | domain/common/calendar.h + clock_value.h + target clock port | `1-0:0.9.1.255; 1-0:0.9.2.255` |
| `MBUS_PORT` | 4 | 2 | `m-bus` | components/protocol/mbus + target M-Bus client + profile store | `0-0:24.6.0.255; 0-1:24.6.0.255` |
| `METER_CONST` | 4 | 1 | `metering` | domain/metering/energy.h + energy_set.h | `1-0:0.8.2.255` |
| `MODEM` | 4 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:2.0.0.255` |
| `SECURITY_COUNTER` | 4 | 2 | `security` | components/protocol/dlms security + target security/ESAM | `0-0:43.1.0.255; 0-0:43.1.1.255` |
| `TIME_SHIFT_LIMIT` | 4 | 1 | `common.clock` | domain/common/calendar.h + clock_value.h + target clock port | `1-0:0.9.11.255` |
| `IMAGE_SCRIPT` | 3 | 1 | `upgrade` | target image state + flash/bootloader | `0-0:10.0.107.255` |
| `PUSH_SCRIPT` | 3 | 1 | `protocol.push` | target push engine + nd_cosem_port + nd_ip_port | `0-0:10.0.108.255` |
| `SAP` | 3 | 1 | `association` | components/protocol/dlms association + target association class | `0-0:41.0.0.255` |
| `ACTIVE_TARIFF` | 2 | 1 | `tariff` | domain/tariff/tariff.h + activity_calendar.h | `0-0:96.14.0.255` |
| `ERROR_REGISTER` | 2 | 1 | `events` | domain/events/* + event_record.h | `0-0:97.97.0.255` |
| `LDN` | 2 | 1 | `product` | target product config | `0-0:42.0.0.255` |
| `MAC` | 2 | 1 | `network` | target net adapters + nd_ip_port_t | `0-0:25.2.0.255` |

逐模板的数据结构和缺口见 `chain_templates.csv`。
