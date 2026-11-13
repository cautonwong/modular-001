# IDIS P3 准备跟踪表

状态：2026-11-13。只列准备工作，不列功能实现。

## 1. 待确认问题

| ID | 问题 | 负责角色 | 需要的证据 | 关闭条件 | 状态 |
|---|---|---|---|---|---|
| Q1 | ESAM 容量和命令集 | 安全/硬件 | ESAM 数据手册、命令响应样例 | 主密钥、全局密钥、认证密钥、ECDSA 都有位置和命令 | open |
| Q2 | Cortex-M0 上 AES-GCM/SHA-256/ECDSA 时间和 RAM | 固件 | 目标板 benchmark，记录周期和栈峰值 | 满足关联和报文时延预算 | open |
| Q3 | HLS GMAC/SHA-256/ECDSA 的密钥派生和 challenge 流程 | 协议/安全 | Green Book 9.2.7.4 逐条对照和测试向量 | pass 3/4 状态机、密钥、错误码确定 | open |
| Q4 | 13/240/960/1152 的 slot size 和容量 | 存储 | 每个 profile 的记录长度、擦除块、写入时间 | 容量、版本迁移、掉电恢复方案确定 | partial；22 个 profile 的容量和 128 B slot 已进表，擦除/寿命未测 |
| Q5 | 105 三相硬件和校准 | 硬件 | 板卡、采样前端、校准工装 | 105 目标可编译、可测 | blocked |
| Q6 | Ethernet/G3/GPRS/M-Bus 模块和栈 | 硬件/平台 | 模块型号、驱动、协议栈许可 | 六个 target 的链路层选定 | blocked |
| Q7 | Activity Calendar/Script 完整状态模型 | domain | 状态表、动作表、持久化布局 | 状态机和接口冻结 | partial；IC9 表和调度执行已实现，脚本表 SET 写入 RAM 覆盖并持久化到参数区 |
| Q8 | C1 熔丝监督 IC21/IC5 冲突 | 产品/标准 | Hexing/IDIS 书面确认 | OBIS 和类归属唯一 | blocked |
| Q9 | MDI/image/M-Bus profile 脚本动作缺失 | 协议 | IDIS 脚本表补全或书面说明 | 脚本动作可执行、可测 | partial；10 张表已编码 45 条动作和 12 个空动作占位，CSV 的 67 条未全部落地；image 参数和 M-Bus profile control 表仍缺原文 |

## 2. 契约冻结

| 项 | 负责角色 | 关闭条件 | 状态 |
|---|---|---|---|
| `nd_cosem_port.h` | 架构 | `ctx` 容器、错误码、selector 语义确定 | in progress |
| `nd_axdr.h` | 协议 | 标签、长度、日期时间、错误码补齐 | in progress |
| `nd_clock_port.h` | 架构 | 时区/DST 归属确定 | open |
| `nd_measurement_port.h` | 架构 | 105 相量、无功/视在、校准确定 | open |
| `nd_profile_store.h` | 存储 | slot、容量、迁移、擦除确定 | open |
| `nd_dlms_security.h` | 安全 | 密钥所有权、GCM 接口、FC 持久化确定 | open |
| `domain/freeze/capture.h` | domain | capture 类型覆盖、profile 顺序确定 | in progress |
| `domain/tariff/activity_calendar.h` | domain | 激活原子性、容量确定 | in progress |
| `domain/metering/energy_set.h` | domain | 四象限和 apparent 确认 | in progress |
| `nd_ip_port.h` | 平台 | endpoint、连接生命周期确定 | open |
| `nd_mbus.h` | 平台 | wired/wireless 帧、超时、缓冲确定 | open |

## 3. 可行性切片

| 切片 | 目的 | 退出条件 | 状态 |
|---|---|---|---|
| A-XDR 标签层 | 证明属性编码可逆 | 第 6 节向量全部通过 | not started |
| 关联 HLS 状态机 | 证明 GMAC/SHA-256/ECDSA 流程可落地 | 测试向量和错误路径通过 | not started |
| Profile 掉电恢复 | 证明双 metadata、sequence 和 CRC 可恢复 | done；`test_profile_store`、`test_profile_wear`、`acceptance_power_loss` 通过 | done |
| 105 采样适配 | 证明三相数据形状 | 105 目标读到三相值 | blocked |
| 网络/M-Bus 链路 | 证明 port 抽象够用 | fake 链路 + 真链路各跑通一次 | not started |

## 4. 工程准备

| 项 | 关闭条件 | 状态 |
|---|---|---|
| CI 接入 `tools/check-idis-prep.sh` | 每次提交跑测试、manifest、层规则，并构建 host 和 104 固件 | partial；本地脚本已同时构建两套产物，尚未接 CI |
| 目标板编译 | 104 目标可编译、可链接、可烧录 | partial；104 可构建和链接，未烧录；105 缺硬件 |
| 内存测量 | `.bss/.data/stack/heap` 有基线 | done；裸机 bss 32761 B、data 40 B、stack 8192 B，合计 40993 B；FreeRTOS 53541 B |
| Host 备份文件 | `--backup-files` 跑通 EEPROM/flash 重启 | done |
| IDIS host runner | `idis_host_runner --backup-files` 跑通 profile/event | done |
| Target 映射 | IC3 电能、IC5 需量、IC4 最大需量、IC6 寄存器激活、IC40 push、IC70 拉闸、IC72/74 M-Bus、IC122 功能控制、IC20 日历、IC11 特殊日 | done，单元测试覆盖；104 单相裸机和 FreeRTOS 副本，105/六产品未建 |
| Domain 逻辑 | 电能、需量、平均、事件映射、状态、日历、拉闸、时钟、PQ（含失压） | done，含事件/电能/需量/最大需量/时钟/PQ/日历/拉闸/继电器持久化 |
| 继电器和计费默认 | 主继电器反馈、拉闸事件、billing 默认调度、EC-2 计数、无效时钟默认 tariff、默认 tariff 日历、26..29 事件接口 | done；反馈 2 s 校验，billing 每月 1 日 00:00 执行脚本 1，时钟无效执行 tariff 脚本 1，默认日历每天 00:00 选脚本 1 |
| IDIS 纵向切片 | 多 profile + domain capture snapshot + 自动 event log + Green Book selective access + null-data/status/delta 压缩 | done，host runner 验证 |
| 22 profile 配置表 | 22 个 profile 的 OBIS、捕获对象、容量、周期、flash 区域 | done，`nd_idis_profile_table.c`，单元测试覆盖全部捕获 |
| 事件日志分流 | Standard/Fraud/Disconnector/M-Bus/PQ/Communication/Power failure 各写各的 profile | done，`nd_idis_event_bind_category_log` |
| Script/Scheduler | IC9 属性 1/2 + execute + SET + 持久化，Activity Calendar 到脚本执行 | partial；代码 45 条动作加 12 个空占位，CSV 的 67 条未全部落地 |
| 参数对象 | Clock time shift limit、PQ sag/swell/cut 阈值和独立时间阈值可读写 | done，频率/不平衡阈值仍走 target 配置（无标准对象） |
| M-Bus 对象 | IC72 四通道 client、4×8 值寄存器、IC74 两端口、M-Bus 继电器和状态/密钥状态机 | done，值来自 link port，M-Bus profile 捕获非 null；无 EN 13757 帧 |
| Push 对象 | IC40 属性 1–10、push/reset 方法、对象列表、目的地、重试状态机 | 对象 done；传输层、DataNotification 和触发点未接 |
| 代码规范 | OBIS 只在 mapper_idis，组件无类处理器 | partial |
| 许可和标准 | EN 13757-2/3/4/7、60870-5-1/2 可用 | blocked |
| 一致性测试 | IDIS 测试套件或等价脚本 | blocked |

## 5. 准备完成的判定

1. Q1 到 Q9 有结论或书面阻塞说明。
2. 前五个头文件 frozen，ABI 记录在 `resource-budget.md`。
3. 可行性切片有通过/失败证据，不是口头判断。
4. 104 目标能编译，CI 能跑。
5. 105、网络、M-Bus 的硬件和标准缺口有明确采购/获取计划。

不满足以上条件，不进入阶段 4 到 9。
