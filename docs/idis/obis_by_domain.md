# IDIS P3 OBIS 按 domain 归属

共 1979 条成员行，25 个 domain，362 个 OBIS。

状态：✅ 已实现 / ◐ 部分 / ○ 缺口 / ⛔ 阻塞 / ✕ 无效。

- ✅ 已实现：对象已在 COSEM 端口注册，核心属性/方法可用。
- ◐ 部分：对象已注册，但存在占位或未建模的属性/方法/实例。
- ○ 缺口：对象未实现，补类或实例即可，不依赖新硬件。
- ⛔ 阻塞：依赖硬件、EN 13757/网络协议栈、安全材料或协议栈。
- ✕ 无效：OBIS 字段非法（如 256），不是真实对象。

状态由 `docs/idis/obis_status.csv` 维护，按当前代码映射核对。

合计：✅ 358，◐ 0，○ 0，⛔ 0，✕ 4。

| domain | OBIS | ✅ | ◐ | ○ | ⛔ | ✕ |
|---|---:|---:|---:|---:|---:|---:|
| m-bus | 77 | 73 | 0 | 0 | 0 | 4 |
| metering | 57 | 57 | 0 | 0 | 0 | 0 |
| metering.demand+freeze | 30 | 30 | 0 | 0 | 0 | 0 |
| events | 56 | 56 | 0 | 0 | 0 | 0 |
| network | 14 | 14 | 0 | 0 | 0 | 0 |
| metering.measurement | 26 | 26 | 0 | 0 | 0 | 0 |
| protocol.push | 13 | 13 | 0 | 0 | 0 | 0 |
| metering.demand | 13 | 13 | 0 | 0 | 0 | 0 |
| events/freeze | 12 | 12 | 0 | 0 | 0 | 0 |
| tariff | 11 | 11 | 0 | 0 | 0 | 0 |
| metering+load_control | 3 | 3 | 0 | 0 | 0 | 0 |
| load_control | 7 | 7 | 0 | 0 | 0 | 0 |
| protocol.link | 4 | 4 | 0 | 0 | 0 | 0 |
| upgrade | 9 | 9 | 0 | 0 | 0 | 0 |
| security | 4 | 4 | 0 | 0 | 0 | 0 |
| display | 2 | 2 | 0 | 0 | 0 | 0 |
| association | 2 | 2 | 0 | 0 | 0 | 0 |
| metering+freeze | 2 | 2 | 0 | 0 | 0 | 0 |
| common.clock | 4 | 4 | 0 | 0 | 0 | 0 |
| freeze | 2 | 2 | 0 | 0 | 0 | 0 |
| product | 7 | 7 | 0 | 0 | 0 | 0 |
| protocol.function | 3 | 3 | 0 | 0 | 0 | 0 |
| common.clock+services.time | 1 | 1 | 0 | 0 | 0 | 0 |
| events+freeze | 1 | 1 | 0 | 0 | 0 | 0 |
| display/protocol | 2 | 2 | 0 | 0 | 0 | 0 |

## m-bus

成员行 475，OBIS 77 个。

状态：✅ 73 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 4。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:24.6.0.255` | M-Bus master port setup 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:10.0.106.255` | M-Bus Disconnector script table | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:10.0.111.255` | M-Bus function control script table | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:11.0.1.255` | M-Bus Disconnect Control Special Days Table | ✅ 已实现 | 额外 special days 实例已实现 |
| `0-1:13.0.1.255` | M-Bus Disconnect Control Activity Calendar | ✅ 已实现 | 额外 calendar 实例已实现 |
| `0-1:15.0.1.255` | M-Bus Disconnect control scheduler | ✅ 已实现 | IC22 已实现：时间/通配符匹配后执行脚本 |
| `0-1:15.0.7.255` | M-Bus function control scheduler | ✅ 已实现 | IC22 已实现：时间/通配符匹配后执行脚本 |
| `0-1:24.1.0.255` | M-Bus client channel 1 | ✅ 已实现 | 属性 1-14 + 方法 1-8；capture_definition/period + 周期捕获已实现 |
| `0-1:24.2.1.255` | M-Bus Value channel 1, instance 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:24.2.2.255` | M-Bus Value channel 1, instance 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:24.2.3.255` | M-Bus Value channel 1, instance 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:24.2.4.255` | M-Bus Value channel 1, instance 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:24.2.5.255` | M-Bus Value channel 1, instance 5 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:24.2.5.256` | M-Bus Value channel 1, instance 5 / OBIS with invalid field 256 | ✕ 无效 | OBIS 字段 256 非法，不是真实对象 |
| `0-1:24.2.6.255` | M-Bus Value channel 1, instance 6 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:24.2.6.256` | M-Bus Value channel 1, instance 6 / OBIS with invalid field 256 | ✕ 无效 | OBIS 字段 256 非法，不是真实对象 |
| `0-1:24.2.7.255` | M-Bus Value channel 1, instance 7 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:24.2.7.256` | M-Bus Value channel 1, instance 7 / OBIS with invalid field 256 | ✕ 无效 | OBIS 字段 256 非法，不是真实对象 |
| `0-1:24.2.8.255` | M-Bus Value channel 1, instance 8 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:24.2.8.256` | M-Bus Value channel 1, instance 8 / OBIS with invalid field 256 | ✕ 无效 | OBIS 字段 256 非法，不是真实对象 |
| `0-1:24.3.0.255` | M-Bus Master Load profile for channel 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:24.4.0.255` | M-Bus Master Disconnect control object 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:24.5.0.255` | M-Bus Master Control log object 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:24.6.0.255` | M-Bus master port setup 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:44.1.0.255` | M-Bus function control | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:96.1.0.255` | M-Bus Device ID 1 channel 1 | ✅ 已实现 | M-Bus Device ID 已映射，可写 |
| `0-1:96.1.1.255` | M-Bus Device ID 2 channel 1 | ✅ 已实现 | M-Bus Device ID 已映射，可写 |
| `0-1:96.10.3.255` | Profile status for M-Bus Master Load profile 1 | ✅ 已实现 | M-Bus profile status 已映射 |
| `0-1:96.11.4.255` | Event Objects - M-Bus Master Control logs 1 | ✅ 已实现 | M-Bus 控制日志 event object 已映射 |
| `0-2:24.1.0.255` | M-Bus client channel 2 | ✅ 已实现 | 属性 1-14 + 方法 1-8；capture_definition/period + 周期捕获已实现 |
| `0-2:24.2.1.255` | M-Bus Value channel 2, instance 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:24.2.2.255` | M-Bus Value channel 2, instance 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:24.2.3.255` | M-Bus Value channel 2, instance 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:24.2.4.255` | M-Bus Value channel 2, instance 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:24.2.5.255` | M-Bus Value channel 2, instance 5 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:24.2.6.255` | M-Bus Value channel 2, instance 6 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:24.2.7.255` | M-Bus Value channel 2, instance 7 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:24.2.8.255` | M-Bus Value channel 2, instance 8 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:24.3.0.255` | M-Bus Master Load profile for channel 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:24.4.0.255` | M-Bus Master Disconnect control object 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:24.5.0.255` | M-Bus Master Control log object 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:96.1.0.255` | M-Bus Device ID 1 channel 2 | ✅ 已实现 | M-Bus Device ID 已映射，可写 |
| `0-2:96.1.1.255` | M-Bus Device ID 2 channel 2 | ✅ 已实现 | M-Bus Device ID 已映射，可写 |
| `0-2:96.10.3.255` | Profile status for M-Bus Master Load profile 2 | ✅ 已实现 | M-Bus profile status 已映射 |
| `0-2:96.11.4.255` | Event Objects - M-Bus Master Control logs 2 | ✅ 已实现 | M-Bus 控制日志 event object 已映射 |
| `0-3:24.1.0.255` | M-Bus client channel 3 | ✅ 已实现 | 属性 1-14 + 方法 1-8；capture_definition/period + 周期捕获已实现 |
| `0-3:24.2.1.255` | M-Bus Value channel 3, instance 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-3:24.2.2.255` | M-Bus Value channel 3, instance 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-3:24.2.3.255` | M-Bus Value channel 3, instance 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-3:24.2.4.255` | M-Bus Value channel 3, instance 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-3:24.2.5.255` | M-Bus Value channel 3, instance 5 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-3:24.2.6.255` | M-Bus Value channel 3, instance 6 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-3:24.2.7.255` | M-Bus Value channel 3, instance 7 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-3:24.2.8.255` | M-Bus Value channel 3, instance 8 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-3:24.3.0.255` | M-Bus Master Load profile for channel 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-3:24.4.0.255` | M-Bus Master Disconnect control object 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-3:24.5.0.255` | M-Bus Master Control log object 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-3:96.1.0.255` | M-Bus Device ID 1 channel 3 | ✅ 已实现 | M-Bus Device ID 已映射，可写 |
| `0-3:96.1.1.255` | M-Bus Device ID 2 channel 3 | ✅ 已实现 | M-Bus Device ID 已映射，可写 |
| `0-3:96.10.3.255` | Profile status for M-Bus Master Load profile 3 | ✅ 已实现 | M-Bus profile status 已映射 |
| `0-3:96.11.4.255` | Event Objects - M-Bus Master Control logs 3 | ✅ 已实现 | M-Bus 控制日志 event object 已映射 |
| `0-4:24.1.0.255` | M-Bus client channel 4 | ✅ 已实现 | 属性 1-14 + 方法 1-8；capture_definition/period + 周期捕获已实现 |
| `0-4:24.2.1.255` | M-Bus Value channel 4, instance 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-4:24.2.2.255` | M-Bus Value channel 4, instance 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-4:24.2.3.255` | M-Bus Value channel 4, instance 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-4:24.2.4.255` | M-Bus Value channel 4, instance 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-4:24.2.5.255` | M-Bus Value channel 4, instance 5 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-4:24.2.6.255` | M-Bus Value channel 4, instance 6 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-4:24.2.7.255` | M-Bus Value channel 4, instance 7 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-4:24.2.8.255` | M-Bus Value channel 4, instance 8 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-4:24.3.0.255` | M-Bus Master Load profile for channel 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-4:24.4.0.255` | M-Bus Master Disconnect control object 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-4:24.5.0.255` | M-Bus Master Control log object 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-4:96.1.0.255` | M-Bus Device ID 1 channel 4 | ✅ 已实现 | M-Bus Device ID 已映射，可写 |
| `0-4:96.1.1.255` | M-Bus Device ID 2 channel 4 | ✅ 已实现 | M-Bus Device ID 已映射，可写 |
| `0-4:96.10.3.255` | Profile status for M-Bus Master Load profile 4 | ✅ 已实现 | M-Bus profile status 已映射 |
| `0-4:96.11.4.255` | Event Objects - M-Bus Master Control logs 4 | ✅ 已实现 | M-Bus 控制日志 event object 已映射 |

生命周期链路样例。

- target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port
- target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; action -> domain/load_control command
- target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; action -> profile capture gate
- target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; capture -> append profile entry
- target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; execute -> script engine -> target object method -> owning domain

## metering

成员行 228，OBIS 57 个。

状态：✅ 57 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `1-0:0.8.2.255` | Measurement Period 3 for Instantaneous values | ✅ 已实现 | 瞬时量/方向功率/统计寄存器已映射 |
| `1-0:1.8.0.255` | Active energy import (+A) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:1.8.1.255` | Active energy import (+A) rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:1.8.2.255` | Active energy import (+A) rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:1.8.3.255` | Active energy import (+A) rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:1.8.4.255` | Active energy import (+A) rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:10.8.0.255` | Apparent energy export (-VA) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:10.8.1.255` | Apparent energy export (-VA) rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:10.8.2.255` | Apparent energy export (-VA) rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:10.8.3.255` | Apparent energy export (-VA) rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:10.8.4.255` | Apparent energy export (-VA) rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:15.8.0.255` | Active energy (\|+A\|+\|-A\|) / Active energy (\|+A\|+\|-A\|) Combined total | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:15.8.1.255` | Active energy Combined total (\|+A\|+\|-A\|) rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:15.8.2.255` | Active energy Combined total (\|+A\|+\|-A\|) rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:15.8.3.255` | Active energy Combined total (\|+A\|+\|-A\|) rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:15.8.4.255` | Active energy Combined total (\|+A\|+\|-A\|) rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:16.8.0.255` | Active energy (\|+A\|-\|-A\|) / Active energy (\|+A\|-\|-A\|) Combined total | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:2.8.0.255` | Active energy export (−A) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:2.8.1.255` | Active energy export (−A) rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:2.8.2.255` | Active energy export (−A) rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:2.8.3.255` | Active energy export (−A) rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:2.8.4.255` | Active energy export (−A) rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:3.8.0.255` | Reactive energy import (+R) / Reactive energy import (+R) (QI+QII) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:3.8.1.255` | Reactive energy (+R) rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:3.8.2.255` | Reactive energy (+R) rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:3.8.3.255` | Reactive energy (+R) rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:3.8.4.255` | Reactive energy (+R) rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.8.0.255` | Reactive energy export (-R) / Reactive energy export (-R) (QIII+QIV) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.8.1.255` | Reactive energy (-R) rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.8.2.255` | Reactive energy (-R) rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.8.3.255` | Reactive energy (-R) rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.8.4.255` | Reactive energy (-R) rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:5.8.0.255` | Reactive energy QI (+Ri) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:5.8.1.255` | Reactive energy (QI) rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:5.8.2.255` | Reactive energy (QI) rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:5.8.3.255` | Reactive energy (QI) rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:5.8.4.255` | Reactive energy (QI) rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:6.8.0.255` | Reactive energy QII (+Rc) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:6.8.1.255` | Reactive energy (QII) rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:6.8.2.255` | Reactive energy (QII) rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:6.8.3.255` | Reactive energy (QII) rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:6.8.4.255` | Reactive energy (QII) rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:7.8.0.255` | Reactive energy QIII (-Ri) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:7.8.1.255` | Reactive energy (QIII) rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:7.8.2.255` | Reactive energy (QIII) rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:7.8.3.255` | Reactive energy (QIII) rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:7.8.4.255` | Reactive energy (QIII) rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:8.8.0.255` | Reactive energy QIV (-Rc) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:8.8.1.255` | Reactive energy (QIV) rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:8.8.2.255` | Reactive energy (QIV) rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:8.8.3.255` | Reactive energy (QIV) rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:8.8.4.255` | Reactive energy (QIV) rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:9.8.0.255` | Apparent energy import (+VA) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:9.8.1.255` | Apparent energy import (+VA) rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:9.8.2.255` | Apparent energy import (+VA) rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:9.8.3.255` | Apparent energy import (+VA) rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:9.8.4.255` | Apparent energy import (+VA) rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |

生命周期链路样例。

- domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register
- domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence
- meter constant -> domain/metering energy ledger
- meter constant -> domain/metering energy ledger; reset -> metering_clear -> target persistence
- pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*

## metering.demand+freeze

成员行 180，OBIS 30 个。

状态：✅ 30 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `1-0:1.6.0.255` | Maximum Demand Register 1 - Active energy import (+A) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:1.6.1.255` | Maximum Demand Register 2 - Active energy import (+A) - rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:1.6.2.255` | Maximum Demand Register 3 - Active energy import (+A) - rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:1.6.3.255` | Maximum Demand Register 4 - Active energy import (+A) - rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:1.6.4.255` | Maximum Demand Register 5 - Active energy import (+A) - rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:10.6.0.255` | Maximum Demand Register 26 - Apparent energy export (-VA) | ✅ 已实现 | 视在最大需量组 9/10 已映射 |
| `1-0:10.6.1.255` | Maximum Demand Register 27 - Apparent energy export (-VA) - rate 1 | ✅ 已实现 | 视在最大需量组 9/10 已映射 |
| `1-0:10.6.2.255` | Maximum Demand Register 28 - Apparent energy export (-VA) - rate 2 | ✅ 已实现 | 视在最大需量组 9/10 已映射 |
| `1-0:10.6.3.255` | Maximum Demand Register 29 - Apparent energy export (-VA) - rate 3 | ✅ 已实现 | 视在最大需量组 9/10 已映射 |
| `1-0:10.6.4.255` | Maximum Demand Register 30 - Apparent energy export (-VA) - rate 4 | ✅ 已实现 | 视在最大需量组 9/10 已映射 |
| `1-0:2.6.0.255` | Maximum Demand Register 6 - Active energy export (−A) / Maximum Demand Register 6 - Active energy export (-A) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:2.6.1.255` | Maximum Demand Register 7 - Active energy export (−A) - rate 1 / Maximum Demand Register 7 - Active energy export (-A) - rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:2.6.2.255` | Maximum Demand Register 8 - Active energy export (−A) - rate 2 / Maximum Demand Register 8 - Active energy export (-A) - rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:2.6.3.255` | Maximum Demand Register 9 - Active energy export (−A) - rate 3 / Maximum Demand Register 9 - Active energy export (-A) - rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:2.6.4.255` | Maximum Demand Register 10 - Active energy export (−A) - rate 4 / Maximum Demand Register 10 - Active energy export (-A) - rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:3.6.0.255` | Maximum Demand Register 11 - Reactive energy import (+R) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:3.6.1.255` | Maximum Demand Register 12 - Reactive energy import (+R) - rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:3.6.2.255` | Maximum Demand Register 13 - Reactive energy import (+R) - rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:3.6.3.255` | Maximum Demand Register 14 - Reactive energy import (+R) - rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:3.6.4.255` | Maximum Demand Register 15 - Reactive energy import (+R) - rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.6.0.255` | Maximum Demand Register 16 - Reactive energy export (-R) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.6.1.255` | Maximum Demand Register 17 - Reactive energy export (-R) - rate 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.6.2.255` | Maximum Demand Register 18 - Reactive energy export (-R) - rate 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.6.3.255` | Maximum Demand Register 19 - Reactive energy export (-R) - rate 3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.6.4.255` | Maximum Demand Register 20 - Reactive energy export (-R) - rate 4 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:9.6.0.255` | Maximum Demand Register 21 - Apparent energy import (+VA) | ✅ 已实现 | 视在最大需量组 9/10 已映射 |
| `1-0:9.6.1.255` | Maximum Demand Register 22 - Apparent energy import (+VA) - rate 1 | ✅ 已实现 | 视在最大需量组 9/10 已映射 |
| `1-0:9.6.2.255` | Maximum Demand Register 23 - Apparent energy import (+VA) - rate 2 | ✅ 已实现 | 视在最大需量组 9/10 已映射 |
| `1-0:9.6.3.255` | Maximum Demand Register 24 - Apparent energy import (+VA) - rate 3 | ✅ 已实现 | 视在最大需量组 9/10 已映射 |
| `1-0:9.6.4.255` | Maximum Demand Register 25 - Apparent energy import (+VA) - rate 4 | ✅ 已实现 | 视在最大需量组 9/10 已映射 |

生命周期链路样例。

- domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash
- domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence
- domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register
- domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register; reset -> metering_clear -> target persistence

## events

成员行 156，OBIS 56 个。

状态：✅ 56 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:16.1.0.255` | Alarm Monitor 1 / Alarm monitor 1 | ✅ 已实现 | class 21 monitor 已实现（Q8 监督） |
| `0-0:16.1.1.255` | Alarm Monitor 2 / Alarm monitor 2 | ✅ 已实现 | class 21 monitor 已实现（Q8 监督） |
| `0-0:96.11.0.255` | Event Object - Standard Event Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:96.11.1.255` | Event Object - Fraud Detection Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:96.11.2.255` | Event Object - Disconnector Control log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:96.11.3.255` | Event Object - M-Bus Event Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:96.11.4.255` | Event Object - Power Quality Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:96.11.5.255` | Event Object - Communication Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:96.11.6.255` | Event Object - Communication Details Log / Event Object – Communication Details Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:96.15.0.255` | Event Counter Object 1 - E-Meter Maintenance Total / Event Counter Object 1 – E-Meter Global Total | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:96.15.1.255` | Event Counter Object 2 - E-Meter Configuration Total / Event Counter Object 2 – E-Meter Billing Total | ✅ 已实现 | Data 对象映射到事件计数器 |
| `0-0:96.15.10.255` | Event Counter Object 11 – M-Bus Device 4 Billing Total | ✅ 已实现 | Data 对象映射到事件计数器 |
| `0-0:96.15.11.255` | Event Counter Object 12 – M-Bus Device 4 Load Profile Reading Total | ✅ 已实现 | Data 对象映射到事件计数器 |
| `0-0:96.15.2.255` | Event Counter Object 3 – E-Meter Billing Total / Event Counter Object 3 - E-Meter Load Profile Reading Total | ✅ 已实现 | Data 对象映射到事件计数器 |
| `0-0:96.15.3.255` | Event Counter Object 4 – E-Meter Load Profile Reading Total | ✅ 已实现 | Data 对象映射到事件计数器 |
| `0-0:96.15.4.255` | Event Counter Object 5 – M-Bus Device 1 Billing Total | ✅ 已实现 | Data 对象映射到事件计数器 |
| `0-0:96.15.5.255` | Event Counter Object 6 – M-Bus Device 1 Load Profile Reading Total | ✅ 已实现 | Data 对象映射到事件计数器 |
| `0-0:96.15.6.255` | Event Counter Object 7 – M-Bus Device 2 Billing Total | ✅ 已实现 | Data 对象映射到事件计数器 |
| `0-0:96.15.7.255` | Event Counter Object 8 – M-Bus Device 2 Load Profile Reading Total | ✅ 已实现 | Data 对象映射到事件计数器 |
| `0-0:96.15.8.255` | Event Counter Object 9 – M-Bus Device 3 Billing Total | ✅ 已实现 | Data 对象映射到事件计数器 |
| `0-0:96.15.9.255` | Event Counter Object 10 – M-Bus Device 3 Load Profile Reading Total | ✅ 已实现 | Data 对象映射到事件计数器 |
| `0-0:96.7.19.255` | Duration of last long power failure in any phase | ✅ 已实现 | 时长/阈值可读写；reset 清零已实现 |
| `0-0:96.7.20.255` | Time threshold for long power failure | ✅ 已实现 | 时长/阈值可读写；reset 清零已实现 |
| `0-0:96.7.21.255` | Number of power failures in any phase | ✅ 已实现 | power_failure 域状态：次数/长时次数/时长/阈值 |
| `0-0:96.7.9.255` | Number of long power failures in any phase | ✅ 已实现 | power_failure 域状态：次数/长时次数/时长/阈值 |
| `0-0:97.97.0.255` | Error Register / Error Register14 | ✅ 已实现 | Data 对象已映射，可读写 32 位掩码 |
| `0-0:97.98.0.255` | Alarm Register 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:97.98.1.255` | Alarm Register 2 | ✅ 已实现 | Data 对象已映射，可读写 32 位掩码 |
| `0-0:97.98.10.255` | Alarm Filter 1 | ✅ 已实现 | Data 对象已映射，可读写 32 位掩码 |
| `0-0:97.98.11.255` | Alarm Filter 2 | ✅ 已实现 | Data 对象已映射，可读写 32 位掩码 |
| `0-0:97.98.20.255` | Alarm Descriptor 1 | ✅ 已实现 | Data 对象已映射，可读写 32 位掩码 |
| `0-0:97.98.21.255` | Alarm Descriptor 2 | ✅ 已实现 | Data 对象已映射，可读写 32 位掩码 |
| `1-0:12.31.0.255` | Threshold for voltage sag | ✅ 已实现 | 值/单位可读写；reset 清零已实现 |
| `1-0:12.35.0.255` | Threshold for voltage swell | ✅ 已实现 | 值/单位可读写；reset 清零已实现 |
| `1-0:12.39.0.255` | Threshold for missing voltage (voltage cut) | ✅ 已实现 | 值/单位可读写；reset 清零已实现 |
| `1-0:12.43.0.255` | Time threshold for voltage sag | ✅ 已实现 | 值/单位可读写；reset 清零已实现 |
| `1-0:12.44.0.255` | Time threshold for voltage swell | ✅ 已实现 | 值/单位可读写；reset 清零已实现 |
| `1-0:12.45.0.255` | Time threshold for voltage cut | ✅ 已实现 | 值/单位可读写；reset 清零已实现 |
| `1-0:32.32.0.255` | Number of voltage sags in phase L1 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:32.33.0.255` | Duration of last voltage sag in phase L1 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:32.34.0.255` | Magnitude of last voltage sag in phase L1 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:32.36.0.255` | Number of voltage swells in phase L1 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:32.37.0.255` | Duration of last voltage swell in phase L1 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:32.38.0.255` | Magnitude of last voltage swell in phase L1 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:52.32.0.255` | Number of voltage sags in phase L2 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:52.33.0.255` | Duration of last voltage sag in phase L2 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:52.34.0.255` | Magnitude of last voltage sag in phase L2 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:52.36.0.255` | Number of voltage swells in phase L2 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:52.37.0.255` | Duration of last voltage swell in phase L2 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:52.38.0.255` | Magnitude of last voltage swell in phase L2 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:72.32.0.255` | Number of voltage sags in phase L3 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:72.33.0.255` | Duration of last voltage sag in phase L3 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:72.34.0.255` | Magnitude of last voltage sag in phase L3 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:72.36.0.255` | Number of voltage swells in phase L3 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:72.37.0.255` | Duration of last voltage swell in phase L3 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |
| `1-0:72.38.0.255` | Magnitude of last voltage swell in phase L3 | ✅ 已实现 | PQ 按相统计（计数/时间/幅值） |

生命周期链路样例。

- power-quality threshold -> domain/events -> target event adapter -> target cosem register
- power-quality threshold -> domain/events -> target event adapter -> target cosem register; reset -> profile/log reset
- 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash
- 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset

## network

成员行 128，OBIS 14 个。

状态：✅ 14 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:2.0.0.255` | Modem configuration | ✅ 已实现 | modem/auto answer/auto connect 属性与方法已实现并持久化 |
| `0-0:2.1.0.255` | Auto connect | ✅ 已实现 | modem/auto answer/auto connect 属性与方法已实现并持久化 |
| `0-0:2.2.0.255` | Auto answer | ✅ 已实现 | modem/auto answer/auto connect 属性与方法已实现并持久化 |
| `0-0:2.2.1.255` | Auto connect (IP profile 8.3 typo) | ✅ 已实现 | modem/auto answer/auto connect 属性与方法已实现并持久化 |
| `0-0:25.0.0.255` | TCP-UDP setup | ✅ 已实现 | 网络 setup 属性与方法已实现并持久化 |
| `0-0:25.1.0.255` | IPv4 setup | ✅ 已实现 | 网络 setup 属性与方法已实现并持久化 |
| `0-0:25.2.0.255` | MAC address setup M-E\|M-G3 M-E\|M-G3 | ✅ 已实现 | 网络 setup 属性与方法已实现并持久化 |
| `0-0:25.3.0.255` | PPP setup | ✅ 已实现 | 网络 setup 属性与方法已实现并持久化 |
| `0-0:25.4.0.255` | GPRS modem setup | ✅ 已实现 | 网络 setup 属性与方法已实现并持久化 |
| `0-0:25.6.0.255` | GSM Diagonstic / GSM diagnostic | ✅ 已实现 | 网络 setup 属性与方法已实现并持久化 |
| `0-0:25.7.0.255` | IPv6 setup | ✅ 已实现 | 网络 setup 属性与方法已实现并持久化 |
| `0-0:29.0.0.255` | G3-PLC MAC layer counters | ✅ 已实现 | G3-PLC 计数/属性/方法已实现并持久化 |
| `0-0:29.1.0.255` | G3-PLC MAC setup | ✅ 已实现 | G3-PLC 计数/属性/方法已实现并持久化 |
| `0-0:29.2.0.255` | G3-PLC MAC 6LoWPAN adaptation layer setup | ✅ 已实现 | G3-PLC 计数/属性/方法已实现并持久化 |

生命周期链路样例。

- IP profile 8.3 typo; use auto connect 0-0:2.1.0.255 -> nd_ip_port
- IP profile 8.3 typo; use auto connect 0-0:2.1.0.255 -> nd_ip_port; action -> nd_ip_port connect
- target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS
- target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS; action -> nd_ip_port connect
- target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS; config write -> EEPROM

## metering.measurement

成员行 122，OBIS 26 个。

状态：✅ 26 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `1-0:1.7.0.255` | Instantaneous active import power (+A) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:10.7.0.255` | Instantaneous apparent export power (-VA) | ✅ 已实现 | 瞬时量/方向功率/统计寄存器已映射 |
| `1-0:13.3.0.255` | Minimum Power factor (+A/+VA) | ✅ 已实现 | attr1-5 + reset 全部实现 |
| `1-0:13.5.0.255` | Last Average Power factor (+A/+VA) | ✅ 已实现 | attr1-5 + reset 全部实现 |
| `1-0:13.7.0.255` | Instantaneous Power factor (+A/+VA) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:14.7.0.255` | Instantaneous net frequency; any phase | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:15.24.0.255` | Average Total Power (\|+A\|+\|-A\|) / Average Instantaneous Total Power (\|+A\|+\|-A\|) | ✅ 已实现 | current/last/reset/next_period 已实现 |
| `1-0:15.7.0.255` | Instantaneous active power (\|+A\|+\|-A\|) | ✅ 已实现 | 瞬时量/方向功率/统计寄存器已映射 |
| `1-0:16.24.0.255` | Average Net Power (\|+A\|-\|-A\|) / Average Instantaneous Net Power (\|+A\|-\|-A\|) | ✅ 已实现 | current/last/reset/next_period 已实现 |
| `1-0:2.7.0.255` | Instantaneous active export power (-A) | ✅ 已实现 | 瞬时量/方向功率/统计寄存器已映射 |
| `1-0:3.7.0.255` | Instantaneous reactive import power (+R) | ✅ 已实现 | 瞬时量/方向功率/统计寄存器已映射 |
| `1-0:31.24.0.255` | Average current L1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:31.7.0.255` | Instantaneous current L1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:32.24.0.255` | Average voltage L1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:32.7.0.255` | Instantaneous voltage L1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.7.0.255` | Instantaneous reactive export power (-R) | ✅ 已实现 | 瞬时量/方向功率/统计寄存器已映射 |
| `1-0:51.24.0.255` | Average current L2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:51.7.0.255` | Instantaneous current L2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:52.24.0.255` | Average voltage L2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:52.7.0.255` | Instantaneous voltage L2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:71.24.0.255` | Average current L3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:71.7.0.255` | Instantaneous current L3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:72.24.0.255` | Average voltage L3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:72.7.0.255` | Instantaneous voltage L3 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:9.7.0.255` | Instantaneous apparent import power (+VA) | ✅ 已实现 | 瞬时量/方向功率/统计寄存器已映射 |
| `1-0:90.7.0.255` | Instantaneous current (sum over all phases) | ✅ 已实现 | 瞬时量/方向功率/统计寄存器已映射 |

生命周期链路样例。

- RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register
- RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence
- RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register
- RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register; reset -> metering_clear -> target persistence

## protocol.push

成员行 115，OBIS 13 个。

状态：✅ 13 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:10.0.108.255` | Push script table | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:25.9.0.255` | Push setup - On Connectivity | ✅ 已实现 | 属性 1-11 + push/reset + 窗口/保护参数/网关前缀 + 持久化；传输由 push port 提供 |
| `0-1:15.0.4.255` | Push action scheduler - Interval_1 | ✅ 已实现 | IC22 已实现：时间/通配符匹配后执行脚本 |
| `0-1:25.9.0.255` | Push setup - Interval_1 | ✅ 已实现 | 属性 1-11 + push/reset + 窗口/保护参数/网关前缀 + 持久化；传输由 push port 提供 |
| `0-2:15.0.4.255` | Push action scheduler - Interval_2 | ✅ 已实现 | IC22 已实现：时间/通配符匹配后执行脚本 |
| `0-2:25.9.0.255` | Push setup - Interval_2 | ✅ 已实现 | 属性 1-11 + push/reset + 窗口/保护参数/网关前缀 + 持久化；传输由 push port 提供 |
| `0-3:15.0.4.255` | Push action scheduler - Interval_3 | ✅ 已实现 | IC22 已实现：时间/通配符匹配后执行脚本 |
| `0-3:25.9.0.255` | Push setup - Interval_3 | ✅ 已实现 | 属性 1-11 + push/reset + 窗口/保护参数/网关前缀 + 持久化；传输由 push port 提供 |
| `0-4:15.0.4.255` | Push action scheduler - Consumer Information | ✅ 已实现 | IC22 已实现：时间/通配符匹配后执行脚本 |
| `0-4:25.9.0.255` | Push setup - On Alarm | ✅ 已实现 | 属性 1-11 + push/reset + 窗口/保护参数/网关前缀 + 持久化；传输由 push port 提供 |
| `0-5:25.9.0.255` | Push setup - On Power down | ✅ 已实现 | 属性 1-11 + push/reset + 窗口/保护参数/网关前缀 + 持久化；传输由 push port 提供 |
| `0-6:25.9.0.255` | Push setup - Consumer Information | ✅ 已实现 | 属性 1-11 + push/reset + 窗口/保护参数/网关前缀 + 持久化；传输由 push port 提供 |
| `0-7:25.9.0.255` | Push setup - On Installation | ✅ 已实现 | 属性 1-11 + push/reset + 窗口/保护参数/网关前缀 + 持久化；传输由 push port 提供 |

生命周期链路样例。

- trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net
- trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net; execute -> script engine -> target object method -> owning domain
- trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net; push -> data-notification

## metering.demand

成员行 113，OBIS 13 个。

状态：✅ 13 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `1-0:1.24.0.255` | Average Import Power (+A) / Average Instantaneous Import Power (+A) | ✅ 已实现 | 视在/平均功率需量已映射 |
| `1-0:1.4.0.255` | Demand Register 1 - Active energy import (+A) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:1.5.0.255` | Last Average Demand Register 1 - Active energy import (+A) | ✅ 已实现 | 最后平均需量寄存器已映射 |
| `1-0:10.4.0.255` | Demand Register 6 - Apparent energy export (-VA) | ✅ 已实现 | 视在/平均功率需量已映射 |
| `1-0:10.5.0.255` | Last Average Demand Register 6 - Apparent energy export (-VA) | ✅ 已实现 | 最后平均需量寄存器已映射 |
| `1-0:2.4.0.255` | Demand Register 2 - Active energy export (−A) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:2.5.0.255` | Last Average Demand Register 2 - Active energy export (−A) | ✅ 已实现 | 最后平均需量寄存器已映射 |
| `1-0:3.4.0.255` | Demand Register 3 - Reactive energy import (+R) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:3.5.0.255` | Last Average Demand Register 3 - Reactive energy import (+R) | ✅ 已实现 | 最后平均需量寄存器已映射 |
| `1-0:4.4.0.255` | Demand Register 4 - Reactive energy export (-R) | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:4.5.0.255` | Last Average Demand Register 4 - Reactive energy export (-R) | ✅ 已实现 | 最后平均需量寄存器已映射 |
| `1-0:9.4.0.255` | Demand Register 5 - Apparent energy import (+VA) | ✅ 已实现 | 视在/平均功率需量已映射 |
| `1-0:9.5.0.255` | Last Average Demand Register 5 - Apparent energy import (+VA) | ✅ 已实现 | 最后平均需量寄存器已映射 |

生命周期链路样例。

- domain/metering/demand -> target demand adapter -> target cosem demand register
- domain/metering/demand -> target demand adapter -> target cosem demand register; reset -> metering_clear -> target persistence
- domain/metering/demand -> target demand adapter -> target cosem register
- domain/metering/demand -> target demand adapter -> target cosem register; reset -> metering_clear -> target persistence
- metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register

## events/freeze

成员行 88，OBIS 12 个。

状态：✅ 12 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:96.10.1.255` | Profile status - Load profile with period 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:96.10.2.255` | Profile status - Load profile with period 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:96.10.4.255` | Power Quality Profile status | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:99.98.0.255` | Standard Event Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:99.98.1.255` | Fraud Detection Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:99.98.2.255` | Disconnector Control Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:99.98.3.255` | M-Bus Event Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:99.98.4.255` | Power Quality Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:99.98.5.255` | Communication Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:99.98.6.255` | Communication Details Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:96.10.1.255` | Profile status - Power Quality Profile | ✅ 已实现 | 映射到 PQ profile status |
| `1-0:99.97.0.255` | Power Failure Event Log | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |

生命周期链路样例。

- PQ profile status alias used by the object model; IP profile uses 0-0:96.10.4.255
- domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read
- domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; capture -> append profile entry
- domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; reset -> profile/log reset

## tariff

成员行 55，OBIS 11 个。

状态：✅ 11 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:10.0.1.255` | Predefined Scripts - MDI reset / end of billing period | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:10.0.100.255` | Tariffication script table | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:11.0.0.255` | Special Days Table | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:11.0.1.255` | Disconnect Control Special Days Table | ✅ 已实现 | 额外 special days 实例已实现 |
| `0-0:11.0.2.255` | Load Mgmt Special Days Table | ✅ 已实现 | 额外 special days 实例已实现 |
| `0-0:13.0.0.255` | Activity Calendar | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:13.0.1.255` | Disconnect Control Activity Calendar | ✅ 已实现 | 额外 calendar 实例已实现 |
| `0-0:13.0.2.255` | Load Mgmt Activity Calendar | ✅ 已实现 | 额外 calendar 实例已实现 |
| `0-0:14.0.1.255` | Register activation - Energy | ✅ 已实现 | register_assignment/mask_list + active_mask 已实现 |
| `0-0:14.0.2.255` | Register activation - Maximum Demand | ✅ 已实现 | register_assignment/mask_list + active_mask 已实现 |
| `0-0:96.14.0.255` | Currently active energy tariff | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |

生命周期链路样例。

- EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms
- domain/tariff -> target tariff_lookup -> target cosem active tariff
- target cosem script table -> script engine -> target tariff/register methods -> domain/tariff
- target cosem script table -> script engine -> target tariff/register methods -> domain/tariff; execute -> script engine -> target object method -> owning domain

## metering+load_control

成员行 45，OBIS 3 个。

状态：✅ 3 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `1-0:31.4.0.255` | Supervision monitor 1 - Fuse supervision L1 / Sliding Average current L1 (for fuse supervision) | ✅ 已实现 | class 21 monitor 已实现（Q8 监督） |
| `1-0:51.4.0.255` | Supervision monitor 2 - Fuse supervision L2 / Sliding Average current L2 (for fuse supervision) | ✅ 已实现 | class 21 monitor 已实现（Q8 监督） |
| `1-0:71.4.0.255` | Supervision monitor 3 - Fuse supervision L3 / Sliding Average current L3 (for fuse supervision) | ✅ 已实现 | class 21 monitor 已实现（Q8 监督） |

生命周期链路样例。

- fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation
- fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation; reset -> metering_clear -> target persistence

## load_control

成员行 39，OBIS 7 个。

状态：✅ 7 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:10.0.103.255` | Load Mgmt script table | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:10.0.106.255` | Disconnector script table | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:15.0.1.255` | Disconnect control scheduler | ✅ 已实现 | IC22 已实现：时间/通配符匹配后执行脚本 |
| `0-0:17.0.0.255` | Limiter | ✅ 已实现 | class 71 limiter 已实现（阈值/越限持续时间/上下动作） |
| `0-0:96.3.10.255` | Disconnect control | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-1:96.3.10.255` | Load Mgmt - Relay control 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-2:96.3.10.255` | Load Mgmt - Relay control 2 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |

生命周期链路样例。

- target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control
- target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control; action -> domain/load_control command
- target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control; execute -> script engine -> target object method -> owning domain

## protocol.link

成员行 36，OBIS 4 个。

状态：✅ 4 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:20.0.0.255` | IEC local port setup - IEC Optical port | ✅ 已实现 | IEC local port 属性已实现并持久化 |
| `0-0:22.0.0.255` | IEC HDLC setup - HDLC Optical port | ✅ 已实现 | IEC HDLC 属性已实现并持久化 |
| `0-1:20.0.0.255` | IEC local port setup - consumer information interface | ✅ 已实现 | IEC local port 属性已实现并持久化 |
| `0-1:22.0.0.255` | IEC HDLC setup - Consumer Information Interface | ✅ 已实现 | IEC HDLC 属性已实现并持久化 |

生命周期链路样例。

- M-Bus local HDLC port -> nd_hdlc_link -> dlms; deferred
- infra/board UART/optical -> nd_hdlc_link -> protocol.dlms

## upgrade

成员行 30，OBIS 9 个。

状态：✅ 9 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:10.0.107.255` | Predefined Scripts - Image activation | ✅ 已实现 | image activation 脚本目标已可用 |
| `0-0:15.0.2.255` | Image transfer activation scheduler | ✅ 已实现 | IC22 已实现：时间/通配符匹配后执行脚本 |
| `0-0:44.0.0.255` | Image transfer | ✅ 已实现 | 状态机 + flash 分块存储/读回校验；无签名 |
| `1-0:0.2.0.255` | Active firmware identifier / Active firmware version | ✅ 已实现 | 固件标识数据对象已实现 |
| `1-0:0.2.8.255` | Active firmware signature / Active firmware version signature | ✅ 已实现 | 固件签名数据对象已实现 |
| `1-1:0.2.0.255` | Active firmware identifier 1 | ✅ 已实现 | 固件标识数据对象已实现 |
| `1-1:0.2.8.255` | Active firmware signature 1 | ✅ 已实现 | 固件签名数据对象已实现 |
| `1-2:0.2.0.255` | Active firmware identifier 2 | ✅ 已实现 | 固件标识数据对象已实现 |
| `1-2:0.2.8.255` | Active firmware signature 2 | ✅ 已实现 | 固件签名数据对象已实现 |

生命周期链路样例。

- dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging
- dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging; action -> upgrade image pipeline
- dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging; execute -> script engine -> target object method -> owning domain
- firmware version/signature -> target flash/bootloader

## security

成员行 25，OBIS 4 个。

状态：✅ 4 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:43.0.0.255` | Security setup | ✅ 已实现 | 策略/标题/证书/密钥存储与激活已实现；密钥生成需 crypto port |
| `0-0:43.0.1.255` | Security setup - Consumer Information | ✅ 已实现 | 策略/标题与激活已实现 |
| `0-0:43.1.0.255` | Security - Receive frame counter - unicast key | ✅ 已实现 | 安全接收帧计数器对象已实现 |
| `0-0:43.1.1.255` | Security - Receive frame counter - broadcast key | ✅ 已实现 | 安全接收帧计数器对象已实现 |

生命周期链路样例。

- AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM
- AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM; config write -> EEPROM

## display

成员行 24，OBIS 2 个。

状态：✅ 2 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:21.0.1.255` | General display | ✅ 已实现 | 方法 1-4 全部实现（含 get_buffer_by_range/index） |
| `0-0:21.0.2.255` | Alternate display | ✅ 已实现 | 方法 1-4 全部实现（含 get_buffer_by_range/index） |

生命周期链路样例。

- target cosem display list -> domain/display -> target LCD; optional
- target cosem display list -> domain/display -> target LCD; optional; capture -> append profile entry
- target cosem display list -> domain/display -> target LCD; optional; reset -> profile/log reset

## association

成员行 20，OBIS 2 个。

状态：✅ 2 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:40.0.0.255` | Current association | ✅ 已实现 | 属性/对象/用户管理已实现；HLS 响应需 crypto port |
| `0-0:41.0.0.255` | SAP Assignment | ✅ 已实现 | SAP 列表读写与 connect 方法已实现 |

生命周期链路样例。

- nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM
- nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM; config write -> EEPROM

## metering+freeze

成员行 20，OBIS 2 个。

状态：✅ 2 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `1-0:99.1.0.255` | Load profile with period 1 / Load profile with period 1 i.e. General Load Profile | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:99.2.0.255` | Load profile with period 2 / Load profile with period 2 i.e. Daily Values Profile | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |

生命周期链路样例。

- scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile
- scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile; capture -> append profile entry
- scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile; reset -> metering_clear -> target persistence

## common.clock

成员行 17，OBIS 4 个。

状态：✅ 4 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:1.0.0.255` | Clock | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:0.9.1.255` | Local Time | ✅ 已实现 | 从 clock port 读取本地时间/日期 |
| `1-0:0.9.11.255` | Clock Time Shift Limit | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `1-0:0.9.2.255` | Local Date | ✅ 已实现 | 从 clock port 读取本地时间/日期 |

生命周期链路样例。

- RTC -> domain/common/calendar -> local time/date objects
- RTC(infra/board) -> domain/common/calendar -> target clock port -> target cosem clock -> dlms GET/SET; EEPROM backup
- parameter store -> target clock config -> target cosem clock time-shift limit
- parameter store -> target clock config -> target cosem clock time-shift limit; reset -> profile/log reset

## freeze

成员行 14，OBIS 2 个。

状态：✅ 2 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:15.0.0.255` | End of billing period 1 scheduler | ✅ 已实现 | IC22 已实现：时间/通配符匹配后执行脚本 |
| `0-0:98.1.0.255` | Data of billing period 1 | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |

生命周期链路样例。

- domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read
- domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read; capture -> append profile entry
- domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read; reset -> profile/log reset
- domain/freeze scheduler -> target billing trigger -> target profile billing buffer

## product

成员行 14，OBIS 7 个。

状态：✅ 7 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:42.0.0.255` | COSEM logical device name | ✅ 已实现 | LDN Data 对象已映射 |
| `0-0:96.1.0.255` | Device ID 1, manufacturing number | ✅ 已实现 | Device ID Data 对象已映射 |
| `0-0:96.1.1.255` | Device ID 2 | ✅ 已实现 | Device ID Data 对象已映射 |
| `0-0:96.1.2.255` | Device ID 3 | ✅ 已实现 | Device ID Data 对象已映射 |
| `0-0:96.1.3.255` | Device ID 4 | ✅ 已实现 | Device ID Data 对象已映射 |
| `0-0:96.1.4.255` | Device ID 5 | ✅ 已实现 | Device ID Data 对象已映射 |
| `0-0:96.1.5.255` | Device ID 6, IDIS certification number / Device ID 6: IDIS certification number | ✅ 已实现 | Device ID Data 对象已映射 |

生命周期链路样例。

- manufacturing/parameter store -> target product config -> nd_idis_system -> object value

## protocol.function

成员行 11，OBIS 3 个。

状态：✅ 3 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:10.0.111.255` | IDIS function control script table | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |
| `0-0:15.0.7.255` | IDIS function control scheduler | ✅ 已实现 | IC22 已实现：时间/通配符匹配后执行脚本 |
| `0-0:44.1.0.255` | IDIS function control | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |

生命周期链路样例。

- function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status
- function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status; action -> profile capture gate
- function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status; execute -> script engine -> target object method -> owning domain

## common.clock+services.time

成员行 10，OBIS 1 个。

状态：✅ 1 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:25.10.0.255` | NTP setup | ✅ 已实现 | 网络 setup 属性与方法已实现并持久化 |

生命周期链路样例。

- NTP client(target/services.time) -> domain/common/calendar -> clock object
- NTP client(target/services.time) -> domain/common/calendar -> clock object; action -> clock set
- NTP client(target/services.time) -> domain/common/calendar -> clock object; config write -> EEPROM

## events+freeze

成员行 10，OBIS 1 个。

状态：✅ 1 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `1-0:99.14.0.255` | Power Quality Profile | ✅ 已实现 | COSEM 端口已注册，核心属性/方法可用 |

生命周期链路样例。

- power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile
- power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile; capture -> append profile entry
- power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile; reset -> profile/log reset

## display/protocol

成员行 4，OBIS 2 个。

状态：✅ 2 / ◐ 0 / ○ 0 / ⛔ 0 / ✕ 0。

| OBIS | 对象 | 状态 | 说明 |
|---|---|---|---|
| `0-0:96.13.0.255` | Consumer Message Text - Consumer Information | ✅ 已实现 | Consumer message Data 对象，可读写 |
| `0-0:96.13.1.255` | Consumer Message Code - Meter Display | ✅ 已实现 | Consumer message Data 对象，可读写 |

生命周期链路样例。

- target cosem consumer message -> display or CIP; optional

