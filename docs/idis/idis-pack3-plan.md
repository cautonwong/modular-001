# IDIS Pack 3 开发规划

本文把四份文档拆成可落地的阶段、文件、数据结构、对象 ID 和验收项。
四份文档是 IDIS P3-OBJ Ed.1.0、IDIS P3-IP-PROF-X Ed.1.0、DLMS Blue Book Ed14、DLMS Green Book Ed10。
规划对象是 `/home/edge/modular-001`，不改变现有 698/645 产品。

## 0. 目标与最小路径

目标是把 IDIS P3 的对象模型和 IP profile，按 DLMS 的协议语义，落进现有工程。

本轮范围固定。

- 单相 104 和三相 105 都做。
- Ethernet、G3、GPRS 三种 medium 都做。
- M-Bus 扩展 M 也做，wired 和 wireless 作为两个构建选项，计划都覆盖。
- 两份 IDIS 文本里的每个具体 OBIS 都必须有处置，不能漏。
- 只做规划和文档，不改代码。

结论。

1. 对象模型主表解析出 356 个对象、1893 条属性或方法行；展开到全部 OBIS 后是 1979 条成员行。两份 IDIS 文本一共 362 个唯一具体 OBIS，另有 24 个通配模式。171 个 BASIC 对象中，104 是 134 M / 16 O / 20 NA，105 是 154 M / 16 O；另有 1 个 PQ status 的 OBIS 冲突待确认。
2. 不手写对象表。用 `all_obis.csv` 和 `object_model.csv` 生成 `nd_idis_ids.h` 的 OBIS 符号；对象行为由 target 的约 30 个 IC 处理器用 `switch (class_id)` 和 OBIS 分支实现。领域值由类处理器直接调用 domain、端口或 infra（仅 target）。
3. 代码落在 `components/protocol/dlms`、`components/services/ip`、`components/protocol/mbus` 和六个产品 target。所有 COSEM 类和 OBIS 数值只在 `targets/idis_ip_meter/`，`application/adapters/dlms` 只作参考。

全部 OBIS 的清单在 `docs/idis/obis_inventory.md`，逐属性的成员表在 `docs/idis/obis_members.md`。覆盖校验由 `tools/build_obis_inventory.py` 保证。脚本最后做集合比较，raw 文本里的每个具体 OBIS 必须出现在清单里，否则退出 1。`tools/build_obis_members.py` 再保证每个 OBIS 都有属性或方法行，并带 domain 和生命周期。

最小可交付路径是本地光口 HDLC、白名单关联、时钟、电能、费率、告警、两个 load profile。三种 IP medium 和 104/105 双形态在第 7、8 阶段铺开。

## 1. 四份文档的分工

### 1.1 对象模型文档

`IDIS-S03-001 - object model Pack3 Ed1.0 - V3.pdf`，61 页，Excel 导出。

- 主表在第 8 到 43 页。列是 Object/Attribute、Attribute Type、Class、Ver.、OBIS/Default、Public (16)、Preestablished (102)、Management (1)。
- 每行对象头给出 IC、版本、OBIS。对象下面的编号行是属性或方法，编号就是属性号或方法号。
- 104 和 105 是设备类型列。M 表示强制，O 表示可选，NA 表示不适用，M-D/M-M/M-L/M-G/M-E/M-G3/M-I4/M-I6/M-C 表示带扩展条件。
- 第 6 到 7 页定义预定义类型，例如 `object_list_type`、`script9`、`script22`、`capture_object_definition`、`function_status_type`。
- 第 44 到 53 页是事件日志表，第 54 到 60 页是扩展 D/M/L 表。扩展 D 和 M 的对象已按页内顺序配对到 `all_obis.csv`，事件日志表还没有结构化解析。

解析结果在 `docs/idis/object_model.csv`、`object_model_by_class.md`、`all_obis.csv`、`obis_members.csv` 和 `script_tables.csv`。

### 1.2 IP profile 文档

`IDIS-S03-001 Pack3 IP profile-X ed1.0 Hexing Electrical.pdf`，149 页。

| 章节 | 内容 | 对开发的作用 |
|---|---|---|
| 5 | I3、I2 接口和 M-Bus | 确定电表与 HES、子表的边界 |
| 6.1 | 注册、System Title、逻辑设备名 | 设备身份和 SAP |
| 6.2 | 远程费率编程 | Activity Calendar、Script Table、Register Activation |
| 6.3 | 按需抄读 | 费率寄存器、Load Profile、Billing Profile |
| 6.4 | 账单抄读 | Billing Profile |
| 6.5 | 拉闸合闸 | Disconnect Control、脚本、状态机 |
| 6.6 | 时钟同步 | Clock、Clock Time Shift Limit、NTP 可选 |
| 6.7 | 供电质量 | Power Quality 对象和 profile |
| 6.8 | 负荷管理 | Relay Control、Load Management 脚本 |
| 6.9 | 固件升级 | Image Transfer、签名、激活 |
| 6.10 | 表计监视 | 事件日志、告警寄存器 |
| 6.12 | 通信监视 | Communication Log、Event Counter |
| 6.13 | 功能控制 | IDIS Function Control、LPCAP_1/2、IF_LO_2W |
| 7 | 数据模型、事件、告警、Profile、PUSH | 对象行为细节 |
| 8 | 关联、应用层、网络层 | SAP、服务集、IP 配置对象 |
| 9 | 安全 | 密钥、帧计数器、HLS、安全策略 |
| 10 | 事件码 | 事件日志和告警位 |
| 11 | 属性限制 | Push 目的地格式 |
| 12 | 新接口类 | Push setup v1 |

### 1.3 Blue Book 和 Green Book

Blue Book Ed14 是 COSEM 接口类字典。Green Book Ed10 是协议机制。

| 主题 | Blue Book Ed14 | Green Book Ed10 | 用途 |
|---|---|---|---|
| COSEM 基础类 | 4.3.1 到 4.3.9 | 无 | Data、Register、Extended register、Demand、Profile generic |
| 访问控制和安全 | 4.4 | 9.2 | Association LN、Security setup、Push |
| 时间和事件控制 | 4.5 | 无 | Clock、Special days、Activity calendar、Single action、Disconnect |
| 通信配置 | 4.7、4.9、4.13 | 7、10 | IEC HDLC、TCP/UDP、IPv4/IPv6、NTP、G3 |
| M-Bus | 4.8 | 无 | M-Bus client、M-Bus port setup |
| OBIS | 6、7 | 无 | OBIS 结构和对象识别 |
| A-XDR 和数据类型 | 4.1.6 | 9.1.4.5 | 编码规则、null-data、date-time |
| 关联和服务 | 4.4.4 | 4.5、9.1.3、9.1.4、9.1.7 | AARQ、GET、SET、ACTION、ACCESS |
| 安全算法 | 4.4.7 | 9.2.3 | AES-GCM、GMAC、ECDSA、密钥协商、安全套件 |
| HDLC | 4.7.2 | 8 | 光口数据链路、HCS/FCS、分段 |
| IP 传输 | 4.9 | 7.3、7.4 | UDP/TCP wrapper、wPort |
| 通信 profile | 无 | 10 | IP、HDLC、PLC、SMS |
| 编码样例 | 无 | 11、12 | AARQ/AARE 样例，可直接做测试向量 |

IDIS 文档引用 Blue Book Ed12.2 和 Green Book Ed8.2。手里的版本更新，按可用版本读。行为冲突时以 IDIS 要求为准，差异记录在 `docs/idis/edition-deltas.md`。

版本差异必须注意。

| 类 | IDIS 版本 | Blue Book Ed14 当前版本 | 读法 |
|---|---|---|---|
| Push setup，IC 40 | v1 | v2 | 读 5.4.10 的 v1 定义，不读 4.4.8 的 v2 |
| G3-PLC MAC setup，IC 91 | v1 | v2 | 读 5.13.6 的 v1 定义 |
| G3-PLC 6LoWPAN，IC 92 | v1 | v2 | 读 5.13.7 的 v1 定义 |
| Association LN，IC 15 | v3 | v3 | 4.4.4 |
| Security setup，IC 64 | v1 | v1 | 4.4.7 |
| Function control，IC 122 | v0 | v0 | 4.4.10 |
| M-Bus client，IC 72 | v1 | v1 | 4.8.3 |
| NTP setup，IC 100 | v0 | v0 | 4.9.7 |

### 1.4 交叉对照和文档冲突

两份 IDIS 文档不是简单的上下位关系。对象模型给对象和属性，IP profile 给使用方式和强制集合。交叉核对后有几处必须按对象模型或按上下文修正。

这些冲突都在 IDIS 文档内部，或者在同一份对象模型里重复。Blue Book 只定义接口类和 OBIS 结构，不定义这 362 个 OBIS 实例，所以不是 IDIS 与 Blue Book 的对象冲突。Blue Book 的版本差异单独在 1.3 节。

| 项 | 对象模型 | IP profile | 备注，待确认 |
|---|---|---|---|
| Auto connect | `0-0:2.1.0.255`，IC 29，v2 | 8.3 节写 `0-0:2.2.1.255`，表 11 写 `0-0:2.1.0.255` | 暂按 `0-0:2.1.0.255`，待确认 |
| Alarm Register 2 | IC 1，`0-0:97.98.1.255` | 6.7 节写 class_id 3 | 暂按 IC 1，待确认 |
| Push setup On Installation | 表 8 写 `0-7:25.9.0.255` | 6.1.3 节正文先写 `0-7`，随后误写 `0-0.25.7.8.255` | 暂按 `0-7:25.9.0.255`，待确认 |
| Power Quality Profile status | 写 `1-0:96.10.1.255`，与状态命名规律不符 | 表 7 写 `0-0:96.10.4.255` | 暂按 `0-0:96.10.4.255`，待确认 |
| Function control script table | IC 9，`0-0:10.0.111.255` | 表 7 写 IC 19 | 暂按 IC 9，待确认 |
| Fuse supervision | IC 21 和 IC 5 共用 `1-0:31.4.0.255`、`1-0:51.4.0.255`、`1-0:71.4.0.255` | 同一 OBIS | 冲突，挂起，待 Hexing/IDIS 确认 |
| M-Bus 值寄存器 | 扩展 M 写 `0-1:24.2.5.256` 到 `.8.256` | 通道 2 到 4 写 `.255` | 暂按 `.255`，待确认 |
| System Title 示例 | 设备类型表写 104/105 | 6.1.1 示例用 103，且字节 0x66 等于 102 | 暂按 104/105 表，待确认 |
| Device ID 6 | IDIS certification number | 同义 | 同一对象 |
| M-Bus | 扩展 M 的对象齐全 | BASIC 表不含 M-Bus 对象 | 清单保留，首期实现 |

逐项说明。

1. `1-0:31.4.0.255`、`1-0:51.4.0.255`、`1-0:71.4.0.255` 是最严重的冲突。同一份对象模型里，IC 21 的 "Supervision monitor 1/2/3" 和 IC 5 的 "Sliding Average current L1/L2/L3" 都把 `logical_name` 写成同一个 OBIS。COSEM 要求同一逻辑设备内 OBIS 唯一，所以两者不能同时存在。IC 21 的 `monitored_value` 又指向 IC 5 的同名 OBIS，说明原作者可能把监视对象和被监视对象的 OBIS 写混了。需要 Hexing/IDIS 确认哪个对象改号。
2. `0-0:10.0.111.255` 是 IC 9 还是 IC 19。对象名是 script table，Object Model 写 IC 9，IP profile 表 7 写 IC 19。按名字和 Blue Book 的 IC 9 定义，采用 IC 9。这是 IDIS 两份文档之间的冲突。
3. `0-0:96.10.4.255` 是 PQ profile status。Object Model 写 `1-0:96.10.1.255`，破坏了 `0-0:96.10.n.255` 的规律，也和 LP1 status 容易混淆。IP profile 表 7 写 `0-0:96.10.4.255`，采用后者。
4. `0-0:2.2.1.255` 是 Auto connect。IP profile 8.3 节写错，表 11 和 Object Model 都写 `0-0:2.1.0.255`，采用后者。
5. `0-1:24.2.5.256` 到 `.8.256` 是 M-Bus value channel 1 的实例 5 到 8。OBIS 字段最大 255，256 非法；通道 2 到 4 的同位置都写 `.255`，所以按 `.255` 处理。
6. Alarm Register 2 的 class 是 1 还是 3。Object Model 和表 7 写 IC 1，IP profile 6.7 节写 class_id 3，采用 IC 1。
7. Push On Installation 的 OBIS 在 IP profile 6.1.3 节先写 `0-7:25.9.0.255`，随后出现 `0-0.25.7.8.255`，后者是排版错误，采用 `0-7:25.9.0.255`。
8. System Title 示例用 103 和 0x66，与设备类型表 104/105 不一致。以 104/105 表为准。

这些都不是 IDIS 与 Blue Book 的对象定义冲突。Blue Book 只规定类、属性和 OBIS 结构，不规定这台表要实例化哪些 OBIS。Blue Book 的版本差异见 1.3 节。

待确认清单。

| 编号 | 事项 | 当前备注 | 阻塞范围 |
|---|---|---|---|
| C1 | `1-0:31/51/71.4.0.255` 同时属 IC 21 和 IC 5 | 挂起，不建对象 | 熔丝监视、Sliding Average current |
| C2 | `0-0:10.0.111.255` 的 IC 是 9 还是 19 | 暂按 IC 9 | 功能控制脚本表 |
| C3 | PQ profile status 用 `0-0:96.10.4.255` 还是 `1-0:96.10.1.255` | 暂按 `0-0:96.10.4.255` | PQ profile |
| C4 | Auto connect 用 `0-0:2.1.0.255` 还是 `0-0:2.2.1.255` | 暂按 `0-0:2.1.0.255` | 三种 medium 的连接管理 |
| C5 | M-Bus 值 `0-1:24.2.5.256` 到 `.8.256` | 暂按 `.255` | M-Bus channel 1 值寄存器 |
| C6 | Alarm Register 2 的 IC 是 1 还是 3 | 暂按 IC 1 | 告警 |
| C7 | Push On Installation 的 OBIS | 暂按 `0-7:25.9.0.255` | PUSH |
| C8 | System Title 示例的 103/0x66 | 暂按 104/105 表 | 设备身份 |
| C9 | M-Bus client channel 3/4 版本 0 还是 1 | 暂按 v1 | M-Bus client ch3/4 |
| C10 | M-Bus event object `0-0:96.11.3.255` 版本 0 还是 1 | 暂按 v0 | M-Bus 事件 |
| C11 | IC 70 方法 2 叫 `remote_connect` 还是 `remote_reconnect` | 暂按方法号 2，名字待确认 | 拉闸脚本 |
| C12 | IC 64 方法 2 叫 `global_key_transfer` 还是 `key_transfer` | 暂按方法号 2，名字待确认 | 安全键管理 |
| C13 | IC 19 属性 9 叫 `pass_p3` 还是 `pass_w5` | 暂按 `pass_p3` | 本地口 |
| C14 | PQ Profile 容量对象模型写 960，IP profile 要求 1152 | 暂按 1152 | PQ profile |
| S1 | MDI reset 脚本 1 的动作列表 | 挂起，不实现动作 | Billing Profile |
| S2 | Image activation 脚本 1 的参数 | 挂起，不实现动作 | 固件激活 |
| S3 | 费率脚本 `*` 和 `[1..2]` 占位 | 暂按占位实现，待确认 | 费率切换 |
| S4 | M-Bus profile control script `0-b:10.0.110.255` | 挂起，不实现脚本 | M-Bus profile |

C1、S1、S2、S4 是硬阻塞。C2 到 C8 是工作假设，可以按备注先做，等确认后改一行表项。

### 1.5 Blue Book 类定义交叉验证

`tools/validate_bluebook.py` 把 `obis_members.csv` 和 Blue Book Ed14 的类定义逐版本对照，报告在 `docs/idis/bluebook_class_check.md`。比较了 42 个 IDIS 使用的类版本，24 个有差异。

关键发现。

1. **Profile Generic 缺少 capture 方法。** Blue Book 4.3.6 的 IC 7 v1 有可选方法 2 `capture`。IDIS 对象模型没有打印这一行，但 IP profile 7.6 明确说账单捕获通过 `capture` 方法触发。矩阵已为 22 个 IC 7 对象补上方法 2，来源标为 `Blue Book 4.3.6`。MDI reset 脚本 1 的工作假设改为 ACTION class 7 方法 2 `capture`。
2. **Profile Generic v0 缺少方法 3/4。** 两个 display 对象 `0-0:21.0.1.255`、`0-0:21.0.2.255` 是 IC 7 v0。Blue Book v0 把 `get_buffer_by_range`（方法 3）和 `get_buffer_by_index`（方法 4）列为强制。矩阵已补上这 4 行。
3. **IDIS 省略的 Blue Book 可选方法。** IC 6 的 `add_register`、`add_mask`、`delete_mask`；IC 8 的 6 个时钟调整方法；IC 11 的 `insert`、`delete`；IC 122 的 `add_function`、`remove_function`。IDIS 用 SET 属性和脚本替代，首期不实现，CTI 声明不支持。
4. **IDIS 扩展。** Push setup v1 多出属性 11 `gateway_prefix`；TCP-UDP setup 的属性名是 `TCP-UDP_port`；M-Bus client 多出属性 13 `configuration` 和 14 `encryption_key_status`；G3 6LoWPAN 多出属性 7 和 9。按 IDIS 对象模型实现，不按 Blue Book 删减。
5. **名字差异。** IDIS 和 Blue Book 对同一编号使用不同拼写，例如 `daylights_savings_*` 对 `daylight_savings_*`，`global_key_transfer` 对 `key_transfer`，`remote_connect` 对 `remote_reconnect`，`pass_p3` 对 `pass_w5`，`lenght` 对 `length`，`treshold` 对 `threshold`。对象清单和 CTI 用 IDIS 名字，代码内部可以用 Blue Book 规范名，但必须有一张映射表。
6. **IC 15 v3 和 IC 17 v0 没有被脚本解析。** Blue Book 的 Association LN v3 和 SAP assignment 表头和脚本的匹配规则不同。IDIS 矩阵中的 11 个属性、6 个方法，以及 2 个属性、1 个方法，已人工对照，没有缺项。后续把这两个类补进解析器。
7. **扩展 M 和主表的版本不一致。** `0-3/4:24.1.0.255` 主表写 class 72 v0，扩展 M 写 v1；`0-0:96.11.3.255` 主表写 class 1 v0，扩展 M 写 v1。分别按 v1 和 v0 工作，列入 C9、C10 待确认。

## 2. 现有工程盘点

| 现有资产 | 位置 | 能复用什么 | 缺口 |
|---|---|---|---|
| 电能账本 | `domain/metering/energy.h` | 正向/反向、13 个费率槽、整数加脉冲 | 无功、视在、需量、瞬时量 |
| 费率表 | `domain/tariff/tariff.h` | 14 季、8 日表、14 时段、20 假日、12 费率 | COSEM Activity Calendar 的被动/主动表和脚本 |
| 事件 | `domain/events/*.h` | 去抖、过流、开盖、掉电、零线 | IDIS 事件码、告警位、电压暂降/暂升、通信事件 |
| 冻结 | `domain/freeze/*.h` | 周期、月、结算、上电补冻结 | IDIS Billing Profile 的 13 个月缓冲 |
| 负荷控制 | `domain/load_control/load_control.h` | 继电器命令状态机、反馈 | Disconnect Control 的 0/1/2 状态和脚本 |
| 显示 | `domain/display/*.h` | 背光端口 | 显示对象，首期可不做 |
| 协议组件样板 | `components/protocol/dl698`, `dl645` | component.yaml、nd_channel、nd_bus、host 测试 | DLMS 端口和对象层 |
| legacy DLMS | `application/adapters/dlms/pkg_dlms.c` | A-XDR 和 HDLC 的参考实现 | 全局状态、无组件边界，不能作为底座 |
| 加密 | `infra/security/crypto` | AES-GCM、ECDSA、SHA-2、DRBG | 没有公开头，需要端口包装 |
| 存储 | `domain/common/store.h`, `nd_parameter_store_t` | 字节偏移和 16 位 ID 两种端口 | profile 环形缓冲、掉电安全 |
| 测试 | `tests/CMakeLists.txt` + Unity | host 编译、ctest | 协议一致性测试和 IP 假栈 |
| IP 栈 | 无 | 无 | 三种 medium 各需一套：Ethernet 用 lwIP，G3 用 6LoWPAN 栈，GPRS 用 PPP/Modem 栈；`nd_ip_port_t` 隔离 |

现有 `targets/stategrid_meter` 是国网单相表，走 698。IDIS IP profile 是另一条产品线，不能把 DLMS 塞进这个 target 的 recipe。

### 2.1 domain 与 IDIS 对象的对应

| 现有 domain 或组件 | IDIS 对象组 | 生命周期入口 |
|---|---|---|
| `domain/metering` | 电能 `1-0:[1-8].8.*`、合计 `1-0:15/16.8.*` | 计量前端 → 能量账本 → target 适配 → `domain/metering` energy API |
| `domain/metering` 测量 | 瞬时/平均电压电流功率 `1-0:(31/32/51/52/71/72/90).(7/24).*` | RN8209/ADC → target 适配 → `domain/metering` instantaneous API |
| `domain/metering/demand` | 需量 `1-0:[1-4].4.0.255`、最大需量 `1-0:[1-4/9/10].6.*` | 脉冲 → 需量聚合 → target 适配 → register |
| `domain/tariff` | Activity Calendar `0-0:13.0.0.255`、Special Days `0-0:11.0.0.255`、Register Activation `0-0:14.0.1/2.255`、Script Table `0-0:10.0.100.255`、Active Tariff `0-0:96.14.0.255` | EEPROM → 费率表 → target tariff_lookup → 计量槽位 → IDIS 对象 |
| `domain/events` | 告警寄存器 `0-0:97.98.*`、事件对象 `0-0:96.11.*`、事件日志 `0-0:99.98.*`、PQ `1-0:99.14.0.255` | 板级/计量输入 → 事件检测 → target 适配 → 告警/日志/PUSH |
| `domain/freeze` | Billing Profile `0-0:98.1.0.255`、Load Profile 1/2 `1-0:99.1/2.0.255` | 调度 → 冻结计划 → target 适配 → profile store |
| `domain/load_control` | Disconnect Control `0-0:96.3.10.255`、Limiter `0-0:17.0.0.255`、拉闸/负荷脚本 | 脚本/调度 → `domain/load_control` relay API → 状态机 → target relay |
| `domain/display` | General/alternate display `0-0:21.0.1/2.255`、Consumer Message `0-0:96.13.*` | 显示模型 → target LCD，可选 |
| `domain/common/calendar` | Clock `0-0:1.0.0.255`、Local Time/Date `1-0:0.9.1/2.255`、Time Shift Limit `1-0:0.9.11.255` | RTC → 日历 → target clock port → clock 对象 |
| `application/upgrade` | Image Transfer `0-0:44.0.0.255`、固件版本 `1-0:0.2.*` | DLMS 下载 → target flash → 签名校验 → bootloader，延期 |
| `infra/security/crypto` + target security | Security setup `0-0:43.0.0.255`、帧计数器 `0-0:43.1.*` | AARQ/HLS → 安全上下文 → `nd_crypto_port`；ESAM 在 target |
| `components/services/ip` | TCP-UDP `0-0:25.0.0.255`、IPv4/6、MAC、PPP/GPRS、G3 | 对象配置 → `nd_ip_port` → target 协议栈 |
| `targets` 产品配置 | Device ID `0-0:96.1.*`、LDN `0-0:42.0.0.255`、System Title | 工装/参数区 → `nd_idis_system` |
| 新 M-Bus 组件 | 扩展 M `0-x:24.*` 等 475 行 | M-Bus 驱动 → M-Bus client/values/profiles，首期实现 |

### 2.2 domain 契约和缺口

`obis_domain_embedding.csv` 和 `domain_member_coverage.csv` 把 1979 条成员逐条标到 domain、M-Bus 或 target/protocol。只有 230 条是现有 domain 纯复用，703 条部分复用，1001 条需要新实现，45 条被 C1 阻塞。

| owner | 成员 | 含义 |
|---|---:|---|
| domain | 1121 | 由现有或新增 domain 状态支撑 |
| M-Bus 有界上下文 | 475 | 独立 M-Bus 模型，不塞进 metering |
| target/protocol | 383 | 网络、Push、关联、安全、产品、显示、升级 |

新增 domain 契约：

| 契约 | 数据结构 | 支撑对象 |
|---|---|---|
| `domain/metering/energy_set.h` | `nd_energy_set_t`、`nd_energy_kind_t` | 电能 228 条 |
| `domain/metering/measurement.h` | `nd_measurement_value_t` | 瞬时量 122 条 |
| `domain/metering/demand_history.h` | `nd_demand_history_t` | 需量历史和状态 |
| `domain/tariff/activity_calendar.h` | `nd_activity_calendar_t`、`nd_calendar_bank_t` | IC20、IC11、IC9 |
| `domain/freeze/capture.h` | `nd_capture_value_t`、`nd_capture_snapshot_t` | Billing、LP、PQ、日志 |
| `domain/events/event_record.h` | `nd_event_record_t` | 事件、告警、日志 |
| `domain/events/event_log.h` | `nd_event_log_t` | 事件日志、计数器 |
| `domain/common/profile_status.h` | IDIS 表 20 状态位 | Profile status |
| `domain/load_control/disconnect.h` | `nd_disconnect_snapshot_t` | IC70、IC71 |
| `domain/common/clock_value.h` | `nd_clock_value_t` | Clock、Local Time、时间戳 |

逐 OBIS 的数据结构、domain 组件、现有代码锚点和缺口见 `obis_domain_embedding.csv`。跨 domain 链见 `domain_logic_chains.md`，链路模板见 `chain_templates.csv`。

## 3. 目标架构

### 3.1 组件划分

```text
components/protocol/dlms/      DLMS 线上协议
  include/nd_axdr.h            A-XDR 流式编解码
  include/nd_cosem_port.h      COSEM port：get/set/action、nd_obis_t
  include/nd_dlms_server.h     关联、APDU、服务分发、错误码
  include/nd_dlms_assoc.h      关联状态机、HLS 验证点、SAP 访问
  include/nd_dlms_apdu.h       AARQ/AARE 最小 APDU 编解码
  include/nd_dlms_security.h   安全上下文和密码端口
  include/nd_dlms_link.h       HDLC / wrapper 链路端口
  src/...                      APDU、关联、安全、链路；没有类实现，没有对象表

components/services/ip/        IP 传输端口，只有头文件
  include/nd_ip_port.h

components/protocol/mbus/      M-Bus 帧、链路和安全
  include/nd_mbus.h            M-Bus 帧、链路端口
  src/nd_mbus_master.c         wired M-Bus，FT1.2，2400 E,8,1
  src/nd_mbus_wireless.c       wireless M-Bus，C1/C2/T1/T2，FT3
  src/nd_mbus_security.c       AES-CBC/GCM，SITP 键传输

products/
  meter_electricity_idis_104_eth/product.yaml
  meter_electricity_idis_104_g3/product.yaml
  meter_electricity_idis_104_gprs/product.yaml
  meter_electricity_idis_105_eth/product.yaml
  meter_electricity_idis_105_g3/product.yaml
  meter_electricity_idis_105_gprs/product.yaml
targets/idis_ip_meter/
  cosem/
    nd_cosem_classes.h          class_id 常量
    nd_cosem_port.c             switch (class_id)，调用类处理器
    classes/                    IC 1、3、4、5、6、7、8、9、11、15、17、18、20、21、22、23、27、28、29、40、41、42、43、44、45、47、48、64、70、71、72、90、91、92、100、122
    nd_idis_alarm.c             告警寄存器、描述符、监视器
    nd_idis_push.c              Push setup v1 + Data Notification
    nd_idis_function.c          功能控制、脚本表
    nd_idis_system.c            System Title、LDN、SAP、CTI
  mapper_idis/
    nd_idis_ids.h               OBIS 数值定义；代码里唯一允许写 OBIS 数值的目录
  common/                       组合根、持久化、共享初始化
  board/                        board_io、EEPROM、继电器、计量前端
  soc/                          SoC 中断和时钟
  rtos/                         RTOS 适配
  security/                     ESAM 和产品安全
  net_ethernet.c                lwIP 适配
  net_g3.c                      G3 6LoWPAN 适配
  net_gprs.c                    PPP/GPRS 适配
  mbus_wired.c / mbus_wireless.c
```

依赖方向按 `tools/check_components.py` 的规则。

- `protocol` 只依赖 `core`、`domain`、`application`、`protocol`、`services`，不 include `infra`、`platform`、`targets`。
- `protocol.dlms` 只定义 `nd_cosem_port_t`，不定义类、类注册表或对象表。class_id 在 APDU 里是 `uint16_t`，DLMS 原样传给 port。
- `protocol.mbus` 不直接操作 UART 或无线射频，只调用 `nd_mbus_link_t`；target 绑定具体收发器。
- 组合根在 `targets/idis_ip_meter`。类处理器在 target，按 OBIS 直接调用 `domain/metering`、`domain/tariff`、`domain/load_control`、`domain/events`、`domain/freeze`，或调用 `nd_ip_port_t`、`nd_dlms_link_t`、`nd_mbus_link_t`、`nd_crypto_port_t`。
- board 实现留在 target，不放进 `infra/board`。
- `application/adapters/dlms` 继续留在 staging，不参与编译。

代码边界用 lint 固定。

- `components/` 下禁止 `classes/`、`nd_ic_*` 类处理器、`nd_cosem_object*` 和对象表。
- `targets/idis_ip_meter/mapper_idis/` 是唯一允许写 OBIS 数值的代码目录。
- `targets/idis_ip_meter/cosem/classes/` 只引用 `ND_OBIS_*` 符号，不写 OBIS 数值字面量。
- DLMS 组件只依赖 `nd_cosem_port_t`，不 include target 的类头文件。

### 3.2 端口

```c
/* components/protocol/dlms/include/nd_cosem_port.h */
typedef struct {
    void *ctx;
    int (*get)(void *ctx, uint8_t client_sap, uint16_t class_id,
               const nd_obis_t *ln, uint8_t attribute_id,
               const nd_axdr_reader_t *selector, nd_axdr_writer_t *out);
    int (*set)(void *ctx, uint8_t client_sap, uint16_t class_id,
               const nd_obis_t *ln, uint8_t attribute_id,
               nd_axdr_reader_t *in);
    int (*action)(void *ctx, uint8_t client_sap, uint16_t class_id,
                  const nd_obis_t *ln, uint8_t method_id,
                  nd_axdr_reader_t *in, nd_axdr_writer_t *out);
} nd_cosem_port_t;

/* components/protocol/dlms/include/nd_dlms_security.h */
typedef struct {
    void *ctx;
    int (*aes_gcm_encrypt)(void *ctx, const uint8_t key[16],
                           const uint8_t *iv, size_t iv_len,
                           const uint8_t *aad, size_t aad_len,
                           const uint8_t *in, size_t len,
                           uint8_t *out, uint8_t tag[16]);
    int (*aes_gcm_decrypt)(void *ctx, const uint8_t key[16],
                           const uint8_t *iv, size_t iv_len,
                           const uint8_t *aad, size_t aad_len,
                           const uint8_t *in, size_t len,
                           uint8_t *out, const uint8_t tag[16]);
    int (*sha256)(void *ctx, const uint8_t *in, size_t len, uint8_t out[32]);
    int (*ecdsa_verify)(void *ctx, const uint8_t *pub, size_t pub_len,
                        const uint8_t *hash, size_t hash_len,
                        const uint8_t *sig, size_t sig_len);
    int (*random)(void *ctx, uint8_t *out, size_t len);
} nd_crypto_port_t;
```

`nd_dlms_server_create` 只拿 `nd_cosem_port_t`。DLMS 的服务层不查对象、不查类注册表，GET/SET/ACTION 全部调用这个 port。`nd_obis_t`、`nd_axdr_reader_t`、`nd_axdr_writer_t` 由 DLMS 定义，target 的 port 实现和类处理器直接使用。

`nd_store_t` 复用 `domain/common/store.h`。`nd_ip_port_t` 由 IP 组件定义，见第 7 阶段。

### 3.3 设备类型和 medium

两种设备类型和三种 medium 都在首期范围。配置在构建期选定，不做运行期切换。

```c
typedef enum {
    ND_IDIS_DEVICE_104 = 104,   /* 单相 IP 表 */
    ND_IDIS_DEVICE_105 = 105    /* 三相 IP 表 */
} nd_idis_device_type_t;

typedef enum {
    ND_IDIS_MEDIUM_ETHERNET,
    ND_IDIS_MEDIUM_G3,
    ND_IDIS_MEDIUM_GPRS
} nd_idis_medium_t;

typedef enum {
    ND_IDIS_MBUS_NONE = 0,
    ND_IDIS_MBUS_WIRED = 1u << 0,
    ND_IDIS_MBUS_WIRELESS = 1u << 1,
    ND_IDIS_MBUS_BOTH = ND_IDIS_MBUS_WIRED | ND_IDIS_MBUS_WIRELESS
} nd_idis_mbus_mode_t;

typedef struct {
    nd_idis_device_type_t device;
    nd_idis_medium_t medium;
    nd_idis_mbus_mode_t mbus;
    uint16_t extensions;   /* D、M、L、C 扩展位 */
    uint8_t ip_version;    /* 4 或 6 */
} nd_idis_profile_config_t;
```

对象是否存在由 target 的编译期配置和类处理器分支决定，不在运行期用掩码表过滤。104/105 用 `ND_IDIS_DEVICE` 宏选择，medium 由 target 选择编译对应类；运行期的 `nd_idis_profile_config_t` 只用于 CTI、身份和行为分支。

产品矩阵是六个 target。共享代码在 `targets/idis_ip_meter/`，每个 target 只选 medium 适配和板级文件。

| target | 设备 | medium | 主要对象 |
|---|---|---|---|
| `meter_electricity_idis_104_eth` | 104 | Ethernet | MAC、Auto connect、TCP/UDP、IPv4 或 IPv6 |
| `meter_electricity_idis_104_g3` | 104 | G3 | G3 MAC 90/91/92、MAC 43、Auto connect |
| `meter_electricity_idis_104_gprs` | 104 | GPRS | PPP 44、GPRS 45、Modem 27、Auto answer 28、Auto connect 29、GSM 47 |
| `meter_electricity_idis_105_eth` | 105 | Ethernet | 同上，加 L2/L3 对象 |
| `meter_electricity_idis_105_g3` | 105 | G3 | 同上，加 L2/L3 对象 |
| `meter_electricity_idis_105_gprs` | 105 | GPRS | 同上，加 L2/L3 对象 |

`docs/device-model.md` 的规则继续生效。board 和 medium 都是构建期选择，target 直接调用具体实现，不做运行期 `nd_board_ops` 或 `nd_net_ops`。六个 target 的硬件前提和缺口在 `docs/idis/target_matrix.md`。

M-Bus 不是第七个 medium。它是扩展 M，打开 `extensions` 的 M 位，`mbus` 是位掩码，wired 和 wireless 都做，可以单独启用也可以同时启用。每个 target 可以带 M-Bus，硬件模块按板级选择，不增加 target 维度。若 wired 和 wireless 需要不同板卡，用两个 board 变体，仍然共用 target 主体。

### 3.4 现有组件的扩展规则

逐 domain 的现有契约、扩展点、建议接口和开闭原则分类见 `docs/idis/domain_extension_points.md`。缺口量化见 `docs/idis/domain-preparation.md`，状态模型见 `docs/idis/domain-state-models.md`。本节只给总规则。

现有 `domain/*` 和 `components/*` 被 698/645 产品使用，IDIS 只做扩展，不改它们的默认行为、结构体大小、持久化布局和协议默认值。优先级：

1. target adapter + 消费者定义的 port。
2. 新模块或新聚合。
3. 现有 domain 的加法式查询 API 和 snapshot。
4. 修改共享组件，仅限 bug、安全或所有产品都需要的通用能力。

具体约定：

- `nd_demand_t` 不新增 IDIS 专用字段；已有 `nd_demand_snapshot_t`、`nd_demand_reset`、`nd_demand_next_period`，新增 `nd_demand_history_t`。
- 瞬时量已建立 `domain/metering/measurement.h`，不把 IDIS 字段塞进 `mbase_control_block_t`。
- 完整 Activity Calendar 已建立 `domain/tariff/activity_calendar.h` 的 `nd_activity_calendar_t`，旧 `nd_tariff_table_t` 保持给现有产品。
- IDIS 事件码、告警位、Alarm Register/Descriptor/Monitor 放 target event engine，不进 `domain/events`。
- IDIS profile 记录格式放 target profile store，不改 698 冻结记录。
- IC70 用 `domain/load_control/disconnect.h`，target 只做 relay 和 COSEM 映射，不改 `load_control_state_t` 的语义。
- 新组件 `protocol.dlms`、`protocol.mbus`、`services.ip` 从第一天按通用契约设计，不出现 IDIS 专用代码。
- target 类处理器可以直接调 `infra` 的 board、EEPROM、SPI flash、ESAM、RN8209；如果要跨 target 复用或 host 测试，再加 adapter/port。`components/`、`domain/`、`application/` 仍然不能 include `infra` 或 `targets`。

共享组件改动必须同时满足：能力对所有产品成立；旧函数、旧结构、旧默认值、旧持久化布局不变；全部产品契约测试通过。否则用 adapter、新模块或 target state。

### 3.5 domain 组件和嵌入

依赖方向：

```text
target COSEM class
  -> domain 语义 API
  -> domain/common 基础类型

target COSEM class
  -> port（measurement/clock/profile/mbus/ip/crypto）
  -> target adapter
  -> infra / board

domain 不 include target、infra、components/protocol/dlms
```

| domain 组件 | 现有代码 | 新增契约 | 主要调用者 |
|---|---|---|---|
| `domain/metering` | `metering.h`、`energy.h` | `energy_set.h`、`measurement.h` | IC3/4/5、profile capture |
| `domain/metering/demand` | `demand.h` | `demand_history.h` | IC4/5 |
| `domain/tariff` | `tariff.h` | `activity_calendar.h` | IC20/11/9、IC3 tariff slots |
| `domain/events` | 检测器 | `event_record.h` | IC1 event、IC7 log、Alarm |
| `domain/freeze` | `schedule.h`、`backfill.h`、`sequence.h` | `capture.h` | Billing、LP、PQ |
| `domain/load_control` | `load_control.h`、`relay_status.h` | `disconnect.h` | IC70/71 |
| `domain/common` | `calendar.h`、`store.h`、`parameter_store.h` | `clock_value.h` | 所有时间/持久化 |

嵌入规则：

1. 类处理器按 `ND_OBIS_*` 选择 domain 操作，不自己算电能、需量、费率、事件。
2. 一个属性跨多个 domain 时，target 做组合，domain 不互相 include。
3. domain 返回语义值或 snapshot，A-XDR 编码只在 target 类。
4. 持久化格式在 target，domain 结构体是可序列化的定长值。
5. target adapter 只做硬件/存储/协议绑定，不写业务判断。
6. 新 domain 代码只加法，不改旧结构体布局和默认值。
7. 组件按 component.yaml 和版本发布；IDIS 代码只进 `targets/idis_ip_meter` 和新增 domain 契约，不改 698/645 target。
8. 共享组件只做加法 API；旧产品用旧 API 和旧默认值，回归测试独立。

## 4. 数据模型

逐 OBIS、逐属性/方法的数据结构和逻辑链在 `docs/idis/obis_logic_chains.md` 和 `docs/idis/obis_logic_chains.csv`。本节只给共用数据形状，具体对象的状态所有者、domain 依赖和现有代码锚点以这两份文件为准。

### 4.1 A-XDR 流式模型

不使用动态值树。编解码直接读写 APDU 缓冲。

```c
typedef struct {
    uint8_t *buf;
    size_t cap;
    size_t len;
    int err;
} nd_axdr_writer_t;

typedef struct {
    const uint8_t *buf;
    size_t len;
    size_t pos;
    int err;
} nd_axdr_reader_t;

void nd_axdr_writer_init(nd_axdr_writer_t *w, uint8_t *buf, size_t cap);
void nd_axdr_put_u8(nd_axdr_writer_t *w, uint8_t value);
void nd_axdr_put_u16(nd_axdr_writer_t *w, uint16_t value);
void nd_axdr_put_u32(nd_axdr_writer_t *w, uint32_t value);
void nd_axdr_put_i64(nd_axdr_writer_t *w, int64_t value);
void nd_axdr_put_octets(nd_axdr_writer_t *w, const uint8_t *data, size_t len);
void nd_axdr_put_array(nd_axdr_writer_t *w, size_t count);
void nd_axdr_put_structure(nd_axdr_writer_t *w, size_t count);
void nd_axdr_put_null(nd_axdr_writer_t *w);
```

读取侧对应 `nd_axdr_get_*`、`nd_axdr_skip`、`nd_axdr_enter`、`nd_axdr_leave`。
标量类型覆盖 `null`、`array`、`structure`、`boolean`、`double-long`、`double-long-unsigned`、`octet-string`、`visible-string`、`integer`、`long`、`unsigned`、`long-unsigned`、`long64`、`long64-unsigned`、`enum`、`float32`、`float64`、`date-time`、`date`、`time`。

关键类型。

```c
typedef struct {
    uint8_t a, b, c, d, e, f;
} nd_obis_t;

typedef struct {
    int8_t scaler;
    uint8_t unit;
} nd_scaler_unit_t;

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t day_of_week;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint8_t hundredths;
    int16_t deviation;
    uint8_t status;
} nd_dlms_datetime_t;
```

### 4.2 COSEM port 和访问控制

DLMS 只声明 `nd_cosem_port_t`，port 的实现和所有类都在 target。没有对象表，没有 class_id 到对象的索引，没有按 OBIS 的二分查找。

`nd_dlms_server` 收到 GET/SET/ACTION 后，把 APDU 里的 class_id、logical_name、attribute/method id、当前关联的 client_sap 和 A-XDR 流直接交给 port。port 不知道 APDU 结构，只处理对象语义。

target 的 `nd_cosem_port.c` 按 class_id 分派。

```c
int nd_cosem_port_get(void *ctx, uint8_t client_sap, uint16_t class_id,
                      const nd_obis_t *ln, uint8_t attr,
                      const nd_axdr_reader_t *sel, nd_axdr_writer_t *out)
{
    switch (class_id) {
    case ND_IC_DATA:          return nd_ic_data_get(ctx, client_sap, ln, attr, sel, out);
    case ND_IC_REGISTER:      return nd_ic_register_get(ctx, client_sap, ln, attr, sel, out);
    case ND_IC_PROFILE_GENERIC:
                              return nd_ic_profile_get(ctx, client_sap, ln, attr, sel, out);
    case ND_IC_CLOCK:         return nd_ic_clock_get(ctx, client_sap, ln, attr, sel, out);
    case ND_IC_SCRIPT_TABLE:  return nd_ic_script_get(ctx, client_sap, ln, attr, sel, out);
    default:                  return ND_ERR_OBJECT_UNDEFINED;
    }
}
```

类处理器再按 OBIS 调用 domain、端口或 infra（仅 target）。

```c
int nd_ic_register_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                       uint8_t attr, const nd_axdr_reader_t *sel,
                       nd_axdr_writer_t *out)
{
    if (nd_obis_eq(ln, ND_OBIS_ACTIVE_ENERGY_IMPORT)) {
        if (!nd_ic_access(ln, attr, ND_ACCESS_GET, client_sap))
            return ND_ERR_ACCESS_DENIED;
        return nd_domain_energy_get(ctx, ND_ENERGY_IMPORT, attr, out);
    }
    if (nd_obis_eq(ln, ND_OBIS_REACTIVE_ENERGY_IMPORT)) {
        if (!nd_ic_access(ln, attr, ND_ACCESS_GET, client_sap))
            return ND_ERR_ACCESS_DENIED;
        return nd_domain_energy_get(ctx, ND_ENERGY_REACTIVE_IMPORT, attr, out);
    }
    return ND_ERR_OBJECT_UNDEFINED;
}
```

访问权限由类处理器按 OBIS 和当前 SAP 判断，拒绝时返回 `ND_ERR_ACCESS_DENIED`。没有属性描述表。

```c
#define ND_ACCESS_NONE   0u
#define ND_ACCESS_GET    1u
#define ND_ACCESS_SET    2u
#define ND_ACCESS_ACTION 4u
```

port 的错误码直接对应 DLMS 服务错误。

| 返回值 | DLMS 错误 |
|---|---|
| `ND_OK` | 成功 |
| `ND_ERR_OBJECT_UNDEFINED` | object undefined，2 |
| `ND_ERR_ACCESS_DENIED` | access denied，3 |
| `ND_ERR_ATTRIBUTE_UNDEFINED` | attribute undefined，6 |
| `ND_ERR_TYPE_MISMATCH` | type mismatch，8 |
| `ND_ERR_OPERATION_NOT_POSSIBLE` | operation not possible |

### 4.3 类处理器

没有 `nd_cosem_class_ops_t`，没有 `nd_cosem_class()`，也没有类注册表。每个 IC 一个文件，导出普通函数；port 的 `switch (class_id)` 直接调用。类内部再按 OBIS 分支，调用 domain、端口或 infra（仅 target）。

class_id 常量在 `targets/idis_ip_meter/cosem/nd_cosem_classes.h`。类处理器在 `targets/idis_ip_meter/cosem/classes/`。

| IC | 名称 | 属性 | 方法 | 用途 |
|---|---|---|---|---|
| 1 | Data | 1 logical_name, 2 value | 无 | 设备 ID、告警寄存器、事件对象、事件计数器 |
| 3 | Register | 1 ln, 2 value, 3 scaler_unit | 1 reset | 电能、瞬时量、阈值、时钟偏移限值 |
| 4 | Extended register | 1 ln, 2 value, 3 scaler_unit, 4 status, 5 capture_time | 1 reset | 最大需量 |
| 5 | Demand register | 1 ln, 2 current_average_value, 3 last_average_value, 4 scaler_unit, 5 status | 无 | 需量 |
| 6 | Register activation | 1 ln, 2 register_assignment, 3 mask_list, 4 active_mask | add/remove mask | 费率切换 |
| 7 | Profile generic | 1 ln, 2 buffer, 3 capture_objects, 4 capture_period, 5 sort_method, 6 sort_object, 7 entries_in_use, 8 profile_entries | 1 reset | Load/Billing/Event/PQ |
| 8 | Clock | 1 ln, 2 time, 3 time_zone, 4 status, 5 DST begin, 6 DST end, 7 DST deviation, 8 DST enabled, 9 clock_base | 无 | 时钟 |
| 9 | Script table | 1 ln, 2 scripts | 1 execute | 费率、拉闸、功能控制、PUSH |
| 11 | Special days | 1 ln, 2 entries | 无 | 假日 |
| 15 | Association LN | 1 ln, 2 object_list, 3 associated_partners_id, 4 application_context_name, 5 xDLMS_context_info, 6 auth_mechanism, 7 secret, 8 association_status, 9 security_setup_reference, 10 user_list, 11 current_user | HLS 认证、改密 | 关联 |
| 17 | SAP assignment | 1 ln, 2 SAP_assignment_list | 1 connect_logical_device | SAP |
| 18 | Image transfer | 1 ln, 2 image_block_size, 3 block_status, 4 first_missing_block, 5 transfer_enabled, 6 transfer_status, 7 activate_info | initiate, block_transfer, verify, activate | 固件 |
| 20 | Activity calendar | 1 ln, 2 name_active, 3 season_active, 4 week_active, 5 day_active, 6 name_passive, 7 season_passive, 8 week_passive, 9 day_passive, 10 activate_time | 1 activate_passive_calendar | 费率/拉闸/负荷日历 |
| 21 | Register monitor | 1 ln, 2 thresholds, 3 monitored_value, 4 actions | 无 | 告警监视 |
| 22 | Single action schedule | 1 ln, 2 executed_script, 3 type, 4 execution_time | 1 execute | 定时脚本 |
| 23 | IEC HDLC setup | 1 ln, 2 comm_speed, 3 window_tx, 4 window_rx, 5 max_info_tx, 6 max_info_rx, 7 inter_octet_timeout, 8 inactivity_timeout, 9 device_address | 无 | 光口 |
| 27 | Modem configuration | 见对象模型 | 无 | GPRS |
| 28 | Auto answer | 见对象模型 | 无 | GPRS |
| 29 | Auto connect | 见对象模型 | 无 | Ethernet/G3/GPRS |
| 40 | Push setup v1 | 1 ln, 2 push_object_list, 3 destination, 4 window, 5 randomisation, 6 retries, 7 repetition_delay, 8 port_reference, 9 push_client_SAP, 10 protection, 11 gateway_prefix | 1 push | PUSH |
| 41 | TCP-UDP setup | 1 ln, 2 port, 3 IP_reference, 4 MSS, 5 nb_conn, 6 inactivity_timeout | 无 | IP |
| 42 | IPv4 setup | 1 ln, 2 DL_reference, 3 IP_address, 4 multicast, 5 options, 6 subnet, 7 gateway, 8 DHCP, 9/10 DNS | add/delete/get multicast | IP |
| 43 | MAC address setup | 1 ln, 2 MAC_address | 无 | Ethernet/G3 |
| 44 | PPP setup | 1 ln, 2 PHY_reference, 3 LCP, 4 IPCP, 5 auth | 无 | GPRS |
| 45 | GPRS setup | 1 ln, 2 APN, 3 PIN, 4 QoS | 无 | GPRS |
| 47 | GSM diagnostic | 1 ln, 2 operator, 3 status, 4 cs, 5 ps, 6 cell, 7 neighbors | 无 | GPRS |
| 48 | IPv6 setup | 1 ln, 2 DL_reference, 3 address_mode, 4 unicast, 5 multicast, 6 gateway, 7/8 DNS, 9 traffic_class, 10 neighbor | add/remove address | IP |
| 64 | Security setup | 1 ln, 2 policy, 3 suite, 4 client_title, 5 server_title, 6 certificates | activate, key_transfer, key_agreement, ... | 安全 |
| 90 | G3-PLC MAC counters | 见对象模型 | 无 | G3 |
| 91 | G3-PLC MAC setup | 见对象模型 | 1 mac_get_neighbour_table_entry | G3 |
| 92 | G3-PLC 6LoWPAN | 见对象模型 | 无 | G3 |
| 70 | Disconnect control | 1 ln, 2 output_state, 3 control_state, 4 control_mode | remote_disconnect, remote_reconnect | 拉闸 |
| 71 | Limiter | 见对象模型 | 无 | 限流 |
| 72 | M-Bus client | 见对象模型 | 见对象模型 | M-Bus，首期实现 |
| 100 | NTP setup | 1 ln, 2 activated, 3 server, 4 port, 5 auth, 6 keys, 7 client_key | synchronize, add/delete key | 可选 |
| 122 | IDIS function control | 1 ln, 2 activation_status, 3 function_list | 1 set_function_status | 功能开关 |

所有 IC 的类处理器都在 `targets/idis_ip_meter/cosem/classes/`，不在 `components/`。`capture` 和 `store` 不是公共 vtable，是 Profile 类内部的函数；其他类按需实现自己的函数。

### 4.4 Profile Generic 存储

`nd_capture_object_t` 和 `nd_idis_profile_state_t` 是 target 的 Profile 类内部类型，放在 `targets/idis_ip_meter/cosem/`，不进组件。

```c
typedef struct {
    uint16_t class_id;
    nd_obis_t ln;
    uint8_t attribute_id;
    uint16_t data_index;
} nd_capture_object_t;

typedef struct {
    nd_profile_store_t store;
    nd_obis_t ln;
    const nd_clock_port_t *clock;
    const nd_cosem_port_t *port;
    nd_capture_object_t captures[4];
    uint8_t capture_count;
    uint16_t capture_period;
    uint8_t compressed;
    uint8_t delta;
    uint8_t status;
    uint8_t record[256];
} nd_idis_profile_state_t;
```

每条记录先写固定头，再写各捕获对象的值。

```c
typedef struct {
    uint16_t crc;
    uint8_t status;      /* PDN, CAD, DST, DNV, CIV, ERR */
    uint8_t reserved;
    uint32_t timestamp;  /* 本地时间的压缩秒或 date_time 的 12 字节 */
    uint16_t length;
} nd_profile_entry_header_t;
```

选择性访问在 `nd_ic_profile_generic_get(attr=2)` 内解析 Green Book 的 `Selective-Access-Descriptor`：selector 1 是 range_descriptor，按限制对象的值范围选行；selector 2 是 entry_descriptor，按 1-based 行号和列号选行。`compressed=1` 时，重复值、可推导时钟和 profile status 写 `null-data`；`delta=1` 时，数值列按 Green Book delta-value 编码。

Load Profile 1 的容量按 960 条设计。每条 12 字节时间、1 字节 status、2 个寄存器值。按 32 到 40 字节估算，约 30 到 38 KB。Load Profile 2 按 240 条，约 8 到 10 KB。Billing Profile 按 13 条，约 1 KB。事件日志按 100 条，约 2 KB。Power Quality Profile 按 8 天 10 分钟，1152 条，12 个捕获对象，约 70 到 80 KB。SPI flash 是 MX25L3206E，4 MB，空间足够。

### 4.5 关联和安全

```c
typedef struct {
    uint8_t client_sap;
    uint8_t state;            /* idle, aarq, hls_challenge, associated */
    uint8_t auth;             /* none, LLS, HLS_GMAC, HLS_SHA256, HLS_ECDSA */
    uint8_t security_policy;
    uint8_t security_suite;
    uint16_t max_rx_pdu;
    uint16_t max_tx_pdu;
    uint32_t invoke_id;
    nd_dlms_security_ctx_t *security;
} nd_dlms_assoc_t;

typedef struct {
    uint8_t policy;
    uint8_t suite;
    uint8_t guek[16];
    uint8_t gubk[16];
    uint8_t gak[16];
    uint8_t master[16];
    uint8_t client_system_title[8];
    uint8_t server_system_title[8];
    uint32_t fc_tx;
    uint32_t fc_rx_unicast;
    uint32_t fc_rx_broadcast;
    uint8_t fc_rx_unicast_valid;
    uint8_t fc_rx_broadcast_valid;
    uint8_t hls_secret[16];
} nd_dlms_security_ctx_t;
```

### 4.6 持久化分区

建议分区，按 4 MB SPI flash 和 64 KB EEPROM 设计。具体偏移在 target 里定，不进入协议组件。

| 区 | 大小 | domain/数据结构 | target 结构 | 写者 | 介质 | 恢复 |
|---|---|---|---|---|---|---|
| 参数区 | 8 KB | `nd_tariff_table_t`、`nd_activity_calendar_t`、`nd_demand_config_t` | product config、IP/Push/脚本参数 | 协议/工装 | EEPROM | CRC + 双副本 |
| 电能区 | 4 KB | `nd_energy_set_t`、`metering_state_t` | IDIS 电能快照 | 秒任务/冻结 | EEPROM | 双副本 |
| 需量区 | 2 KB | `nd_demand_history_t` | 4 个 IC5 demand state、20 个 IC4 max demand | 分钟/冻结 | EEPROM | CRC + 双副本 |
| 告警区 | 4 KB | `nd_alarm_state_t`、`nd_event_log_t`、profile status | 事件日志 ring、计数器、Alarm Descriptor | 事件任务 | EEPROM | 双副本 |
| 控制区 | 1 KB | `nd_disconnect_snapshot_t` | relay state、function flags | 协议/秒任务 | EEPROM | CRC |
| 安全区 | 2 KB | `nd_dlms_security_ctx_t` | key store、frame counters | 安全任务 | ESAM 优先，EEPROM 备份 | 双副本 |
| 事件日志区 | 8 KB | `nd_event_record_t` | profile store | 事件任务 | SPI flash | record CRC |
| 账单区 | 4 KB | `nd_capture_snapshot_t` | profile store，13 条 | 冻结 | SPI flash | record CRC |
| LP1 区 | 48 KB | 电能、状态、时钟 | profile store，960 条 | 冻结 | SPI flash | record CRC |
| LP2 区 | 16 KB | 电能、状态、时钟 | profile store，240 条 | 冻结 | SPI flash | record CRC |
| PQ 区 | 128 KB | event record、measurement | profile store，1152 条 | PQ 事件 | SPI flash | record CRC |
| M-Bus profile 区 | 16 KB | M-Bus values | 4 通道 profile store | M-Bus 任务 | SPI flash | record CRC |
| 固件区 | 剩余 | 无 | image slot + signature | 升级 | SPI flash | 双分区/签名 |

每条 profile 记录带 CRC16 和版本字节。写新记录成功后再更新头指针，掉电最多丢最后一条。环形缓冲按块擦除，不在每条记录上擦除。

持久化顺序：

1. 参数先写新副本，校验通过后切主副本。
2. 电能/需量/告警先写快照，再写 CRC。
3. Profile 先写 record，再写 metadata 主副本，最后写备份。
4. 帧计数器 TX 发送前持久化，RX 认证后、处理前持久化。
5. 镜像校验签名后切启动标志。

#### 4.6.1 Host 备份文件

host runner 接受 `--backup-files DIR`：

- `DIR/eeprom.bin` 64 KB，模拟 EEPROM。
- `DIR/flash.bin` 4 MB，模拟 SPI flash。
- 不带参数时用 RAM/tmp，进程退出即丢。
- `nd_store_t` 文件后端按偏移读写，`save` 后 flush/fsync。
- 重启测试重新打开同一目录，验证电能、需量、告警、profile 恢复。
- 参数区用 EEPROM offset；profile 用 flash offset。
- 已实现的文件后端：`infra/memory/file_store.c`；698 host 入口：`targets/host/host_main.c`；IDIS host 入口：`targets/host/idis_host_main.c`；测试：`tests/unit/test_file_store.c`。
- `--seconds N` 控制跑多少个一秒 tick，默认 60；不带 `--backup-files` 时用 RAM。

host 测试至少覆盖：

- [ ] 启动、写电能、保存、重启、读回。
- [ ] 写 profile、回绕、重启、entries 和 CRC 正确。
- [ ] 主 metadata 损坏、备份恢复。
- [ ] 记录写完但 metadata 未更新时掉电，最多丢最后一条。

### 4.7 domain 逻辑链

逐 OBIS 的完整链路在 `domain_logic_chains.md` 和 `obis_domain_embedding.csv`。这里是必须进入计划的跨 domain 链：

| 链 | 数据 | 经过的 domain/组件 | 目标 |
|---|---|---|---|
| 电能寄存器 | `nd_energy_set_t` | metering -> target register -> EEPROM | IC3 |
| 需量寄存器 | `nd_demand_t`、`nd_demand_history_t` | demand -> history -> EEPROM | IC4/5 |
| Billing Profile | `nd_capture_snapshot_t` | freeze -> metering/tariff/clock -> capture -> profile store | IC7 |
| Load Profile | `nd_capture_snapshot_t` | freeze -> metering/measurement -> capture -> profile store | IC7 |
| PQ Profile/日志 | `nd_event_record_t`、measurement | events/measurement -> capture -> profile/alarm | IC7/1 |
| 事件和告警 | `nd_event_record_t`、`nd_alarm_state_t` | events -> target event engine -> alarm/profile | IC1/21 |
| Calendar/Script | `nd_activity_calendar_t` | tariff/calendar -> script table -> target action | IC20/9/22 |
| Disconnect/Limiter | `nd_disconnect_snapshot_t` | IC70/71 -> load_control -> relay | IC70/71 |
| 时钟 | `nd_clock_value_t` | clock port -> calendar -> RTC | IC8 |
| M-Bus | `nd_mbus_link_t` | link -> client -> value/profile | 扩展 M |
| 关联和安全 | `nd_dlms_security_ctx_t` | assoc/security -> crypto port -> ESAM | IC15/64 |
| 固件升级 | image state | image -> flash -> bootloader | IC18 |

实现规则：

1. target 类是唯一把 OBIS 映射到 domain 操作的地方。
2. domain 只返回语义值，不编码 A-XDR。
3. 跨 domain 组合在 target 做，domain 不互相 include。
4. profile store 只序列化 `nd_capture_snapshot_t`，不取值。
5. 事件码、告警位、IDIS 记录格式只在 target。

当前 worktree 已有最小纵向切片：

- `nd_idis_profile.c`：按 capture_objects 顺序调用 port，写 `nd_profile_store`。
- `nd_ic_profile_generic.c`：class 7 的 attr 1/2/3/4/5/7/8 和 method 1/2。
- `nd_idis_event.c`、`nd_ic_data.c`：event -> alarm/event object/counter；事件日志复用 profile 路径。
- `test_idis_profile_path.c`、`test_idis_event_path.c`：host 测试。
- `nd_idis_profiles.c`：22 个 profile 容器，按 OBIS 查找。
- `idis_host_main.c`：`--backup-files` 持久化 profile/event，重启读回。

## 5. ID 清单

### 5.0 OBIS 成员矩阵

`docs/idis/obis_members.csv` 和 `docs/idis/obis_members.md` 是逐 OBIS 的成员表。
`docs/idis/obis_by_domain.md` 按 domain 重新分组，便于按限界上下文分配工作。
362 个 OBIS，1979 条属性或方法行，0 个未映射。

每行给出以下字段。

| 字段 | 含义 |
|---|---|
| `obis` | 对象标识 |
| `ic` / `version` | 接口类和版本 |
| `object` | 对象名 |
| `kind` | `attribute` 或 `method` |
| `id` | 属性号或方法号 |
| `member` | 属性名或方法名 |
| `type` | 属性数据类型 |
| `public` / `preest` / `mgmt` | SAP 16、102、1 的访问权限 |
| `default` | 默认值或类型标签 |
| `phase` | 实施阶段 |
| `owner` | 负责的组件或端口 |
| `domain` | 归属的有界上下文 |
| `lifecycle` | 生命周期链路，从硬件或存储到 DLMS 服务 |
| `layers` | 参与的层次 |
| `device` | 104、105 或两者 |
| `medium` | Ethernet、G3、GPRS 或空 |
| `source` | 解析自行或复用同 IC 模板 |

示例。

| OBIS | 成员 | domain | 生命周期 |
|---|---|---|---|
| `0-0:1.0.0.255` | 属性 2 `time` | common.clock | RTC → `domain/common/calendar` → target clock port → `targets/idis_ip_meter/cosem` clock 类 → DLMS GET/SET；EEPROM 备份 |
| `1-0:1.8.0.255` | 属性 2 `value` | metering | 脉冲/计量前端 → `domain/metering` → `targets/.../metering_energy_adapter` → `domain/metering` energy API → target register 类 → DLMS GET |
| `1-0:1.8.0.255` | 方法 1 `reset` | metering | 同上，reset 走 `metering_clear`，再写 target 持久化 |
| `0-0:99.98.0.255` | 属性 2 `buffer` | events/freeze | `domain/events` 或 profile 调度 → target log store（SPI flash） → target Profile 类 → DLMS selective read |
| `0-0:43.0.0.255` | 属性 2 `security_policy` | security | AARQ/HLS → `protocol.dlms` security → `nd_crypto_port`（`infra/security/crypto`、ESAM） → target Security setup 类；密钥在 EEPROM |
| `0-0:25.4.0.255` | 属性 2 `APN` | network | target GPRS 类 → `nd_ip_port` → target PPP/GPRS 栈 |
| `0-0:96.3.10.255` | 方法 1 `remote_disconnect` | load_control | target script 类 → `domain/load_control` relay API → target relay adapter → board relay |

矩阵由 `tools/build_obis_members.py` 生成。扩展表和 IP-only 对象复用同 IC 的成员模板，`source` 列会标出模板来源。访问权限列来自 PDF 的列位置解析，阶段开始前要抽查。每个阶段开始前，先按 `phase` 和 `domain` 过滤矩阵，作为该阶段的检查清单。

`tools/validate_objects.py` 按 Blue Book 同类版本的属性编号和强制方法编号检查每个实例，结果是 0 个属性缺口、0 个强制方法缺口。报告在 `docs/idis/object_member_gaps.md`。

domain 覆盖情况。

| domain | 成员行数 | 主要对象 |
|---|---|---|
| m-bus | 475 | 扩展 M，首期实现 |
| metering | 228 | 电能、瞬时量 |
| metering.demand+freeze | 180 | 最大需量 |
| events | 156 | 告警、事件日志 |
| network | 128 | TCP/UDP、IPv4/IPv6、PPP/GPRS、G3 |
| metering.measurement | 122 | 电压、电流、功率 |
| protocol.push | 115 | Push setup、Data Notification |
| metering.demand | 113 | 需量寄存器 |
| events/freeze | 88 | Profile 状态、事件 profile |
| tariff | 55 | 日历、脚本、Register Activation |
| metering+load_control | 45 | 熔丝监视冲突对象 |
| load_control | 39 | 拉闸、继电器 |
| protocol.link | 36 | 光口 HDLC、本地口 |
| upgrade | 30 | Image Transfer、固件 |
| security | 25 | Security setup |
| association | 20 | 关联、SAP |
| display | 24 | 显示列表，可选 |
| metering+freeze | 20 | Load Profile 1/2 |
| common.clock | 17 | Clock、本地时间 |
| product | 14 | 设备 ID、LDN |
| freeze | 14 | 账单 profile |
| protocol.function | 11 | 功能控制 |
| common.clock+services.time | 10 | NTP，可选 |
| events+freeze | 10 | PQ profile |
| display/protocol | 4 | Consumer message，可选 |

完整对象清单见 `docs/idis/obis_inventory.md`、`docs/idis/ip_profile_basic_objects.md` 和 `docs/idis/object_model_by_class.md`。下面是开发时最常用的部分。

### 5.1 设备身份

System Title，8 字节。

| 字节 | 内容 |
|---|---|
| 1..3 | 厂商代码，ASCII，例如 `L G Z` = 0x4C 0x47 0x5A |
| 4 | T1 设备类型，单相 104，三相 105 |
| 5 | T2 功能类型位，bit0 拉闸扩展，bit1 负荷管理，bit2 多表 |
| 5..8 | 28 位序列号，byte5 低 4 位是高位，byte6..8 是低位 |

逻辑设备名，16 字节 ASCII。`厂商代码(3) + T1(3 位十进制) + T2(2 位十进制) + SN(8 位十进制)`。例如 `LGZ1040512345678`。

对象 `0-0:42.0.0.255`，IC 1，属性 2 是逻辑设备名。

### 5.2 关联

| 客户端 | 客户端 SAP | 服务端 SAP | 鉴权 | 服务 |
|---|---|---|---|---|
| Public | 16 | 1 | 无 | Get、block-transfer-with-get、general-block-transfer、access |
| Management | 1 | 1 | LLS 或 HLS | Get、Set、Action、glo-get/set/action、multiple-references、selective-access、access |
| Pre-established | 102 | 1 | 无 LLS/HLS，使用全局密钥 | Set、glo-set、glo-action、Action、Data-Notification、general-block-transfer、general-protection、access |
| CIP，可选 | 103 | 1 | 独立安全上下文 | Consumer Information Push |

对象 `0-0:40.0.0.255`，IC 15，v3。安全对象 `0-0:43.0.0.255`，IC 64，v1。

### 5.3 关键对象

| OBIS | IC | 名称 | 关键属性 |
|---|---|---|---|
| `0-0:1.0.0.255` | 8 | Clock | 2 time，3 time_zone，4 status，5..8 DST |
| `0-0:40.0.0.255` | 15 | Current association | 2 object_list，9 security_setup_reference |
| `0-0:41.0.0.255` | 17 | SAP assignment | 2 SAP_assignment_list |
| `0-0:42.0.0.255` | 1 | Logical device name | 2 value |
| `0-0:43.0.0.255` | 64 | Security setup | 2 policy，3 suite，4/5 system titles |
| `0-0:43.1.0.255` | 1 | RX frame counter unicast | 2 value |
| `0-0:43.1.1.255` | 1 | RX frame counter broadcast | 2 value |
| `0-0:96.1.0.255` .. `0-0:96.1.5.255` | 1 | Device ID 1..6 | 2 value |
| `0-0:96.14.0.255` | 1 | Active tariff | 2 value，octet-string 1..8 |
| `0-0:13.0.0.255` | 20 | Activity calendar | 2..10 |
| `0-0:11.0.0.255` | 11 | Special days | 2 entries |
| `0-0:14.0.1.255` | 6 | Register activation energy | 2 assignment，3 mask_list，4 active_mask |
| `0-0:14.0.2.255` | 6 | Register activation demand | 同上 |
| `0-0:10.0.100.255` | 9 | Tariff script table | 2 scripts，脚本 1..4 对应费率 |
| `0-0:10.0.1.255` | 9 | MDI reset / end billing | 2 scripts |
| `0-0:15.0.0.255` | 22 | End of billing scheduler | 2 executed_script，4 execution_time |
| `0-0:98.1.0.255` | 7 | Billing profile | 2 buffer，3 capture_objects，8 profile_entries=13 |
| `0-0:96.10.1.255` | 1 | LP1 status | 2 status |
| `0-0:96.10.2.255` | 1 | LP2 status | 2 status |
| `0-0:96.10.4.255` | 1 | PQ status | 2 status |
| `1-0:99.1.0.255` | 7 | Load profile 1 | 2 buffer，3 capture_objects，4 period，8 entries>=960 |
| `1-0:99.2.0.255` | 7 | Load profile 2 | 2 buffer，3 capture_objects，4 period，8 entries>=240 |
| `1-0:99.14.0.255` | 7 | Power Quality Profile | 2 buffer，3 capture_objects，8 entries |
| `1-0:99.97.0.255` | 7 | Power Failure Event Log | 2 buffer，3 capture_objects |
| `0-0:99.98.0.255` | 7 | Standard Event Log | 2 buffer，3 capture_objects，8 entries>=100 |
| `0-0:99.98.1.255` | 7 | Fraud Detection Log | 2 buffer，8 entries>=30 |
| `0-0:99.98.4.255` | 7 | Power Quality Log | 2 buffer |
| `0-0:99.98.5.255` | 7 | Communication Log | 2 buffer，8 entries>=100 |
| `0-0:99.98.6.255` | 7 | Communication Details Log | 2 buffer，8 entries>=100 |
| `0-0:97.97.0.255` | 1 | Error Register | 2 value，bit 见 OM |
| `0-0:97.98.0.255` | 1 | Alarm Register 1 | 2 value，32 位 |
| `0-0:97.98.1.255` | 1 | Alarm Register 2 | 2 value，32 位 |
| `0-0:97.98.10.255` | 1 | Alarm Filter 1 | 2 value |
| `0-0:97.98.11.255` | 1 | Alarm Filter 2 | 2 value |
| `0-0:97.98.20.255` | 1 | Alarm Descriptor 1 | 2 value |
| `0-0:97.98.21.255` | 1 | Alarm Descriptor 2 | 2 value |
| `0-0:16.1.0.255` | 21 | Alarm monitor 1 | 2 thresholds，3 monitored_value，4 actions |
| `0-0:16.1.1.255` | 21 | Alarm monitor 2 | 同上 |
| `0-0:96.11.0.255` .. `0-0:96.11.6.255` | 1 | Event objects | 2 value，最近事件码，初始 255 |
| `0-0:96.15.0.255` .. `0-0:96.15.10.255` | 1 | Event counters | 2 value |
| `0-0:44.0.0.255` | 18 | Image transfer | 2..7，方法 1..4 |
| `1-0:0.2.0.255` | 1 | Active firmware version | 2 value |
| `1-0:0.2.8.255` | 1 | Active firmware signature | 2 value |
| `0-0:44.1.0.255` | 122 | IDIS function control | 2 activation_status，3 function_list |
| `0-0:15.0.7.255` | 22 | Function control scheduler | 2 executed_script |
| `0-0:10.0.111.255` | 9 | Function control script table | 2 scripts，1..8 |
| `0-0:96.3.10.255` | 70 | Disconnect control | 2 output，3 control_state，4 mode |
| `0-0:15.0.1.255` | 22 | Disconnect scheduler | 2 executed_script |
| `0-0:13.0.1.255` | 20 | Disconnect calendar | 2..10 |
| `0-0:11.0.1.255` | 11 | Disconnect special days | 2 entries |
| `0-0:10.0.106.255` | 9 | Disconnector script table | 2 scripts，1..4 |
| `0-0:17.0.0.255` | 71 | Limiter | 见 OM |
| `0-0:25.9.0.255` | 40 | Push on connectivity | 2..11 |
| `0-1:25.9.0.255` .. `0-3:25.9.0.255` | 40 | Push interval 1..3 | 2..11 |
| `0-4:25.9.0.255` | 40 | Push on alarm | 2..11 |
| `0-5:25.9.0.255` | 40 | Push on power down，可选 | 2..11 |
| `0-6:25.9.0.255` | 40 | Push consumer information，可选 | 2..11 |
| `0-7:25.9.0.255` | 40 | Push on installation | 2..11 |
| `0-0:10.0.108.255` | 9 | Push script table | 2 scripts，1..8 |
| `0-1:15.0.4.255` .. `0-3:15.0.4.255` | 22 | Push interval schedulers | 2 executed_script |
| `0-0:25.0.0.255` | 41 | TCP-UDP setup | 2 port，3 IP_reference，4 MSS，6 timeout |
| `0-0:25.1.0.255` | 42 | IPv4 setup | 2..10 |
| `0-0:25.7.0.255` | 48 | IPv6 setup | 2..10 |
| `0-0:25.2.0.255` | 43 | MAC address setup | 2 MAC |
| `0-0:25.3.0.255` | 44 | PPP setup | 2..5 |
| `0-0:25.4.0.255` | 45 | GPRS modem setup | 2 APN，3 PIN，4 QoS |
| `0-0:25.6.0.255` | 47 | GSM diagnostic | 2..7 |
| `0-0:2.0.0.255` | 27 | Modem configuration | 见 OM |
| `0-0:2.1.0.255` | 29 | Auto connect | 见 OM |
| `0-0:2.2.0.255` | 28 | Auto answer | 见 OM |
| `0-0:29.0.0.255` | 90 | G3 MAC counters | 见 OM |
| `0-0:29.1.0.255` | 91 | G3 MAC setup | 见 OM |
| `0-0:29.2.0.255` | 92 | G3 6LoWPAN setup | 见 OM |
| `0-0:25.10.0.255` | 100 | NTP setup，可选 | 2..7 |
| `0-0:22.0.0.255` | 23 | IEC HDLC optical | 2..9 |

### 5.4 电能和需量对象

| OBIS | 含义 | 类型 |
|---|---|---|
| `1-0:1.8.0.255` | 正向有功总 | double-long-unsigned，scaler_unit {0,30} |
| `1-0:2.8.0.255` | 反向有功总 | 同上 |
| `1-0:3.8.0.255` | 正向无功总 | 同上 |
| `1-0:4.8.0.255` | 反向无功总 | 同上 |
| `1-0:5.8.0.255` .. `1-0:8.8.0.255` | QI..QIV 无功 | 同上 |
| `1-0:1.8.1.255` .. `1-0:1.8.4.255` | 正向有功费率 1..4 | 同上 |
| `1-0:2.8.1.255` .. `1-0:2.8.4.255` | 反向有功费率 1..4 | 同上 |
| `1-0:3.8.1.255` .. `1-0:4.8.4.255` | 正/反向无功费率 1..4 | 同上 |
| `1-0:5.8.1.255` .. `1-0:8.8.4.255` | QI..QIV 费率 1..4 | 同上 |
| `1-0:15.8.0.255` | 有功合计 | 同上 |
| `1-0:16.8.0.255` | 有功净值 | 同上 |
| `1-0:1.4.0.255` .. `1-0:4.4.0.255` | 需量寄存器 1..4 | IC 5 |
| `1-0:1.6.0.255` .. `1-0:4.6.4.255` | 最大需量 1..20 | IC 4 |
| `1-0:1.7.0.255` | 瞬时正向有功 | IC 3，scaler_unit {0,27} |
| `1-0:2.7.0.255` | 瞬时反向有功 | IC 3 |
| `1-0:3.7.0.255` | 瞬时正向无功 | IC 3，{0,29} |
| `1-0:4.7.0.255` | 瞬时反向无功 | IC 3 |
| `1-0:32.7.0.255` / `1-0:52.7.0.255` / `1-0:72.7.0.255` | L1/L2/L3 电压 | IC 3，{0,35} |
| `1-0:31.7.0.255` / `1-0:51.7.0.255` / `1-0:71.7.0.255` | L1/L2/L3 电流 | IC 3，{0,33} |
| `1-0:90.7.0.255` | 三相电流和 | IC 3 |
| `1-0:32.24.0.255` 等 | L1/L2/L3 平均电压 | IC 3 |
| `1-0:31.24.0.255` 等 | L1/L2/L3 平均电流 | IC 3 |

`1-0:1.8.0.255` 的默认 capture object 在 Load Profile 1 里是 `{3,1-0:1.8.0.255,2,0}`。

### 5.5 Profile 捕获对象

全部 22 个 Profile Generic 对象的捕获对象、周期和容量在 `docs/idis/profile_capture_objects.md`。下面是开发时最常用的部分。

Load Profile 1，`1-0:99.1.0.255`。

```text
{8, 0-0:1.0.0.255, 2, 0}       clock.time
{1, 0-0:96.10.1.255, 2, 0}     profile status
{3, 1-0:1.8.0.255, 2, 0}       A+
{3, 1-0:2.8.0.255, 2, 0}       A-
...
```

`capture_period` 只接受 300、600、900、1800、3600 秒。默认 900。`profile_entries` 至少 960。`sort_method` 允许 1（FIFO）或 4（按最小排序），`sort_object` 为 `{8,0-0:1.0.0.255,2,0}`。

Load Profile 2，`1-0:99.2.0.255`。捕获对象同上，但寄存器用通配 `1-0:1.8.*.255`。`capture_period` 允许 86400 或 300..3600，默认 86400。`profile_entries` 至少 240。

Billing Profile，`0-0:98.1.0.255`。捕获对象：

```text
{8, 0-0:1.0.0.255, 2, 0}
{3, 1-0:1.8.1.255, 2, 0}
{3, 1-0:1.8.2.255, 2, 0}
{3, 1-0:2.8.1.255, 2, 0}
{3, 1-0:2.8.2.255, 2, 0}
```

`capture_period` 为 0，由 `0-0:15.0.0.255` 触发。`profile_entries` 至少 13。

Standard Event Log，`0-0:99.98.0.255`。捕获对象：

```text
{8, 0-0:1.0.0.255, 2, 0}
{1, 0-0:96.11.0.255, 2, 0}
```

`profile_entries` 至少 100。事件对象初值 255。

#### 5.5.1 Profile 容量和压缩规则

| Profile | 最小容量 | 依据 |
|---|---|---|
| Billing `0-0:98.1.0.255` | 13 条 | 13 个月，5 个捕获对象 |
| LP1 `1-0:99.1.0.255` | 960 条 | 10 天 × 96（15 分钟），4 个捕获对象 |
| LP2 `1-0:99.2.0.255` | 240 条 | 10 天 × 24（小时），4 个捕获对象 |
| PQ Profile `1-0:99.14.0.255` | 1152 条 | 8 天 × 144（10 分钟），12 个捕获对象 |
| Standard Event Log | 100 条 | IP 6.3.3 |
| Fraud Detection Log | 30 条 | IP 6.3.3 |
| Disconnector Log | 10 条 | 对象模型 |
| M-Bus Event Log | 10 条 | 对象模型 |
| PQ Log | 100 条 | 对象模型 |
| Communication Log | 100 条 | IP 6.12 |
| Communication Details Log | 100 条 | IP 6.12 |
| M-Bus Load Profile ch1..4 | 240 条 | 10 天 × 24（小时），至少 6 个捕获对象 |
| M-Bus Control Log ch1..4 | 10 条 | 对象模型 |

对象模型的 PQ Profile 写 `[960..*]`，低于 IP profile 的 1152 要求。按 1152 规划，记 C14。

capture_period 只允许 0、300、600、900、1800、3600、86400 秒。捕获与内部时钟同步，从整点开始，只在周期结束时写一条；事件不额外写 profile 条目，只更新 profile status 和事件日志。86400 表示本地时间午夜每天一条。0 表示停止周期捕获，由脚本、MDI reset 或通信触发。

压缩读取规则。

| 元素 | 压缩条件 |
|---|---|
| 寄存器值 | 与同一响应序列上一条的值相同，写 null-data |
| status | 与同一响应序列上一条相同，写 null-data |
| clock | `date_time(k) = date_time(k-1) + capture_period`，写 null-data |

压缩读取是可选项，普通读取必须支持。selective access 按 range 强制，按 entry 可选。compact array 不在 IDIS P3 范围。

掉电和时钟调整。掉电跨捕获周期时，掉电时刻的值写入当前周期，PDN 置位。时钟调整超过 Clock Time Shift Limit 时，CAD 置位；时钟失效 CIV 置位并带 DNV；严重错误 ERR 置位并带 DNV。DST 切换不额外生成条目，只置 DST 位。Billing profile 的 capture_period 为 0，由 `0-0:15.0.0.255` 和 MDI 脚本触发；掉电跨账单周期时，账单条目使用掉电时刻的值。

### 5.6 Profile status 位

| 位 | 名称 | 含义 |
|---|---|---|
| 7 | PDN | 捕获周期内发生完全掉电 |
| 6 | reserved | 0 |
| 5 | CAD | 时钟调整超过限值 |
| 4 | reserved | 0 |
| 3 | DST | 夏令时有效 |
| 2 | DNV | 数据不可直接用于账单 |
| 1 | CIV | 时钟失效，同时置 DNV |
| 0 | ERR | 严重错误，同时置 DNV |

### 5.7 告警位

完整 52 位映射在 `docs/idis/alarm_bits.csv`。下面是开发时最常用的部分。

Alarm Register 1，32 位。常用位。

| 位 | 告警 | 触发事件码 |
|---|---|---|
| 0 | Clock invalid | 6 |
| 1 | Battery replace | 7 |
| 8 | Program memory error | 12 |
| 9 | RAM error | 13 |
| 10 | NV memory error | 14 |
| 11 | Measurement system error | 16 |
| 12 | Watchdog error | 15 |
| 13 | Fraud attempt | 40,42,44,46,49,50 |
| 16..19 | M-Bus communication error ch1..4 | 100,110,120,130 |
| 20..23 | M-Bus fraud attempt ch1..4 | 103,113,123,133 |
| 24..27 | Permanent M-Bus error ch1..4 | 106,116,126,136 |
| 28..31 | M-Bus battery low ch1..4 | 102,112,122,132 |

Alarm Register 2，32 位。常用位。

| 位 | 告警 | 触发事件码 |
|---|---|---|
| 0 | Total power failure | 1 |
| 1 | Power resume | 2 |
| 2..4 | Voltage missing L1..L3 | 82,83,84 |
| 5..7 | Voltage normal L1..L3 | 85,86,87 |
| 8 | Missing neutral | 89 |
| 9 | Phase asymmetry | 90 |
| 10 | Current reversal | 91 |
| 11 | Wrong phase sequence | 88 |
| 12 | Unexpected consumption | 52 |
| 13 | Key exchanged | 48 |
| 14..16 | Bad voltage quality L1..L3 | 92,93,94 |
| 17 | External alert | 20 |
| 18 | Local communication established | 158 |
| 31 | Disconnect/reconnect failure | 68 |

告警处理顺序必须按 IP profile 7.3.2.1.3。

| 步骤 | 动作 | 对象 |
|---|---|---|
| 1 | 事件发生，按 Alarm Filter 掩码后置位 Alarm Register | AR1/AR2，Filter1/Filter2 |
| 2 | AR 位从 0 变 1，复制到 Alarm Descriptor | AD1/AD2 |
| 3 | AD 位从 0 变 1，触发 Alarm Monitor，阈值 0 | `0-0:16.1.0/1.255` |
| 4 | Monitor 执行 Push 脚本，发送 Data Notification，内容为 AD | Push script `0-0:10.0.108.255` |
| 5 | HES 收到后 SET AD，清掉已确认的位 | AD1/AD2 |
| 6 | HES GET AR，读取当前告警 | AR1/AR2 |
| 7 | HES SET AR=0，清掉全部告警位 | AR1/AR2 |
| 8 | 同一事件再次发生，AR 再次 0 到 1，重新触发 | 全过程 |

Alarm Filter 的位为 0 表示屏蔽该告警。Filter 在 AR 置位前生效。AD 的清除只影响 AD，不影响 AR；AR 的清除只影响 AR，不影响 AD。

### 5.8 事件码

IP profile 第 10 节打印了 180 个事件码，完整清单在 `docs/idis/event_codes.csv`。没有打印的编号是保留码或文档缺口。下面是常用部分。

事件码表在 IP profile 第 10 节。首期只实现现有领域事件能产生的事件码。

| 事件码 | 事件 |
|---|---|
| 1 | Power Down |
| 2 | Power Up |
| 3 | Daylight saving time |
| 4 | Clock adjusted (old) |
| 5 | Clock adjusted (new) |
| 6 | Clock invalid |
| 12 | Program memory error |
| 13 | RAM error |
| 14 | NV memory error |
| 15 | Watchdog error |
| 16 | Measurement system error |
| 26/27 | Communication start/end remote |
| 28/29 | Communication start/end local |
| 40 | Terminal cover removed |
| 41 | Terminal cover closed |
| 42 | Strong DC field |
| 43 | No strong DC field |
| 44 | Meter cover removed |
| 45 | Meter cover closed |
| 46 | Association |
| 47 | One or more parameters changed |
| 48 | Global key(s) changed |
| 49 | Decryption or authentication failure |
| 50 | Replay attack |
| 52 | Unexpected consumption |
| 68 | Disconnect/reconnect failure |
| 82..94 | 电压异常事件 |
| 100..136 | M-Bus 事件 |

`0-0:96.11.0.255` 到 `0-0:96.11.6.255` 分别对应 Standard、Fraud、Disconnector、M-Bus、PQ、Communication、Communication Details。事件对象存最近事件码，初值 255。

### 5.9 脚本和功能控制

费率脚本表 `0-0:10.0.100.255`。

| script id | 动作 |
|---|---|
| 1 | 激活费率 1 的寄存器和动作 |
| 2 | 激活费率 2 |
| 3 | 激活费率 3 |
| 4 | 激活费率 4 |

拉闸脚本表 `0-0:10.0.106.255`。

| script id | 动作 |
|---|---|
| 1 | SET `0-0:96.3.10.255` 属性 3 = 2，ready_for_reconnection |
| 2 | SET 属性 3 = 1，connected |
| 3 | ACTION `0-0:96.3.10.255` 方法 1，remote_disconnect(0) |
| 4 | ACTION 方法 2，remote_reconnect(0) |

负荷管理脚本表 `0-0:10.0.103.255`。对继电器 k，脚本号是 `(k-1)*4+1..4`，动作同上。

功能控制对象 `0-0:44.1.0.255`。

| function_name | function_specification | true | false |
|---|---|---|---|
| `LPCAP_1` | `{7,1-0:99.1.0.255}` | 允许捕获 LP1 | 禁止捕获 LP1 |
| `LPCAP_2` | `{7,1-0:99.2.0.255}` | 允许捕获 LP2 | 禁止捕获 LP2 |
| `LPCAP_M1` .. `LPCAP_M4` | `{7,0-n:24.3.0.255}` | M-Bus profile | 首期实现 |
| `IF_LO_2W` | `{23,0-0:22.0.0.255}` | 光口双向 | 光口单向 |

功能控制脚本表 `0-0:10.0.111.255` 的脚本 1 到 8 与 6.13.4 节一致。

#### 5.9.1 Script table 全清单

IP profile 里有大量 script table。逐条清单在 `docs/idis/script_tables.md` 和 `script_tables.csv`，共 67 条脚本动作。`service_id` 1 是 SET，2 是 ACTION。

| 脚本表 | IC | 脚本 | 触发者 | 动作 | domain | 状态 |
|---|---|---|---|---|---|---|
| `0-0:10.0.100.255` 费率 | 9 | 1 到 4+ | Activity Calendar / 调度 | SET `0-0:14.0.1/2.255` attr 4，SET `0-1:96.3.10.255` attr 3 | tariff | 首期 |
| `0-0:10.0.1.255` MDI reset / end billing | 9 | 1 | `0-0:15.0.0.255` | 工作假设 ACTION class 7 `0-0:98.1.0.255` method 2 capture，再 MDI reset | freeze | 首期，动作细节待确认 |
| `0-0:10.0.106.255` 拉闸 | 9 | 1 到 4 | 拉闸调度 / 日历 | SET class 70 attr 3 = 2/1；ACTION method 1/2 | load_control | 首期 |
| `0-0:10.0.103.255` 负荷管理 | 9 | (k-1)*4+1..4 | 负荷日历 / 调度 | 对 `0-k:96.3.10.255` 做 SET/ACTION | load_control | 首期 |
| `0-0:10.0.107.255` 镜像激活 | 9 | 1 | `0-0:15.0.2.255` | ACTION `0-0:44.0.0.255` method 4 image_activate | upgrade | 延期，动作细节待补 |
| `0-0:10.0.108.255` PUSH | 9 | 1 到 8 | PUSH 调度 / Alarm Monitor | ACTION class 40 method 1 push，参数 0 | protocol.push | 首期 |
| `0-0:10.0.111.255` 功能控制 | 9 | 1 到 8 | `0-0:15.0.7.255` | ACTION class 122 method 1 set_function_status | protocol.function | 首期 |
| `0-1:10.0.106.255` M-Bus 拉闸 | 9 | 1 到 16 | M-Bus 拉闸调度 | 对 4 个 M-Bus Disconnect Control 做 SET/ACTION | m-bus | 首期 |
| `0-1:10.0.111.255` M-Bus 功能控制 | 9 | 1 到 10 | M-Bus 功能调度 | ACTION M-Bus function control method 1 | m-bus | 首期 |
| `0-b:10.0.110.255` M-Bus profile 控制 | 9 | 未给出 | M-Bus 调度 | M-Bus profile 捕获开关 | m-bus | 首期，内容待补 |

关键细节。

1. PUSH 脚本表的脚本号是 1 到 8。IP profile 表里出现的 `715` 和 `815` 是 `7` 和 `8` 加上脚注 15，不是脚本号 715/815。
2. PUSH 脚本 1 到 6 强制，7 对应 Power down，8 对应 Consumer Information，后两个可选。
3. 拉闸和负荷管理脚本的 `execute` 方法对远程客户端不允许调用，只能由本地调度或日历触发。
4. 费率脚本表的默认 `scripts` 是 `Choice(...)`。第一变体里 4 个脚本都写 `active_mask=*` 和 `control_state=[1..2]`，这是范围占位，真实掩码要按 CTI 和费率表确认。
5. MDI reset 脚本 1 和镜像激活脚本 1 的动作表在对象模型里没有打印，只给了触发关系。实现前需要 Hexing/IDIS 确认动作列表。
6. M-Bus 脚本表在扩展 M 中使用，首期实现。其中 `0-b:10.0.110.255` 的脚本内容文档没有打印，需要供应商确认。

脚本引擎的数据结构。

```c
typedef struct {
    uint16_t script_id;
    uint8_t service_id;      /* 1 SET，2 ACTION */
    uint16_t class_id;
    nd_obis_t logical_name;
    uint8_t member_id;       /* 属性号或方法号 */
    nd_axdr_value_t parameter;
} nd_action_spec_t;

typedef struct {
    uint16_t script_id;
    const nd_action_spec_t *actions;
    uint8_t action_count;
} nd_script_t;

typedef struct {
    const nd_script_t *scripts;
    uint8_t script_count;
} nd_script_table_t;

int nd_script_execute(nd_script_table_t *table, uint16_t script_id,
                      nd_cosem_port_t *port, uint8_t client_sap);
```

`nd_script_execute` 做三步。先按 `script_id` 找脚本，再逐条解析 `service_id`、`class_id`、`logical_name`、`member_id`，最后调用 port 的 `set` 或 `action`。任何一条失败就返回对应错误，后续动作不执行。

`tools/validate_scripts.py` 检查 67 条脚本动作的目标。所有具体目标都在 `all_obis.csv` 和 `obis_members.csv` 中，0 problems，报告在 `docs/idis/script_target_check.md`。

生命周期统一为：触发源（调度、日历、Alarm Monitor、HES execute）→ target script 类 → 脚本引擎 → 目标 COSEM 类 → 对应 domain、端口或 infra（仅 target）。`obis_members.csv` 的 `execute` 方法行会带这条链路。



### 5.10 通信 profile 数值

| 参数 | 值或范围 |
|---|---|
| TCP/UDP 端口 | `choice(4059, 61616)`，默认 4059 |
| IP_reference | `0-0:25.1.0.255` 或 `0-0:25.7.0.255` |
| MSS | 1280 |
| 并发连接数 | 1 |
| TCP inactivity timeout | 180 秒 |
| PDU 大小 | 最大接收 1224，发送 1224 |
| IPv4 setup | IP、掩码、网关、DHCP、DNS |
| IPv6 setup | 地址模式、单播、组播、网关、DNS、邻居发现 |
| GPRS | APN、PIN、QoS |
| Auto connect 模式 | 101、102、103、104 |
| Push 目的地 | IPv4 `x.x.x.x:y`，IPv6 `[x:x:x:x:x:x:x:x]:y`，域名，HDLC 逻辑名，SMS 号码 |

三种 medium 的对象集。

| medium | 必选对象 | 说明 |
|---|---|---|
| 共用 | TCP-UDP `0-0:25.0.0.255` IC 41；IPv4 `0-0:25.1.0.255` IC 42 或 IPv6 `0-0:25.7.0.255` IC 48 | 每条 IP 通道至少一个 IP 版本，不能并行 |
| Ethernet | MAC `0-0:25.2.0.255` IC 43；Auto connect `0-0:2.1.0.255` IC 29 | 以太网 MAC、DHCP、连接模式 |
| G3 | G3 MAC counters `0-0:29.0.0.255` IC 90；G3 MAC setup `0-0:29.1.0.255` IC 91；G3 6LoWPAN `0-0:29.2.0.255` IC 92；MAC `0-0:25.2.0.255` IC 43；Auto connect `0-0:2.1.0.255` IC 29 | IPv6 为主；IC 91/92 按 IDIS v1 实现，不按 Blue Book Ed14 的 v2 |
| GPRS | PPP `0-0:25.3.0.255` IC 44；GPRS modem `0-0:25.4.0.255` IC 45；Modem configuration `0-0:2.0.0.255` IC 27；Auto answer `0-0:2.2.0.255` IC 28；Auto connect `0-0:2.1.0.255` IC 29；GSM diagnostic `0-0:25.6.0.255` IC 47 | APN、PIN、QoS、呼叫白名单、唤醒 |

G3 的 IC 91 和 IC 92 在 Blue Book Ed14 有 v2 定义，IDIS 用 v1。实现时读 Blue Book 5.13.6 和 5.13.7，不读 4.13.4 和 4.13.5。

### 5.11 安全常量

| 参数 | 默认测试值 |
|---|---|
| LLS 密码 | `12345678` |
| authentication key | `D0 D1 D2 D3 D4 D5 D6 D7 D8 D9 DA DB DC DD DE DF` |
| global broadcast encryption key | `0F 0E 0D 0C 0B 0A 09 08 07 06 05 04 03 02 01 00` |
| global unicast encryption key | `00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F` |
| master key | `00 11 22 33 44 55 66 77 88 99 AA BB CC DD EE FF` |
| CIP authentication key | `C0 C1 ... CF` |
| CIP unicast key | `10 11 ... 1F` |
| 安全套件 | 0：AES-GCM-128 / GMAC；1：AES-GCM-128 / ECDSA P-256 |
| HLS 机制 | 5 GMAC，6 SHA-256，7 ECDSA |

### 5.12 M-Bus 关键对象

M-Bus 是扩展 M，首期实现。扩展 M 共 83 个对象、475 条成员行，在 `obis_members.csv` 的 phase 9。83 个对象的名字和 OBIS 已按扩展表页内顺序配对，0 个缺失，完整清单在 `all_obis.csv`。

| 类 | 对象数 |
|---|---|
| IC 4 M-Bus value | 32 |
| IC 1 Data | 25 |
| IC 7 Profile | 9 |
| IC 72 M-Bus client | 4 |
| IC 70 Disconnect | 4 |
| IC 74 M-Bus port | 2 |
| IC 9 Script | 2 |
| IC 22 Schedule | 2 |
| IC 11 Special days | 1 |
| IC 20 Calendar | 1 |
| IC 122 Function control | 1 |

| OBIS | IC | 名称 | 说明 |
|---|---|---|---|
| `0-0:24.6.0.255` | 74 | M-Bus master port setup 1 | 主站参数 |
| `0-1:24.6.0.255` | 74 | M-Bus master port setup 2 | 可选 |
| `0-1:24.1.0.255` 到 `0-4:24.1.0.255` | 72 | M-Bus client ch1..4 | 22 个成员，含安装和键管理 |
| `0-1:24.2.1.255` 到 `0-4:24.2.8.255` | 4 | M-Bus value ch1..4 inst1..8 | 32 个值寄存器 |
| `0-1:24.3.0.255` 到 `0-4:24.3.0.255` | 7 | M-Bus load profile ch1..4 | 子表负荷曲线 |
| `0-1:24.4.0.255` 到 `0-4:24.4.0.255` | 70 | M-Bus disconnect ch1..4 | 阀门控制 |
| `0-1:24.5.0.255` 到 `0-4:24.5.0.255` | 7 | M-Bus control log ch1..4 | 拉闸记录 |
| `0-1:96.1.0.255`、`0-1:96.1.1.255` 等 | 1 | M-Bus device ID | 制造号和识别号 |
| `0-1:96.10.3.255` 到 `0-4:96.10.3.255` | 1 | M-Bus profile status | 子表 profile 状态 |
| `0-0:96.11.3.255` | 1 | M-Bus event object | 最近事件码 |
| `0-0:99.98.3.255` | 7 | M-Bus event log | 事件日志 |
| `0-0:96.15.4.255` 到 `0-0:96.15.10.255` | 1 | M-Bus event counters | 访问统计 |
| `0-1:44.1.0.255` | 122 | M-Bus function control | LPCAP_M1..M4 |
| `0-1:10.0.106.255` | 9 | M-Bus disconnector script | 脚本 1..16 |
| `0-1:10.0.111.255` | 9 | M-Bus function control script | 脚本 1..10 |
| `0-b:10.0.110.255` | 9 | M-Bus profile control script | 内容待确认 |
| `0-1:15.0.1.255`、`0-1:15.0.6.255`、`0-1:15.0.7.255` | 22 | M-Bus schedulers | 拉闸、profile、功能 |
| `0-1:13.0.1.255` | 20 | M-Bus disconnect calendar | 阀门日历 |
| `0-1:11.0.1.255` | 11 | M-Bus disconnect special days | 阀门特殊日 |
| `0-1:20.0.0.255` | 19 | M-Bus local port setup | CIP/本地口 |

M-Bus 物理层，wired 和 wireless 都做。

| 模式 | 标准 | 参数 |
|---|---|---|
| wired | EN 13757-2，FT1.2，EN 60870-5-1/2 | 2400 b/s，E,8,1，两线双向 |
| wireless | EN 13757-4，FT3 | C1/C2、T1/T2，单向或双向；SND-IR/CNF-IR 安装；至少缓冲 10 条消息 |

M-Bus 安全。

| 模式 | 算法 | 说明 |
|---|---|---|
| 0 | 不加密 | `encryption_key_status` 为 no encryption_key 或 encryption_key set |
| 5 | AES-CBC | 16 字节 IV，键状态 set and transferred 或 in use |
| 7 | AES-GCM | 12 字节 IV，键状态 set and transferred 或 in use |

键管理走 `set_encryption_key` 和 `transfer_key`。SITP 键传输按 FprEN 13757-7 Annex A，E-meter 不解析 SITP 内容，只转发。

模式 5 的 16 字节初始化向量在 prEN 13757-3 2017 表 48，模式 7 的 12 字节初始化向量在 clause 9.4.6.6 表 51。这两个表不在 IDIS PDF 里，实现前需要 EN 13757-3 标准。完整标准核对清单在 `docs/idis/mbus_standards_checklist.md`。

## 6. 分阶段计划

每个阶段都以 host 测试和 ARM 编译结束。检查项就是本文每个阶段下的复选框。

当前状态：只做需求分析和计划打磨，阶段 0 和阶段 1 暂不执行。

### 阶段 0 文档和数据底座（2 到 3 天）

本阶段大部分是文档和校验脚本。最后一个生成器只写 OBIS 符号头文件，不生成对象表。

- [x] 把四份 PDF 转成文本，放在 `docs/idis/`。
- [x] 写 `tools/parse_idis_om.py`，解析主表为 `object_model.csv`。
- [x] 生成 `object_model_by_class.md`。
- [x] 解析 IP profile 表 7 为 `ip_profile_basic_objects.csv`，补齐 171 行。
- [x] 解析表 8 到 11 为 `ip_profile_comm_objects.csv`。
- [x] 写 `tools/extract_idis_obis.py`，抽取两份 IDIS 文本的全部 OBIS token。
- [x] 写 `tools/build_obis_inventory.py`，合并为 362 个唯一 OBIS，并做集合校验。
- [x] 写 `tools/build_obis_members.py`，展开为 1979 条属性/方法行，带 domain 和生命周期。
- [x] 写 `tools/build_obis_logic_chains.py`，逐成员梳理数据结构、GET/SET/ACTION 链路、domain 依赖、现有代码锚点和缺口。
- [x] 写 `docs/idis/obis_logic_chains.md` 和对象级索引，覆盖 362 个 OBIS。
- [x] 写 `docs/idis/domain_extension_points.md`，逐 domain 列扩展点和接口。
- [x] 写 `docs/idis/architecture-baseline.md`、`state-ownership.md`、`design-readiness.md`。
- [x] 建 `nd_cosem_port`、`nd_dlms_server`、`nd_axdr`、`nd_ip_port`、`nd_mbus`、clock/measurement/profile 接口骨架。
- [x] host walking skeleton：`test_idis_port_skeleton.c`，GET 走通 port、clock 类和 A-XDR。
- [x] 写 `tools/build_script_tables.py`，整理 67 条脚本动作。
- [x] 写 `tools/gen_idis_alarm_map.py`，从 `alarm_bits.csv` 生成 52 位、57 个事件码的告警映射。
- [x] 写 `tools/validate_bluebook.py`，对照 Blue Book 类定义，补上 `capture` 和 Profile v0 方法。
- [x] 写 `tools/extract_event_data.py`，整理 180 个事件码和 52 个告警位。
- [x] 写 `docs/idis/README.md` 和 `edition-deltas.md`。
- [ ] 加 `tools/gen_idis_ids.py`，从 CSV 生成 `targets/idis_ip_meter/mapper_idis/nd_idis_ids.h`，包含约 60 个关键 `nd_obis_t` 常量。不生成对象表。
- [ ] 抽查 20 个对象，对照 PDF 的 IC、OBIS、属性号、方法号和访问权限。

验收：`parse_idis_om.py` 输出 356 个对象；`all_obis.csv` 是 362 个 OBIS；`obis_members.csv` 是 1979 行且没有 unmapped；`obis_logic_chains.csv` 是 1979 行且每行有数据结构和链路；`script_tables.csv` 是 67 条；`build_obis_inventory.py` 的集合校验退出 0；`ip_profile_basic_objects.csv` 是 171 行；生成的 ID 头能编译。

### 阶段 1 A-XDR（3 到 5 天）

本阶段是第一个产品代码，新增 `components/protocol/dlms` 的 A-XDR 实现和 host 测试。

文件：

- `components/protocol/dlms/include/nd_axdr.h`
- `components/protocol/dlms/src/nd_axdr.c`
- `tests/unit/test_axdr.c`

实现：

- [ ] writer/reader 初始化和错误位。
- [ ] 标量读写：null、boolean、double-long、double-long-unsigned、octet-string、visible-string、integer、long、unsigned、long-unsigned、long64、long64-unsigned、enum、float32、float64。
- [ ] 复合读写：array、structure、date-time、date、time、bit-string。
- [ ] `scaler_unit` 和 `nd_obis_t` 的辅助函数。
- [ ] 长度检查、溢出、截断。

测试：

- [ ] 每个类型编码后再解码，值相等。
- [ ] `date_time` 的 12 字节，通配值 0xFF/0xFFFF/0x8000。
- [ ] 空数组、空结构、null data。
- [ ] 截断输入返回错误，不越界。
- [ ] 无 malloc、无全局变量。

验收：`ctest -R axdr` 全绿；ARM Cortex-M0 编译。

### 阶段 2A domain 状态和契约（1 到 2 周，与阶段 2 并行）

阶段 2 的类处理器不能自己算业务。本阶段先把 domain 状态和纯函数做出来，类处理器只做 OBIS 映射和 A-XDR。

文件：

- `domain/metering/measurement.h`
- `domain/metering/energy_set.h`、`energy_set.c`
- `domain/metering/demand_history.h`、`demand_history.c`
- `domain/tariff/activity_calendar.h`、`activity_calendar.c`
- `domain/freeze/capture.h`、`capture.c`
- `domain/events/event_record.h`、`event_record.c`
- `domain/load_control/disconnect.h`、`disconnect.c`
- `domain/common/clock_value.h`
- `tests/unit/test_domain_contracts.c`、`test_energy_set.c`、`test_demand_history.c`、`test_activity_calendar.c`、`test_capture.c`

实现：

- [ ] `nd_energy_read_set`：active import/export、reactive Q1 到 Q4、apparent，`+R/-R` 和 combined 派生。
- [ ] `nd_energy_set` 加 `meter_const`，fraction 能换算。
- [ ] `nd_demand_history_on_period`：last/current/capture_time/period_start 滚动。
- [ ] `nd_activity_calendar_activate`：passive -> active 原子切换。
- [ ] `nd_activity_calendar_select`：日期 -> season -> weekday -> day_id -> start_time。
- [ ] `nd_capture_snapshot` 的 count/type/status 校验。
- [ ] `nd_disconnect_apply`：按 Blue Book 表 25 的 control_mode 矩阵做状态转换。
- [ ] `nd_clock_value` 和 `nd_datetime_t` 的转换。

测试：

- [ ] 电能四象限和 combined 的边界值。
- [ ] 需量周期滚动、reset、next_period。
- [ ] 日历激活原子性、跨季、跨日、通配字段。
- [ ] capture 类型和顺序。
- [ ] disconnect 六种触发、control_mode 0 到 6。
- [ ] 所有 domain 头文件通过 `tools/check_domain_contracts.py`。

验收：`ctest -R domain` 全绿；阶段 2 的类处理器只调用 domain API，不出现电能/需量/费率计算。

### 阶段 2 COSEM 核心和基础类（2 到 3 周）

本阶段实现 DLMS 的 port 声明，以及 target 的 COSEM 分派和基础类处理器。对象级成员在 `obis_members.csv` 的 phase 3、4、5、6a、6b、6c 中，按下面的类表逐项接。

文件：

- `components/protocol/dlms/include/nd_cosem_port.h`
- `targets/idis_ip_meter/cosem/nd_cosem_classes.h`
- `targets/idis_ip_meter/cosem/nd_cosem_port.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_data.c`
- `nd_ic_register.c`
- `nd_ic_extended_register.c`
- `nd_ic_demand_register.c`
- `nd_ic_clock.c`
- `nd_ic_script_table.c`
- `nd_ic_single_action.c`
- `nd_ic_special_days.c`
- `nd_ic_register_activation.c`
- `nd_ic_activity_calendar.c`

实现：

- [ ] `nd_cosem_port_t` 的 get/set/action 三个入口。
- [ ] `nd_cosem_port.c` 按 `switch (class_id)` 调用类处理器；未知 class_id 返回 `ND_ERR_OBJECT_UNDEFINED`。
- [ ] 每个类处理器按 OBIS 分支，已知对象调用 domain、端口或 infra（仅 target），未知 OBIS 返回 `ND_ERR_OBJECT_UNDEFINED`。
- [ ] 访问权限在类处理器里按 SAP 检查，越权返回 `ND_ERR_ACCESS_DENIED`。
- [ ] IC 1 Data 的静态值和回调值。
- [ ] IC 3 Register 的值、scaler_unit、reset。
- [ ] IC 4 Extended register 的 status、capture_time。
- [ ] IC 5 Demand register 的当前/上次平均值。
- [ ] IC 6 Register activation 的 assignment、mask_list、active_mask。
- [ ] IC 8 Clock 的 9 个属性，date_time 编解码，DST 字段。
- [ ] IC 9 Script table 的 script9 结构，execute。
- [ ] IC 11 Special days 的 entries。
- [ ] IC 20 Activity calendar 的主动/被动表。
- [ ] IC 22 Single action schedule 的 script22、type、execution_time。

关键 ID：

- Clock `0-0:1.0.0.255`。
- Register `1-0:1.8.0.255`、`1-0:2.8.0.255`。
- Script `0-0:10.0.100.255`。
- Schedule `0-0:15.0.0.255`。
- Special days `0-0:11.0.0.255`。
- Register activation `0-0:14.0.1.255`。

测试：

- [ ] port 对已知 class_id 调用对应类处理器，未知 class_id 返回 object undefined。
- [ ] 每个类处理器对已知 OBIS 命中，未知 OBIS 返回 object undefined。
- [ ] GET 属性 1、2、3；SET 可写属性；越权写返回 access denied。
- [ ] 脚本执行调用到目标方法，参数正确。
- [ ] Clock 写入后读回一致，通配字段处理正确。
- [ ] Activity calendar 切换主动/被动表。

验收：`ctest -R cosem` 全绿；一个 host 小程序能读 `0-0:1.0.0.255` 属性 2。

### 阶段 3 APDU 和关联（2 到 3 周）

本阶段先做关联和 SAP。对象级成员是 `obis_members.csv` 的 phase 3，覆盖 `0-0:40.0.0.255`、`0-0:41.0.0.255`、光口 HDLC `0-0:22.0.0.255` 和本地口 `0-0:20.0.0.255`。

文件：

- `components/protocol/dlms/include/nd_dlms_server.h`
- `components/protocol/dlms/include/nd_dlms_assoc.h`
- `nd_dlms_apdu.{h,c}`
- `src/nd_dlms_assoc.c`
- `src/nd_dlms_get.c`
- `src/nd_dlms_set.c`
- `src/nd_dlms_action.c`
- `src/nd_dlms_link.c`
- `components/protocol/dlms/src/links/nd_hdlc_link.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_association.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_sap.c`
- `tests/unit/test_dlms_apdu.c`
- `tests/unit/test_dlms_assoc.c`

实现：

- [ ] AARQ/AARE 解析和编码。
- [ ] RLRQ/RLRE。
- [ ] GET/GET-response，支持 logical-name 和 selective access 的最小集；GET 调用 `nd_cosem_port_t.get`。
- [ ] SET/SET-response；SET 调用 `nd_cosem_port_t.set`。
- [ ] ACTION/ACTION-response；ACTION 调用 `nd_cosem_port_t.action`。
- [ ] 错误码：object undefined 2，attribute undefined 6，type mismatch 8，access denied 3，operation not possible。
- [ ] invoke-id 和 priority 原样返回。
- [ ] SAP 16、1、102 的关联状态机。
- [ ] IC 15 Current association `0-0:40.0.0.255` 的最小属性集，类实现在 target。
- [ ] IC 17 SAP assignment `0-0:41.0.0.255` 的 `asslist_type` 和 connect_logical_device，类实现在 target。
- [ ] HDLC 链路：0x7E 标志、地址、控制、HCS/FCS、分段重组。
- [ ] 启动时声明 PDU 1224。

测试：

- [ ] AARQ/AARE 字节向量，三个 SAP。
- [ ] GET `0-0:1.0.0.255` 属性 2 的完整 APDU。
- [ ] SET 和 ACTION 的成功/失败路径。
- [ ] 未知对象、未知属性、越权。
- [ ] HDLC 单帧、多帧、坏 FCS、超时。
- [ ] 一个 host 端到端：模拟客户端发 AARQ，读时钟，收 RLRQ。

验收：`ctest -R dlms` 全绿；`tools/check-layers.sh` 通过。

### 阶段 4 安全（3 到 4 周）

对象级成员是 `obis_members.csv` 的 phase 4，覆盖 `0-0:43.0.0.255` 的 6 个属性和 8 个方法，以及 `0-0:43.1.0.255`、`0-0:43.1.1.255` 两个帧计数器。

文件：

- `components/protocol/dlms/include/nd_dlms_security.h`
- `src/nd_dlms_security.c`
- `src/nd_dlms_cipher.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_security_setup.c`
- `tests/unit/test_dlms_security.c`

实现：

- [ ] 安全策略、安全套件、client/server system title。
- [ ] LLS。
- [ ] HLS GMAC，mechanism 5。
- [ ] HLS SHA-256，mechanism 6。
- [ ] 安全套件 0 的 AES-GCM-128。
- [ ] 安全套件 1 的 ECDSA P-256 签名/验签。
- [ ] 全局单播、广播、认证密钥。
- [ ] 帧计数器 TX、RX unicast、RX broadcast。
- [ ] 重放拒绝。
- [ ] key_transfer、key_agreement 的最小路径。
- [ ] AARQ/RLRQ 的 InitiateRequest 加密。
- [ ] Security setup `0-0:43.0.0.255` 的 6 个属性和 8 个方法。
- [ ] 帧计数器对象 `0-0:43.1.0.255`、`0-0:43.1.1.255`。

测试：

- [ ] 默认测试密钥加载。
- [ ] AES-GCM 标准向量。
- [ ] GMAC 认证成功/失败。
- [ ] 重放帧计数器拒绝。
- [ ] 密钥轮换后 RX 计数器清零。
- [ ] 安全策略 0/1/2/3 下的访问矩阵。

验收：`ctest -R security` 全绿；与已知 DLMS 客户端工具完成一次 HLS 关联（需要标准文档或测试工具）。

### 阶段 5 Profile Generic 和日志（3 到 4 周）

对象级成员是 `obis_members.csv` 的 phase 5，domain 是 `freeze`、`events/freeze`、`metering+freeze`、`events+freeze`。先做 Billing Profile 和 Standard Event Log，再做两个 Load Profile 和 PQ Profile。

文件：

- `targets/idis_ip_meter/cosem/classes/nd_ic_profile_generic.c`
- `targets/idis_ip_meter/cosem/nd_cosem_profile_store.c`
- `targets/idis_ip_meter/cosem/nd_cosem_log.c`
- `targets/idis_ip_meter/cosem/nd_idis_capture.c`
- `tests/unit/test_profile_generic.c`

实现：

- [ ] capture_objects 解析和编码，按 5.5.1 的 22 个 profile 容量。
- [ ] capture dispatcher 用 `domain/freeze/capture.h` 的 `nd_capture_snapshot_t`，按 capture_objects 顺序取值。
- [ ] capture_period 0、300、600、900、1800、3600、86400。
- [ ] 环形缓冲，entries_in_use、profile_entries。
- [ ] sort_method 1 和 4。
- [ ] 按 range 和 entry 的 selective access。
- [ ] null-data 压缩编码，按 5.5.1 的时间、status、值三类规则。
- [ ] profile status 的 8 位。
- [ ] reset 方法。
- [ ] method 2 `capture`，按 Blue Book 4.3.6，IDIS 7.6 的账单捕获依赖它。
- [ ] IC 7 v0 的 method 3 `get_buffer_by_range` 和 method 4 `get_buffer_by_index`，只给 display 对象。
- [ ] 掉电后恢复头尾指针。
- [ ] 事件日志的 100 条容量。
- [ ] 账单 profile 的 13 条容量。

测试：

- [ ] 960 条写入后回绕，最旧记录被覆盖。
- [ ] 按时间范围读 10 条，顺序正确。
- [ ] 按 entry 读。
- [ ] 压缩模式下连续相同值编码为 null-data。
- [ ] 调用 method 2 `capture` 追加一条账单记录。
- [ ] 调用 method 3/4 读取 display buffer。
- [ ] 掉电中断后恢复，CRC 校验失败时回退。
- [ ] 账单触发写入一条，13 次后回绕。

验收：`ctest -R profile` 全绿；LP1 缓冲在 48 KB 内。

### 阶段 6 IDIS 对象集和用例（4 到 6 周）

本阶段按 `obis_members.csv` 的 phase 和 domain 分三组推进。每组开始前先导出该组的成员清单，完成后逐行销项。

拆成三个可独立验收的单元。

#### 6a OBIS 符号和计量映射

本组的成员来自 `obis_members.csv` 的 phase 6a，domain 为 `metering`、`metering.demand`、`metering.demand+freeze`、`metering.measurement`、`tariff`、`common.clock`、`product`。每个成员行都带生命周期链路，类处理器按该链路直接调用 domain、端口或 infra（仅 target）。

文件：

- `targets/idis_ip_meter/mapper_idis/nd_idis_ids.h`
- `targets/idis_ip_meter/cosem/nd_idis_system.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_register.c` 等类文件
- `tests/unit/test_idis_ids.c`
- `tests/unit/test_idis_meter.c`

实现：

- [ ] 从 `obis_members.csv` 生成 `nd_idis_ids.h`，覆盖 171 个 BASIC 对象、33 个 push/comm 对象和扩展对象的 OBIS 符号。不生成对象表。
- [ ] 对象是否存在由 target 的编译期配置决定。104/105 用 `ND_IDIS_DEVICE` 宏，medium 由 target 选择编译对应类。
- [ ] 每个类处理器按 OBIS 符号分支，已知对象调用 domain、端口或 infra（仅 target），未知对象返回 `ND_ERR_OBJECT_UNDEFINED`。
- [ ] 扩展位：D、M、L、G、E、G3、I4、I6、C。
- [ ] System Title 生成和校验，T1 按 104 或 105。
- [ ] 逻辑设备名 16 字节，T1 用 `104` 或 `105`。
- [ ] 设备 ID 1..6。
- [ ] 电能寄存器 1-0:1.8.x、2.8.x、3.8.x、4.8.x、5-8.8.x、15/16.8.x 在 register 类里调用 `nd_energy_set_t` 和 `nd_energy_read_set`。
- [ ] 无功、视在、费率寄存器映射；Q1 到 Q4 存 domain，`+R/-R` 和 combined 由 domain 派生。
- [ ] 瞬时量、平均量、需量映射。
- [ ] 时钟读写映射。
- [ ] 当前费率映射。
- [ ] Activity Calendar 用 `nd_activity_calendar_select`，输出 script logical name + selector。
- [ ] 脚本引擎核心 `nd_script_execute`，通过 `nd_cosem_port_t` 执行 SET 和 ACTION。
- [ ] 费率脚本表 `0-0:10.0.100.255`，脚本 1..4，动作按 `script_tables.md`。
- [ ] MDI reset 脚本表 `0-0:10.0.1.255`，脚本 1，动作待确认。
- [ ] CTI 文件生成，声明支持的对象、104/105、medium 和扩展。

测试：

- [ ] 104 target 不编译 105 分支，GET L2/L3 OBIS 返回 object undefined。
- [ ] 105 target 编译 L2/L3 分支，GET L2/L3 OBIS 命中。
- [ ] 读 `1-0:1.8.0.255` 得到电能账本值乘 scaler。
- [ ] 执行费率脚本 1，`0-0:14.0.1/2.255` 的 active_mask 和 `0-1:96.3.10.255` 的 control_state 正确。
- [ ] 执行 MDI 脚本 1，billing profile 捕获一条记录。
- [ ] 写时钟回读一致。
- [ ] System Title 字节和 LDN 字符串符合 6.1。
- [ ] CTI 覆盖支持对象清单，声明 104/105、medium 和扩展。

#### 6b 告警、事件和通信监视

本组的成员来自 `obis_members.csv` 的 phase 6b，domain 为 `events`、`events+freeze`、`events/freeze`。`1-0:31.4.0.255`、`1-0:51.4.0.255`、`1-0:71.4.0.255` 的 IC 21/5 冲突对象先按冲突条目挂起，等 Hexing/IDIS 确认。

文件：

- `targets/idis_ip_meter/cosem/nd_idis_alarm.c`
- `targets/idis_ip_meter/cosem/nd_idis_event.c`
- `targets/idis_ip_meter/cosem/nd_idis_comms.c`
- `tests/unit/test_idis_alarm.c`

实现：

- [ ] `domain/events` 检测器输出 `nd_event_record_t`，target event engine 映射 event code、counter、alarm bit。
- [ ] Alarm Register 1/2 的 32 位。
- [ ] Alarm Filter 1/2。
- [ ] Alarm Descriptor 1/2。
- [ ] Alarm Monitor 1/2，阈值 0。
- [ ] 告警处理顺序：AR → AD → Monitor → Push。
- [ ] 事件对象 0-0:96.11.0..6.255。
- [ ] Standard Event Log 0-0:99.98.0.255。
- [ ] Fraud Detection Log 0-0:99.98.1.255。
- [ ] Power Quality Log 0-0:99.98.4.255。
- [ ] Communication Log 0-0:99.98.5.255。
- [ ] Communication Details Log 0-0:99.98.6.255。
- [ ] Event Counter 0-0:96.15.0..10.255。
- [ ] 通信会话开始/结束事件 26..29。

测试：

- [ ] 按 7.3.2.1.3 的 15 步表格逐步验证。
- [ ] AR 置位、AD 复制、Monitor 触发 Push。
- [ ] HES SET AD 清位后，下一次同事件再触发。
- [ ] 事件对象初值 255，第一次事件后变事件码。
- [ ] 通信日志 100 条回绕。

#### 6c PUSH、功能控制和拉闸

本组的成员来自 `obis_members.csv` 的 phase 6c，domain 为 `protocol.push`、`protocol.function`、`load_control`、`display`、`display/protocol`。三种 medium 共用 Push 对象，目的地址由 `send_destination_and_method` 选择 Ethernet、G3 或 GPRS。

文件：

- `targets/idis_ip_meter/cosem/nd_idis_push.c`
- `targets/idis_ip_meter/cosem/nd_idis_function.c`
- `targets/idis_ip_meter/cosem/nd_idis_disconnect.c`
- `tests/unit/test_idis_push.c`
- `tests/unit/test_idis_function.c`

实现：

- [ ] Push setup v1 的 11 个属性和 push 方法。
- [ ] push_object_list 的 capture_object_definition。
- [ ] send_destination_and_method 的 TCP/UDP/HDLC/SMS。
- [ ] communication_window、randomisation、retries、repetition_delay。
- [ ] push_protection_parameters。
- [ ] Data Notification APDU。
- [ ] Push 脚本表 0-0:10.0.108.255，脚本 1..6 强制，7/8 可选。
- [ ] Push action scheduler 0-1..0-3:15.0.4.255。
- [ ] Push on connectivity `0-0:25.9.0.255`。
- [ ] Push on alarm `0-4:25.9.0.255`。
- [ ] Push on installation `0-7:25.9.0.255`。
- [ ] 功能控制 `0-0:44.1.0.255` 和脚本 1..8，参数按 `script_tables.md`。
- [ ] 拉闸控制 `0-0:96.3.10.255` 用 `nd_disconnect_snapshot_t`，target relay adapter 执行。
- [ ] 拉闸控制 0/1/2 状态和 control_mode 0 到 6。
- [ ] 拉闸脚本 1..4。
- [ ] 负荷管理脚本表 `0-0:10.0.103.255`，继电器 k 的脚本 `(k-1)*4+1..4`。
- [ ] 拉闸和负荷管理脚本的远程 `execute` 拒绝。
- [ ] 拉闸日历、特殊日、调度器。

测试：

- [ ] Push 目的地字符串按 11.1 节格式编码。
- [ ] 通信窗口内/外触发，随机延迟在范围内。
- [ ] 重试次数和间隔。
- [ ] 功能控制 true/false 切换 LPCAP_1/2。
- [ ] 执行 push 脚本 1，调用 `0-1:25.9.0.255` 的 push。
- [ ] 执行功能控制脚本 1，LPCAP_1 和 LPCAP_2 置 true。
- [ ] 远程 execute 拉闸/负荷脚本被拒绝。
- [ ] 拉闸状态机：connected → ready → disconnected → connected。
- [ ] 脚本执行顺序和参数。

验收：`ctest -R idis` 全绿；一个 host 场景从告警事件走到 Push 报文。

### 阶段 7 IP 传输（4 到 8 周，三种 medium）

三种 medium 共用 `nd_ip_port_t`、DLMS wrapper、TCP/UDP 和 IPv4/IPv6 对象。先做共用层，再分 7A、7B、7C 三条支线。每条支线都以 host 假栈测试加一块真实硬件集成结束。

共用文件：

- `components/services/ip/include/nd_ip_port.h`
- `components/protocol/dlms/include/nd_dlms_wrapper.h`
- `components/protocol/dlms/src/links/nd_dlms_wrapper.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_tcp_udp.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_ipv4.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_ipv6.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_auto_connect.c`
- `tests/unit/test_dlms_wrapper.c`
- `tests/unit/test_ip_objects.c`

共用实现：

- [ ] `nd_ip_port_t` 的 open/close/send/recv。
- [ ] DLMS wrapper 头：版本、源 WPort、目的 WPort、长度。
- [ ] WPort 到 SAP 的映射。
- [ ] TCP 连接的关联生命周期。
- [ ] UDP 的 inactivity timeout。
- [ ] TCP-UDP setup `0-0:25.0.0.255`。
- [ ] IPv4 setup `0-0:25.1.0.255`。
- [ ] IPv6 setup `0-0:25.7.0.255`。
- [ ] Auto connect `0-0:2.1.0.255`，模式 101..104。
- [ ] 端口 4059/61616，MSS 1280，timeout 180 秒。
- [ ] host 假 IP 栈，支持 TCP、UDP 和断线重连。

共用测试：

- [ ] wrapper 编码/解码，长度边界。
- [ ] TCP 分段、重组、半包。
- [ ] UDP 丢包和乱序。
- [ ] 连接断开后关联释放。
- [ ] 无活动 180 秒后关联释放。
- [ ] host 假 IP 栈跑通 AARQ → GET → RLRQ。
- [ ] 104 和 105 两种设备配置都能通过。

#### 7A Ethernet

文件：

- `targets/idis_ip_meter/net_ethernet.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_mac.c`
- `tests/unit/test_net_ethernet.c`

实现：

- [ ] MAC address setup `0-0:25.2.0.255`，IC 43。
- [ ] Auto connect `0-0:2.1.0.255`，IC 29。
- [ ] IPv4 或 IPv6 选择，`IP_reference` 指向 `0-0:25.1.0.255` 或 `0-0:25.7.0.255`。
- [ ] DHCP 和静态地址。
- [ ] TCP 服务端和 UDP 服务端。

测试：

- [ ] MAC 只读。
- [ ] DHCP 和静态地址切换。
- [ ] 连接模式 101..104。
- [ ] TCP 会话和断线重连。

硬件集成：

- [ ] target 侧 `nd_ip_port_t` 绑定 lwIP。
- [ ] 内存预算：IP 栈缓冲不占用 profile 缓冲。
- [ ] 链路断开和 Auto connect 恢复。

#### 7B G3-PLC

文件：

- `targets/idis_ip_meter/net_g3.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_g3.c`
- `tests/unit/test_net_g3.c`

实现：

- [ ] G3-PLC MAC counters `0-0:29.0.0.255`，IC 90 v1。
- [ ] G3-PLC MAC setup `0-0:29.1.0.255`，IC 91 v1。
- [ ] G3-PLC 6LoWPAN `0-0:29.2.0.255`，IC 92 v1。
- [ ] MAC address setup `0-0:25.2.0.255`，IC 43。
- [ ] Auto connect `0-0:2.1.0.255`，IC 29。
- [ ] IPv6 地址、邻居发现、路由表。

测试：

- [ ] IC 91 的 22 个属性和 1 个方法 `mac_get_neighbour_table_entry`。
- [ ] IC 92 的 19 个属性。
- [ ] 6LoWPAN 地址配置和邻居发现。
- [ ] G3 链路断开后重连。

硬件集成：

- [ ] target 侧 `nd_ip_port_t` 绑定 G3 6LoWPAN 栈。
- [ ] 版本按 IDIS v1，不按 Blue Book Ed14 v2。
- [ ] 掉线和 Auto connect 模式。

#### 7C GPRS

文件：

- `targets/idis_ip_meter/net_gprs.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_ppp.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_gprs.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_modem.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_auto_answer.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_gsm.c`
- `tests/unit/test_net_gprs.c`

实现：

- [ ] PPP setup `0-0:25.3.0.255`，IC 44。
- [ ] GPRS modem setup `0-0:25.4.0.255`，IC 45。
- [ ] Modem configuration `0-0:2.0.0.255`，IC 27。
- [ ] Auto answer `0-0:2.2.0.255`，IC 28。
- [ ] Auto connect `0-0:2.1.0.255`，IC 29。
- [ ] GSM diagnostic `0-0:25.6.0.255`，IC 47。
- [ ] APN、PIN、QoS、呼叫白名单、唤醒。

测试：

- [ ] APN 和 PIN 读写。
- [ ] 呼叫白名单匹配和 call_type 0/1。
- [ ] PPP 连接和断开。
- [ ] GSM operator、status、cell_info、neighbour cells。
- [ ] 唤醒后建立 IP 连接并 Push。

硬件集成：

- [ ] target 侧 `nd_ip_port_t` 绑定 PPP/GPRS 栈。
- [ ] SIM、APN、PIN 工装参数。
- [ ] 掉线和 Auto connect 模式。

### 阶段 8 产品装配和一致性（6 到 10 周）

产品矩阵是六个 target，共享 `targets/idis_ip_meter/` 的 `cosem/`、`mapper_idis/` 和 `common/`。

| target | 设备 | medium |
|---|---|---|
| `meter_electricity_idis_104_eth` | 104 | Ethernet |
| `meter_electricity_idis_104_g3` | 104 | G3 |
| `meter_electricity_idis_104_gprs` | 104 | GPRS |
| `meter_electricity_idis_105_eth` | 105 | Ethernet |
| `meter_electricity_idis_105_g3` | 105 | G3 |
| `meter_electricity_idis_105_gprs` | 105 | GPRS |

文件：

- `products/meter_electricity_idis_104_eth/product.yaml` 等六份
- `targets/idis_ip_meter/common/main.c`
- `targets/idis_ip_meter/common/persistence/...`
- `targets/idis_ip_meter/<variant>/CMakeLists.txt`
- `tests/unit/test_idis_end_to_end.c`

实现：

- [ ] 六份产品清单：domain 组件、protocol.dlms、services.ip、protocol.mbus（可选）。
- [ ] 组合根：创建计量、费率、负荷控制、IDIS 类、IP 链路。
- [ ] 按设备类型选择 `ND_IDIS_DEVICE` 编译分支，按 medium 选择网络适配。
- [ ] 持久化分区和掉电恢复。
- [ ] System Title 和 LDN 写入产品参数，T1 用 104 或 105。
- [ ] CTI 文件，声明 104/105、medium 和扩展。
- [ ] IDIS 一致性测试用例，按设备类型和 medium 分组。
- [ ] 生产工装参数：密钥、APN、IP、Push 目的地、G3 参数。

测试：

- [ ] 六个 target 都通过 host 端到端：上电、关联、读电能、读时钟、改费率、拉闸、告警 Push。
- [ ] 104 和 105 的对象集差异正确。
- [ ] Ethernet、G3、GPRS 三个 medium 的对象集正确。
- [ ] 掉电重启后，电能、告警、profile、帧计数器保持。
- [ ] 六个 target 的 ARM 编译和链接。
- [ ] IDIS 测试套件通过，或列出未通过项。

验收：`ctest` 全绿；`tools/check-layers.sh`、`tools/check_components.py`、`tools/check-arm.sh` 通过；六个 target 的 CTI 和测试报告归档。

### 阶段 9 M-Bus 扩展 M（6 到 10 周）

M-Bus 是扩展 M，首期实现。它独立于三种 IP medium，可以装在 104 和 105 上。wired 和 wireless 都做，共用 `nd_mbus_link_t` 和 IC 72，两个链路驱动都要通过测试。

对象范围是 `obis_members.csv` 的 phase 9，共 475 条成员行。

| 对象组 | OBIS | IC | 说明 |
|---|---|---|---|
| M-Bus master port setup | `0-0:24.6.0.255`，可选 `0-1:24.6.0.255` | 74 | 主站串口参数 |
| M-Bus client ch1..4 | `0-1:24.1.0.255` 到 `0-4:24.1.0.255` | 72 | 22 个成员，含安装、抄读、键管理 |
| M-Bus value ch1..4 inst1..8 | `0-1:24.2.1.255` 到 `0-4:24.2.8.255` | 4 | 32 个值寄存器 |
| M-Bus device ID ch1..4 | `0-1:96.1.0.255`、`0-1:96.1.1.255` 等 | 1 | 制造号、识别号 |
| M-Bus profile status ch1..4 | `0-1:96.10.3.255` 到 `0-4:96.10.3.255` | 1 | profile 状态 |
| M-Bus load profile ch1..4 | `0-1:24.3.0.255` 到 `0-4:24.3.0.255` | 7 | 子表负荷曲线 |
| M-Bus control log ch1..4 | `0-1:24.5.0.255` 到 `0-4:24.5.0.255` | 7 | 拉闸记录 |
| M-Bus disconnect ch1..4 | `0-1:24.4.0.255` 到 `0-4:24.4.0.255` | 70 | 阀门控制 |
| M-Bus 调度/日历/脚本 | `0-1:15.0.1.255`、`0-1:13.0.1.255`、`0-1:11.0.1.255`、`0-1:10.0.106.255` 等 | 22/20/11/9 | 拉闸和功能控制 |
| M-Bus 事件 | `0-0:96.11.3.255`、`0-0:99.98.3.255` | 1/7 | M-Bus 事件日志 |
| M-Bus 事件计数器 | `0-0:96.15.4.255` 到 `0-0:96.15.10.255` | 1 | 子表访问统计 |
| M-Bus function control | `0-1:44.1.0.255` | 122 | LPCAP_M1..M4 |
| M-Bus profile control script | `0-b:10.0.110.255` | 9 | 内容待确认 |

文件：

- `components/protocol/mbus/include/nd_mbus.h`
- `components/protocol/mbus/src/nd_mbus_master.c`
- `components/protocol/mbus/src/nd_mbus_wireless.c`
- `components/protocol/mbus/src/nd_mbus_security.c`
- `targets/idis_ip_meter/cosem/classes/nd_ic_mbus_client.c`
- `targets/idis_ip_meter/mbus_wired.c`
- `targets/idis_ip_meter/mbus_wireless.c`
- `tests/unit/test_mbus_frame.c`
- `tests/unit/test_mbus_client.c`
- `tests/unit/test_mbus_security.c`

实现：

- [ ] M-Bus 帧格式。wired 用 EN 13757-2、FT1.2、2400 b/s、E,8,1；wireless 用 EN 13757-4、C1/C2/T1/T2、FT3。
- [ ] M-Bus master port setup `0-0:24.6.0.255` 和可选 `0-1:24.6.0.255`。
- [ ] M-Bus client ch1..4 `0-1..4:24.1.0.255`，22 个成员。
- [ ] client 方法：`slave_install`、`slave_deinstall`、`capture`、`reset_alarm`、`synchronise_clock`、`data_send`、`transfer_key`、`set_encryption_key`。
- [ ] M-Bus value ch1..4 inst1..8，VIF/VIFE 到 `scaler_unit` 的转换。
- [ ] M-Bus device ID 和 identification_number，4 元组唯一性。
- [ ] M-Bus load profile ch1..4，至少 10 天小时数据。
- [ ] M-Bus 拉闸、调度、日历、特殊日、脚本 1..16。
- [ ] M-Bus 事件对象、事件日志、事件计数器。
- [ ] M-Bus function control 和脚本 1..10。
- [ ] M-Bus profile control script `0-b:10.0.110.255`，动作待确认。
- [ ] 加密模式 0、5、7。模式 5 用 AES-CBC，模式 7 用 AES-GCM。
- [ ] `encryption_key_status` 属性 14 和键状态机。
- [ ] SITP 键传输，`transfer_key` 和 `set_encryption_key`。
- [ ] wireless M-Bus 安装 SND-IR/CNF-IR，至少缓冲 10 条消息。
- [ ] OMS adapter 单设备映射。
- [ ] M-Bus 固件升级经 Image Transfer 对象，子表侧按 EN 13757。

测试：

- [ ] wired M-Bus 两线双向收发，2400 E,8,1。
- [ ] wireless M-Bus 安装、单向/双向 T1/T2、C1/C2。
- [ ] VIF 到 scaler_unit 的自动和手动两种场景。
- [ ] 4 元组设备识别唯一性。
- [ ] 键模式 5 和 7 的加密/解密向量。
- [ ] SITP 键传输和 `encryption_key_status` 状态迁移。
- [ ] M-Bus profile 10 天回绕。
- [ ] 拉闸脚本 1..16 和阀门状态。
- [ ] 功能控制脚本 1..10。
- [ ] 104 和 105 都能编译并运行 M-Bus 扩展。

验收：`ctest -R mbus` 全绿；wired 和 wireless 各一块硬件回环通过；CTI 声明扩展 M 和物理层模式。

## 7. 首期不做

以下项在文档里是可选或扩展，首期不实现。它们仍保留在 `all_obis.csv` 和 `obis_members.csv` 中，状态标为延期，CTI 中声明不支持。

1. CIP consumer information push。可选，SAP 103。
2. NTP 客户端。IC 100，可选。
3. 固件实际激活和 bootloader 联动。Image Transfer 对象和签名校验在阶段 8 做，激活流程后接。
4. DLMS client。只做 server。
5. 蓝牙、ZigBee、M-Bus 无线之外的无线协议。
6. 多实例。先一个电表实例，多实例留到组件稳定后。

三种 medium 和 M-Bus 都在首期，Ethernet、G3、GPRS、wired M-Bus、wireless M-Bus 没有延期项。

## 8. 风险

| 风险 | 影响 | 处理 |
|---|---|---|
| Blue/Green 版本比 IDIS 引用版本新 | 类版本和字段可能不同，按新版本实现会偏离 IDIS | 按 `edition-deltas.md` 读旧版本定义；行为冲突以 IDIS 为准 |
| 没有 IP 栈 | 阶段 7 无法在硬件上跑 | 三条 medium 各自定栈：Ethernet + lwIP，G3 6LoWPAN，GPRS PPP |
| 171 个 BASIC 加 push/comm 对象都要过一致性 | 任何遗漏都会导致认证失败 | `obis_members.csv` 逐行销项；M-Bus 在 phase 9 逐行销项 |
| OBIS 冲突 | `1-0:31/51/71.4.0.255` 同时属 IC 21 和 IC 5，无法建类处理器分支 | 开发前找 Hexing/IDIS 确认；矩阵中标 conflict |
| 脚本动作缺失 | MDI 和镜像脚本只给了触发关系，没有动作列表；费率脚本用 `*` 占位 | 供应商确认前按 `script_tables.md` 的待定项挂起，不猜参数 |
| Flash 预算 | 4 个 profile 加日志约 200 KB，若目标 flash 小会不够 | 目标 MX25L3206E 4 MB，先锁分区 |
| 加密性能 | AES-GCM/ECDSA 在 Cortex-M0 上慢 | 用现有 nx_crypto 硬件加速；测 PDU 加解密耗时 |
| 旧 DLMS 代码误导 | `pkg_dlms.c` 有全局状态和旧 A-XDR | 只读参考，不 include，不接线 |
| 掉电一致性 | Profile 和帧计数器损坏 | 双备份、CRC、先写后切头 |
| 一致性测试工具 | 没有 IDIS 测试套件就无法验证 | 先自建 host 场景，尽早获取官方套件 |
| 三种 medium 的硬件 | 三个模块、三套栈、六份工装参数 | 共用 `nd_ip_port_t`，按 target 隔离；先 Ethernet，再 G3，再 GPRS |
| 105 和网络硬件缺失 | 当前只有 104 单相 board、UART、EEPROM、SPI flash；没有 Ethernet/G3/GPRS 和三相前端 | `target_matrix.md` 列了每个 target 的缺口；105 新 board 和三种网络模块是前置条件 |
| M-Bus 物理层 | wired 和 wireless 两套链路、两套认证和键管理 | 共用 IC 72 和 `nd_mbus_link_t`；wired 和 wireless 都做，并行推进；键模式 5/7 必须测；需要 EN 13757-2/3/4/7 标准 |
| M-Bus 脚本内容 | `0-b:10.0.110.255` 内容未打印，MDI/镜像动作也待确认 | 供应商确认前挂起这些脚本，不猜参数 |

## 9. 验证矩阵

| 层 | 命令 | 通过标准 |
|---|---|---|
| OBIS 覆盖 | `python3 tools/build_obis_inventory.py` | 362 个 OBIS，集合校验退出 0 |
| OBIS 成员 | `python3 tools/build_obis_members.py` | 1979 行，0 个 unmapped |
| A-XDR | `ctest -R axdr` | 全类型 roundtrip |
| COSEM | `ctest -R cosem` | port 分派、访问权限、脚本 |
| DLMS | `ctest -R dlms` | AARQ、GET、SET、ACTION、HDLC |
| 安全 | `ctest -R security` | 向量、重放、密钥轮换 |
| Profile | `ctest -R profile` | 回绕、selective、掉电 |
| IDIS | `ctest -R idis` | 类处理器、告警、PUSH、功能控制 |
| IP 共用 | `ctest -R wrapper` | wrapper、TCP/UDP、超时 |
| Ethernet | `ctest -R net_ethernet` | MAC、DHCP、连接模式 |
| G3 | `ctest -R net_g3` | IC 90/91/92、6LoWPAN |
| GPRS | `ctest -R net_gprs` | PPP、APN、唤醒、GSM |
| M-Bus | `ctest -R mbus` | wired、wireless、VIF、键模式 5/7 |
| 端到端 | `ctest -R end_to_end` | 六个 target 从 104/105 到三种 medium，加 M-Bus |
| 层规则 | `./tools/check-layers.sh` | 退出 0 |
| 组件规则 | `python3 tools/check_components.py` | 退出 0 |
| ARM | `./tools/check-arm.sh` | 六个 target 退出 0 |

## 10. 工作量和顺序

单人估算，不含硬件和一致性测试排队。

| 阶段 | 时间 |
|---|---|
| 0 文档和数据底座 | 2 到 3 天 |
| 1 A-XDR | 3 到 5 天 |
| 2A domain 状态和契约 | 1 到 2 周 |
| 2 COSEM 基础类 | 2 到 3 周 |
| 3 APDU 和关联 | 2 到 3 周 |
| 4 安全 | 3 到 4 周 |
| 5 Profile | 3 到 4 周 |
| 6 IDIS 用例 | 4 到 6 周 |
| 7 IP 传输，三种 medium | 4 到 8 周，加硬件 |
| 8 六产品一致性 | 6 到 10 周 |
| 9 M-Bus 扩展 M | 8 到 12 周，wired 和 wireless 都做 |
| 合计 | 约 10 到 16 个月 |

MVP 是阶段 0 到 3（含 2A domain），加上阶段 6a 的计量映射，约 7 到 11 周。这个版本只能本地光口、少量对象、不能认证，但能证明架构和工具链。

104/105 和三种 medium 是并行支线。阶段 6a 之后，Ethernet、G3、GPRS 可以由三个人并行推进，但共用 `nd_ip_port_t` 和 `nd_cosem_port_t` 必须先冻结。

## 11. 下一步

1. 给出 M-Bus wired 和 wireless 的模块型号、接口和认证要求，并补齐 EN 13757-2/3/4/7 标准。两者都做已经确认。
2. 确认是否已有 IDIS 一致性测试套件和 Hexing 的 CTI 模板。
3. 把 `1-0:31.4.0.255`、`1-0:51.4.0.255`、`1-0:71.4.0.255` 的 IC 21/5 冲突发给 Hexing/IDIS 确认。
4. 确认 MDI reset 脚本 1、镜像激活脚本 1、费率脚本表 `*` 占位和 M-Bus profile 控制脚本的真实动作。
5. 阶段 0 和阶段 1 暂缓。当前只做需求分析和计划打磨，等范围确认后再开工。
6. 阶段 2 开始前，把 `nd_cosem_port_t` 的签名和 `obis_members.csv` 的 domain 映射定稿。
7. 阶段 2A 开始前，把 `energy_set`、`demand_history`、`activity_calendar`、`capture` 的纯函数和 host 测试补齐。
8. host runner 的 `--backup-files DIR` 先接 EEPROM，再接 SPI flash；重启测试覆盖电能、需量、告警和 profile。

## 附录 A. 生成物

- `docs/idis/README.md`
- `docs/idis/object_model.csv`
- `docs/idis/object_model_by_class.md`
- `docs/idis/ip_profile_basic_objects.csv`
- `docs/idis/ip_profile_basic_objects.md`
- `docs/idis/ip_profile_comm_objects.csv`
- `docs/idis/all_obis_raw.csv`
- `docs/idis/all_obis.csv`
- `docs/idis/obis_inventory.md`
- `docs/idis/obis_patterns.csv`
- `docs/idis/obis_coverage.md`
- `docs/idis/obis_members.csv`
- `docs/idis/obis_members.md`
- `docs/idis/obis_by_domain.md`
- `docs/idis/obis_logic_chains.md`
- `docs/idis/obis_logic_chains.csv`
- `docs/idis/obis_logic_chains_objects.md`
- `docs/idis/domain_extension_points.md`
- `docs/idis/domain-preparation.md`
- `docs/idis/domain-state-models.md`
- `docs/idis/domain_coverage.csv`
- `docs/idis/domain_coverage.md`
- `docs/idis/domain_member_coverage.csv`
- `docs/idis/domain_member_coverage.md`
- `docs/idis/domain_logic_chains.md`
- `docs/idis/obis_domain_embedding.csv`
- `docs/idis/obis_domain_embedding.md`
- `docs/idis/chain_templates.csv`
- `docs/idis/chain_templates.md`
- `docs/idis/axdr-contract.md`
- `docs/idis/security-profile.md`
- `docs/idis/preparation-tracker.md`
- `docs/idis/monorepo-isolation.md`
- `docs/idis/architecture-baseline.md`
- `docs/idis/decisions.md`
- `docs/idis/interface-freeze.md`
- `docs/idis/resource-budget.md`
- `docs/idis/state-ownership.md`
- `docs/idis/design-readiness.md`
- `docs/idis/profile-store-design.md`
- `docs/idis/demand-snapshot-design.md`
- `docs/idis/dlms-assoc-design.md`
- `docs/idis/alarm-state-design.md`
- `docs/idis/measurement-design.md`
- `docs/idis/script_tables.csv`
- `docs/idis/script_tables.md`
- `docs/idis/script_target_check.md`
- `docs/idis/bluebook_class_check.md`
- `docs/idis/object_member_gaps.md`
- `docs/idis/profile_capture_objects.md`
- `docs/idis/target_matrix.md`
- `docs/idis/mbus_standards_checklist.md`
- `docs/idis/event_codes.csv`
- `docs/idis/alarm_bits.csv`
- `docs/idis/edition-deltas.md`
- `tools/parse_idis_om.py`
- `tools/extract_idis_obis.py`
- `tools/build_obis_inventory.py`
- `tools/build_obis_members.py`
- `tools/build_obis_logic_chains.py`
- `tools/build_script_tables.py`
- `tools/gen_idis_alarm_map.py`
- `tools/check-idis-prep.sh`
- `tools/validate_scripts.py`
- `tools/validate_bluebook.py`
- `tools/validate_objects.py`
- `tools/extract_event_data.py`

## 附录 B. 关键文档章节

| 内容 | 位置 |
|---|---|
| 对象表头和图例 | 对象模型第 5 到 7 页 |
| 主对象表 | 对象模型第 8 到 43 页 |
| 事件日志表 | 对象模型第 44 到 53 页 |
| 扩展表 | 对象模型第 54 到 60 页 |
| BASIC 对象表 | IP profile 表 7，第 64 到 70 页 |
| PUSH 对象表 | IP profile 表 8 到 9，第 70 页 |
| 通信对象表 | IP profile 表 10 到 11，第 71 页 |
| 关联 | IP profile 8.2.2，第 104 到 106 页 |
| 安全 | IP profile 第 9 节，第 117 到 126 页 |
| 事件码 | IP profile 第 10 节，第 127 到 139 页 |
| 属性限制 | IP profile 第 11 节，第 140 页 |
| Push setup v1 | IP profile 12.1.1，第 143 到 149 页 |
| COSEM 基础类 | Blue Book 4.3 |
| 访问控制和安全 | Blue Book 4.4 |
| 时间和事件 | Blue Book 4.5 |
| 通信配置 | Blue Book 4.7、4.9、4.13 |
| M-Bus | Blue Book 4.8 |
| OBIS | Blue Book 6、7 |
| A-XDR 和数据类型 | Green Book 9.1.4.5 |
| 关联和服务 | Green Book 4.5、9.1.3、9.1.4、9.1.7 |
| 安全算法 | Green Book 9.2 |
| IP 传输 | Green Book 7.3、7.4 |
| HDLC | Green Book 8 |
| 通信 profile | Green Book 10 |
| AARQ 样例 | Green Book 11、12 |
