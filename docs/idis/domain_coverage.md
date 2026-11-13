# IDIS P3 domain 覆盖表

由 `tools/build_domain_coverage.py` 从 `obis_logic_chains.csv` 生成。

| domain | owner | members | objects | reuse | partial | new | blocked | unique gaps | next |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| `m-bus` | domain | 475 | 77 | 0 | 53 | 422 | 0 | 33 | new M-Bus bounded context |
| `metering` | domain | 228 | 57 | 228 | 0 | 0 | 0 | 2 | energy quadrant/phase snapshot |
| `metering.demand+freeze` | domain | 180 | 30 | 0 | 180 | 0 | 0 | 3 | demand history + capture |
| `events` | domain | 156 | 56 | 0 | 36 | 120 | 0 | 10 | event record/log |
| `network` | target/protocol | 128 | 14 | 0 | 0 | 128 | 0 | 13 | review ownership |
| `metering.measurement` | domain | 122 | 26 | 0 | 110 | 12 | 0 | 5 | measurement value contract |
| `protocol.push` | target/protocol | 115 | 13 | 0 | 0 | 115 | 0 | 6 | review ownership |
| `metering.demand` | domain | 113 | 13 | 0 | 113 | 0 | 0 | 12 | demand status/history |
| `events/freeze` | domain | 88 | 12 | 0 | 80 | 8 | 0 | 9 | event log/profile |
| `tariff` | domain | 55 | 11 | 2 | 39 | 14 | 0 | 11 | activity calendar actions |
| `metering+load_control` | domain | 45 | 3 | 0 | 0 | 0 | 45 | 1 | unblock C1 |
| `load_control` | domain | 39 | 7 | 0 | 33 | 6 | 0 | 7 | disconnect state |
| `protocol.link` | target/protocol | 36 | 4 | 0 | 0 | 36 | 0 | 2 | review ownership |
| `upgrade` | domain | 30 | 9 | 0 | 4 | 26 | 0 | 6 | image port/target |
| `security` | target/protocol | 25 | 4 | 0 | 0 | 25 | 0 | 2 | review ownership |
| `display` | domain | 24 | 2 | 0 | 0 | 24 | 0 | 8 | display model |
| `association` | target/protocol | 20 | 2 | 0 | 0 | 20 | 0 | 4 | review ownership |
| `metering+freeze` | domain | 20 | 2 | 0 | 20 | 0 | 0 | 8 | energy capture |
| `common.clock` | domain | 17 | 4 | 0 | 17 | 0 | 0 | 10 | clock value/deviation |
| `freeze` | domain | 14 | 2 | 0 | 14 | 0 | 0 | 9 | capture value contract |
| `product` | target/protocol | 14 | 7 | 0 | 0 | 14 | 0 | 2 | review ownership |
| `protocol.function` | target/protocol | 11 | 3 | 0 | 4 | 7 | 0 | 4 | review ownership |
| `common.clock+services.time` | domain | 10 | 1 | 0 | 0 | 10 | 0 | 2 | NTP boundary |
| `events+freeze` | domain | 10 | 1 | 0 | 0 | 10 | 0 | 8 | PQ event capture |
| `display/protocol` | target/protocol | 4 | 2 | 0 | 0 | 4 | 0 | 1 | review ownership |

合计 1979 行，362 个对象计数，25 个 domain 标签。

逐成员 owner 见 `domain_member_coverage.csv`。
