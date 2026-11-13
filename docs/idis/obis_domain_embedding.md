# IDIS P3 逐 OBIS domain 嵌入矩阵

由 `tools/build_obis_domain_embedding.py` 从 `obis_logic_chains.csv` 生成。
每行是一个 OBIS，列出数据结构和状态、经过的 domain 组件、现有代码锚点、嵌入方式和缺口。

- OBIS 对象：362
- 成员行：1979
- 支撑分布：{'new': 179, 'partial': 122, 'reuse': 58, 'blocked': 3}

## 按 domain

| domain | 对象数 | 成员数 |
|---|---:|---:|
| `m-bus` | 77 | 475 |
| `metering` | 57 | 228 |
| `events` | 56 | 156 |
| `metering.demand+freeze` | 30 | 180 |
| `metering.measurement` | 26 | 122 |
| `network` | 14 | 128 |
| `metering.demand` | 13 | 113 |
| `protocol.push` | 13 | 115 |
| `events/freeze` | 12 | 88 |
| `tariff` | 11 | 55 |
| `upgrade` | 9 | 30 |
| `load_control` | 7 | 39 |
| `product` | 7 | 14 |
| `common.clock` | 4 | 17 |
| `protocol.link` | 4 | 36 |
| `security` | 4 | 25 |
| `metering+load_control` | 3 | 45 |
| `protocol.function` | 3 | 11 |
| `association` | 2 | 20 |
| `display` | 2 | 24 |
| `display/protocol` | 2 | 4 |
| `freeze` | 2 | 14 |
| `metering+freeze` | 2 | 20 |
| `common.clock+services.time` | 1 | 10 |
| `events+freeze` | 1 | 10 |

明细见 `obis_domain_embedding.csv`。
