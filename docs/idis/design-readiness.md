# IDIS P3 设计准备清单

状态：2026-11-11。目标是在批量实现前，把架构和风险切片验证到可开工。

## 1. 已完成

| 项 | 产物 | 验证 |
|---|---|---|
| 需求追踪 | `obis_members.csv`、`obis_logic_chains.csv` | 362 OBIS、1979 行、0 空链路 |
| 逻辑链 | `obis_logic_chains.md`、`obis_logic_chains_objects.md` | 362 对象索引 |
| Domain 扩展点 | `domain_extension_points.md` | 25 个 domain 标签全覆盖 |
| 架构基线 | `architecture-baseline.md` | 组件、运行模型、状态所有权、持久化 |
| 状态所有权 | `state-ownership.md` | domain/target/persistence 表 |
| 接口骨架 | `nd_axdr.h`、`nd_cosem_port.h`、`nd_dlms_server.h`、`nd_dlms_security.h`、`nd_ip_port.h`、`nd_mbus.h`、`nd_measurement_port.h`、`nd_clock_port.h`、`nd_profile_store.h` | host 编译 |
| Walking skeleton | `test_idis_port_skeleton.c` | GET -> port -> clock 类 -> A-XDR，3 个测试通过 |
| Profile store 原型 | `nd_profile_store.c`、`profile-store-design.md` | append/read/reopen/回绕/reset/CRC，4 个测试通过 |
| Demand snapshot 加法 API | `nd_demand_snapshot`、`nd_demand_reset`、`nd_demand_next_period` | 快照/reset/next period，1 个测试通过 |
| DLMS association/security 原型 | `nd_dlms_assoc.c`、`nd_dlms_security.c`、`nd_dlms_apdu.c`、`dlms-assoc-design.md` | 状态机、AARQ/AARE 标准向量、SAP、重放，14 个测试通过 |
| Alarm state 原型 | `nd_alarm_state.c`、`nd_idis_event_map.c`、`alarm-state-design.md` | 52 位/57 事件码、filter、clear，4 个测试通过 |
| Measurement 设计 | `measurement-design.md` | 数据形状、legacy 换算、104/105 OBIS 映射 |
| Measurement 原型 | `nd_ic_register.c`、`nd_axdr` u32 | 104 电压、105 相电压/电流、功率、PF、频率，3 个测试通过 |

## 2. 待完成

### P0

1. **DLMS association/security 原型（状态机 v0.1 已完成）**  
   产出：状态机、HLS 验证点、SAP、帧计数器、AARQ/AARE 编解码已完成；GCM 待做。  
   退出：标准向量通过，重放被拒，错误码正确。

2. **Profile store 原型（已完成 v0.1）**  
   产出：record 编码、append、reset、CRC、回绕。  
   退出：13/240/960/1152 容量待逐 profile 扩展；掉电恢复和双备份待补。

3. **Measurement + demand 原型（demand 部分已完成 v0.1）**  
   产出：demand snapshot/reset/next_period 已加；单相/三相 measurement port、max/last demand 待做。  
   退出：104/105 fake 数据下 IC3/4/5 属性正确。

4. **事件/告警/Push 原型（alarm state 已完成 v0.1）**  
   产出：event code map、Alarm Register/Descriptor/Monitor、Data Notification。  
   退出：告警链和 Push 报文在 host 上跑通。

### P1

1. Activity Calendar/Special Days/Register Activation 详细设计。
2. Script engine/scheduler 详细设计。
3. Network/M-Bus/IP port 适配和 fake 栈。
4. 105 三相 board 和 measurement 数据形状。
5. EEPROM/SPI 分区和版本迁移。

### P2

1. Display/Consumer Message。
2. NTP。
3. Image Transfer。
4. 证书和完整安全套件。

## 3. 每个切片的详细设计模板

1. 数据结构和状态机。
2. 输入/输出和错误码。
3. 持久化布局和版本。
4. 并发和 ISR 边界。
5. 内存预算。
6. 测试向量和退出标准。
7. 原型结果和未决问题。

## 4. 阻塞项

| 项 | 影响 | 解除方式 |
|---|---|---|
| C1 熔丝监视 IC21/IC5 冲突 | 3 个 OBIS、45 行 | Hexing/IDIS 确认 |
| MDI reset 脚本动作缺失 | 1 个脚本 | 供应商确认 |
| Image activation 脚本动作缺失 | 1 个脚本 | 供应商确认 |
| M-Bus profile control 脚本缺失 | 1 个脚本 | 供应商确认 |
| 105 三相 board 缺失 | 105 target | 硬件和校准 |
| Ethernet/G3/GPRS 模块缺失 | 三个 medium | 硬件选型 |
| M-Bus 收发器/射频缺失 | 扩展 M | 硬件选型 |
| EN 13757-2/3/4/7 缺失 | M-Bus 实现 | 标准采购 |
| IDIS 一致性测试套件缺失 | 验收 | 供应商/IDIS |

## 5. 开工顺序

1. 架构基线评审通过。
2. 接口头评审通过。
3. Walking skeleton 在 CI 中稳定。
4. 四个 P0 切片原型完成。
5. 状态所有权和持久化预算签字。
6. 进入阶段 2 类实现。
