# IDIS P3 准备工作定义和状态

状态：2026-11-13。

## 0. 准备工作的目的

准备工作的目的不是提前实现功能。它的目的是把实施阶段的不确定性降到可接受，让后续工作可并行、可估时、可验收。

准备工作只做四类事：

1. **决策**。边界、所有权、协议、持久化、并发、错误模型。
2. **契约**。头文件、数据结构、端口、持久化格式、构建入口。
3. **可行性验证**。只做回答问题所需的最小 spike，不写完整功能。
4. **验证和前置条件**。测试底座、CI、内存预算、硬件、标准、供应商确认。

判断一项工作是不是准备工作，只问一句：它是在减少实施风险，还是已经在交付产品行为？

- 架构基线、接口头、状态所有权、golden 向量、fake port、内存预算：准备工作。
- 完整 HLS/GCM、完整 Alarm Descriptor/Monitor/Push、全部 30 个类、全部 profile 容量：实施工作。

准备工作完成的标准不是“代码写得多”，而是以下四项都能回答：

1. 每个模块的边界和所有者已经定稿。
2. 每个跨模块接口和持久化格式已经冻结。
3. 每个高风险点已有最小 spike 或明确的验证计划。
4. 硬件、标准、供应商阻塞项有 owner 和结论。

## 1. 准备和实施的边界

| 准备工作 | 实施工作 |
|---|---|
| `nd_cosem_port_t` 形状 | 38 个 class_id 的完整属性/方法 |
| crypto port 和密钥所有权 | HLS GMAC/SHA-256/ECDSA、AES-GCM 实现 |
| profile record 格式和恢复策略 | 13/240/960/1152 容量的完整 profile |
| measurement 数据形状和换算表 | 105 三相真实 adapter 和校准 |
| alarm 规则表和寄存器状态 | Alarm Descriptor、Monitor、Push |
| DLMS AARQ/AARE golden 向量 | 完整关联、安全、HDLC/wrapper |
| 状态所有权和 RAM 预算 | 全部 target 的最终内存布局 |
| fake board/IP/M-Bus | 真实 lwIP/G3/PPP/M-Bus 栈 |

当前 worktree 中的 profile store、demand snapshot、alarm state、measurement register 已进入 104 固件并有 host 测试。AARQ/AARE 仍是 **spike**，只验证接口和数据形状。

## 2. 已完成的准备

| 项 | 产物 | 验证 |
|---|---|---|
| 需求追踪 | `obis_members.csv`、`obis_logic_chains.csv` | 362 OBIS、1979 行、0 空链路 |
| 逻辑链 | `obis_logic_chains.md`、`obis_logic_chains_objects.md` | 362 对象索引 |
| Domain 扩展点 | `domain_extension_points.md` | 25 个 domain 标签全覆盖 |
| Domain 缺口 | `domain-preparation.md` | 1979 行按 domain 量化，指出非 domain 标签 |
| 成员级覆盖 | `domain_member_coverage.csv` | 1121 条 domain、475 条 M-Bus、383 条 target/protocol |
| 跨 domain 链 | `domain_logic_chains.md` | 电能、需量、Billing、LP、PQ、事件、日历、拉闸、时钟、M-Bus、安全、升级 |
| 逐对象嵌入 | `obis_domain_embedding.csv` | 362 对象，数据结构、domain 组件、代码锚点、缺口 |
| 链路模板 | `chain_templates.csv` | 74 模板覆盖 1979 成员 |
| Domain 状态 | `domain-state-models.md` | Calendar、需量、拉闸、时钟、事件日志 |
| Domain 契约头 | `measurement.h`、`event_record.h`、`clock_value.h`、`disconnect.h`、`energy_set.h`、`demand_history.h`、`activity_calendar.h`、`capture.h` | host 编译和契约测试 |
| A-XDR 契约 | `axdr-contract.md` | 类型标签、长度、8 组最小向量 |
| 准备跟踪 | `preparation-tracker.md` | Q1 到 Q9、契约、spike、工程项 |
| 架构基线 | `architecture-baseline.md` | 组件、运行模型、状态所有权、持久化 |
| 决策记录 | `decisions.md` | D1 到 D16 已记录，Q1 到 Q9 待关闭 |
| 接口冻结 | `interface-freeze.md` | 11 个头文件的状态和冻结顺序 |
| 资源预算 | `resource-budget.md` | 结构体大小、RAM/flash、持久化顺序 |
| 状态所有权 | `state-ownership.md` | domain/target/persistence 表 |
| 接口骨架 | A-XDR、COSEM port、DLMS server/assoc/apdu/security、IP、M-Bus、clock、measurement、profile | host 编译 |
| Walking skeleton | `test_idis_port_skeleton.c` | GET -> port -> Clock 类 -> A-XDR |
| Profile record spike | `nd_profile_store.c`、`profile-store-design.md` | append/read/回绕/reset/CRC/主备 metadata |
| Demand API spike | `nd_demand_snapshot`、`nd_demand_reset`、`nd_demand_next_period` | 快照/reset/next period |
| DLMS APDU spike | `nd_dlms_assoc.c`、`nd_dlms_apdu.c` | 关联状态机、AARQ/AARE 标准向量、重放 |
| Alarm spike | `nd_alarm_state.c`、`nd_idis_event_map.c` | 52 位/57 事件码、filter、clear |
| Measurement spike | `nd_ic_register.c` | 104/105 相电压/电流、功率、PF、频率 |
| 验证底座 | `tools/check-idis-prep.sh` | 94/94 测试（含掉电重启和 billing 默认 acceptance），30 manifest，层规则，domain 契约检查，host、104 裸机固件和 FreeRTOS target 同时构建 |
| 产品线隔离 | `monorepo-isolation.md` | 组件边界、semver、BOM、发布门禁、D16 |
| Host 备份 | `infra/memory/file_store.c`、`targets/host/host_main.c` | `--backup-files DIR` 持久化 EEPROM/flash，重启读回 |
| Domain 逻辑 | `energy_set.c`、`demand_history.c`、`measurement_average.c`、`event_log.c`、`event_desc.c`、`profile_status.c`、`activity_calendar.c`、`disconnect.c`、`clock.c`、`pq.c` | 电能/需量/平均/事件映射/状态/日历/拉闸/时钟/PQ |
| IDIS 纵向切片 | `nd_idis_profile.c`、`nd_idis_profiles.c`、`nd_ic_profile_generic.c`、`nd_ic_data.c`、`nd_idis_event.c`、`nd_idis_capture.c` | 多 profile、Green Book selective access、null-data/status/delta、domain snapshot capture、event -> alarm/log |
| Target 映射 | `nd_ic_register.c`、`nd_ic_demand.c`、`nd_ic_extended_register.c`、`nd_ic_disconnect.c`、`nd_ic_calendar.c`、`nd_ic_clock.c`、`nd_idis_pq.c` | IC3/IC4/IC5/IC8/IC11/IC20/IC70、平均量、PQ 事件 |
| IDIS host | `targets/host/idis_host_main.c` | `--backup-files` 持久化 22 个 profile、事件日志/状态、电能、需量/最大需量、时钟、PQ、日历、拉闸，重启读回 |

## 3. 仍需完成的准备

### 3.1 决策

1. **安全边界**。确认 IDIS 安全策略、安全套件、密钥所有权（ESAM/EEPROM）、帧计数器持久化、HLS 机制。产出 ADR，不写 HLS 实现。
2. **持久化**。确认 EEPROM/SPI 分区、profile record 版本、掉电恢复、双备份策略。产出格式和预算。
3. **并发/ISR**。确认秒任务、协议任务、M-Bus 任务、ISR 之间共享的状态和临界区。
4. **105 三相**。确认计量前端、采样率、相电压/电流/功率数据形状。
5. **网络/M-Bus**。确认 lwIP/G3/PPP/M-Bus 栈选型、RAM 预算和 fake port 形状。
6. **Activity Calendar/Script**。类型已落地，确认 passive/active 激活原子性和脚本表执行语义。

### 3.2 契约冻结

1. 评审并冻结 `nd_cosem_port.h`、`nd_dlms_server.h`、`nd_dlms_assoc.h`、`nd_dlms_apdu.h`、`nd_dlms_security.h`。
2. 评审并冻结 `nd_ip_port.h`、`nd_mbus.h`、`nd_clock_port.h`、`nd_measurement_port.h`、`nd_profile_store.h`。
3. 确认 `nd_axdr` 的 tag 编码，替换当前 skeleton 原始字节。
4. 确认 domain 语义契约：`measurement`、`event_record`、`energy_set`、`demand_history`、`activity_calendar`、`clock_value`、`disconnect`。
5. 确认 `domain/freeze/capture.h` 的 capture 类型覆盖和 profile 顺序。
6. 确认 `nd_cosem_result_t` 错误码到 DLMS 错误码的映射。

### 3.3 可行性 spike

1. **Crypto 性能**。在 Cortex-M0 上测 AES-GCM、SHA-256、ECDSA 的时间、RAM、flash。只验证 nx_crypto/ESAM 能否满足 PDU 和关联需求，不写完整 HLS。
2. **Profile 容量**。用 13/240/960/1152 条做 flash 预算和读写时间测试。
3. **Measurement 105**。用 fake 三相数据验证 phase/quantity 形状；硬件到位后测真实采样。
4. **Network/M-Bus**。用 fake port 验证 `nd_ip_port_t`/`nd_mbus_link_t` 的调用形状和 RAM 预算。
5. **内存预算**。每个 target 的 RAM/flash 表，含 stack、profile、网络栈、M-Bus。

### 3.4 验证和前置

1. `tools/check-idis-prep.sh` 接入 CI。
2. ARM Cortex-M0 编译覆盖新代码。
3. fake board、fake IP、fake M-Bus 的 host harness。
4. 硬件、EN 13757 标准、IDIS 一致性套件的 owner 和截止时间。

## 4. 实施 backlog

以下不属于准备工作，等准备门槛通过后再做：

1. HLS GMAC/SHA-256/ECDSA、AES-GCM、key transfer、密钥派生。
2. Alarm Descriptor、Alarm Monitor、Push、Data Notification。
3. 全部 IC 类和全部 OBIS 属性/方法。
4. 13/240/960/1152 容量的完整 profile。
5. 105 三相真实 adapter 和校准。
6. lwIP/G3/PPP/M-Bus 真实栈。
7. Display、NTP、Image Transfer、证书。

## 5. 阻塞项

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

## 6. 开工门槛

1. 3.1 的决策有书面结论。
2. 3.2 的接口头评审通过。
3. 3.3 的 spike 有结果和预算。
4. 3.4 的检查脚本在 CI 中稳定。
5. 阻塞项有 owner 和日期。

满足后进入阶段 1 和阶段 2。阶段 4 以后还要等安全边界和硬件结论。
