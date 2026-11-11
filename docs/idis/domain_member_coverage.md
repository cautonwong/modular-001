# IDIS P3 成员级 domain 覆盖

由 `tools/build_domain_member_coverage.py` 生成。每行是 `obis_logic_chains.csv` 的一条成员，带 owner、契约、data_structure 和 domain_components。

- 成员总数：1979
- domain owner：1121
- M-Bus owner：475
- target/protocol owner：383
- 支撑分布：{'partial': 703, 'new': 1001, 'reuse': 230, 'blocked': 45}

## 契约分布

| 契约 | 成员数 |
|---|---:|
| `new M-Bus bounded context` | 475 |
| `-` | 383 |
| `domain/metering/energy_set.h` | 228 |
| `demand_history.h + freeze/capture.h` | 180 |
| `domain/events/event_record.h` | 156 |
| `domain/metering/measurement.h` | 122 |
| `domain/metering/demand.h + demand_history.h` | 113 |
| `event_record.h + freeze/capture.h` | 98 |
| `domain/tariff/activity_calendar.h + tariff.h` | 55 |
| `blocked: C1` | 45 |
| `domain/load_control/disconnect.h + load_control.h` | 39 |
| `target display model` | 24 |
| `energy_set.h + freeze/capture.h` | 20 |
| `domain/common/clock_value.h + calendar.h` | 17 |
| `domain/freeze/capture.h` | 14 |
| `clock_value.h + target NTP` | 10 |

明细见 `domain_member_coverage.csv`。
