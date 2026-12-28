# 限界上下文图与共有层拆解（Context Map）

状态：2026-12-28，基线 `a13f39d3`。本文一页给出真实限界上下文、领域与组合根的映射，
并现场清点 `domains/common/` 全部实际文件、给出 `profiles -> domains` 回迁判据与
`ND_KIND_OP` 正式定调。条款约束见
[docs/ARCHITECTURE-SPEC-v1.1.md](../ARCHITECTURE-SPEC-v1.1.md)。

## 1. 一页上下文图

```mermaid
flowchart LR
  subgraph ROOT["产品组合根 targets/<line>/<product>/"]
    SG["targets/metering/stategrid_single<br/>国网单相表 / V8500 / 裸机"]
    ID["targets/metering/idis_single<br/>IDIS 单相表 / V8500 / 裸机+FreeRTOS"]
    BMS["targets/energy_control/bms_pcs_dualcore<br/>MCXN947 双核"]
    RN["targets/energy_control/rn8615_dualcore<br/>RN8615 双核"]
    ARC["targets/edge_ai/arc_diag_node<br/>MCXN947 双核+NPU"]
    RNC["targets/edge_ai/rnc406_ref<br/>RNC406 双核"]
  end

  subgraph PROTO["协议上下文（components/protocol + profiles）"]
    SGPROF["国网协议上下文<br/>components/profiles/stategrid_single<br/>+ protocol/dl645 + protocol/dl698"]
    IDPROF["IDIS 协议上下文<br/>components/profiles/idis_pack3<br/>+ protocol/dlms"]
    MB["Modbus 协议上下文<br/>components/protocol/modbus"]
  end

  subgraph DOM["纯领域上下文（domains/）"]
    COM["common<br/>时间/日历/掉电/电源/环/端口"]
    MET["metering<br/>电能/需量/脉冲/测量"]
    PC["power_control<br/>费率 tariff / 负荷控制 load_control"]
    TEL["telemetry<br/>events / freeze / ai"]
  end

  subgraph SVC["跨聚合编排（components/services/）"]
    SERVICES["metering / mbus / push / maintenance<br/>block_transfer / time_format / ota_verify"]
  end

  subgraph PLAT["平台能力与基础设施"]
    STO["components/storage + security + ipc + ai + mod_abi"]
    INF["infra/soc/<vendor>/<soc><br/>infra/drivers/<class>/<chip><br/>infra/third_party/<vendor>"]
  end

  SG --> SGPROF
  SG --> SERVICES
  SG --> STO
  SG --> INF
  SG --> DOM
  ID --> IDPROF
  ID --> SERVICES
  ID --> STO
  ID --> INF
  ID --> DOM
  BMS --> MB
  BMS --> SERVICES
  BMS --> PLAT
  BMS --> DOM
  RN --> PLAT
  RN --> DOM
  ARC --> PLAT
  ARC --> DOM
  RNC --> PLAT

  SGPROF --> DOM
  IDPROF --> DOM
  MB --> DOM
  SERVICES --> DOM
  STO --> DOM
  INF -. "禁止 include" .-> DOM
```

依赖铁律：`targets/` 只见自己与内层；`components/`、`profiles/` 只依赖 `domains/` 与其他
`components/`；`infra/` 与 `domains/`、`components/` 完全正交。组合根负责端口绑定与实例化，
共享层不得出现 `infra/` 或 RTOS/SoC 头。

## 2. `domains/common/` 逐文件拆解清单

现场扫描命令（可复跑）：

```sh
find domains/common -type f | sort
```

`a13f39d3` 实测共 **30** 个文件，逐文件归属如下。
保留项必须是**真跨域值对象/原语/消费者端口**；迁出项给出目标目录，迁出前须经评审并在
上下文图同步更新，不得为了“领域占比”搬代码。

| 文件 | 归属 | 理由 / 目标目录 |
| --- | --- | --- |
| `domains/common/brownout_delta.c` | 保留 | 掉电增量记录与脉冲计数跨电源/计量共享值对象（`domain.common` 不反向依赖 `domain.metering`） |
| `domains/common/brownout_delta.h` | 保留 | 同上，定长不透明存储契约 |
| `domains/common/calendar.c` | 保留 | Gregorian/BCD/日期时间跨计量、费率、遥测共享原语 |
| `domains/common/calendar.h` | 保留 | 时间值对象定义（`nd_datetime_t`） |
| `domains/common/clock.c` | 保留 | 时钟/夏令时/对时策略跨域值规则 |
| `domains/common/clock.h` | 保留 | 时钟配置与调整值对象 |
| `domains/common/clock_timebase.c` | 保留 | LSE/LPTIM 单调时基，跨电源/遥测共享原语 |
| `domains/common/clock_timebase.h` | 保留 | 同上，不透明存储接口 |
| `domains/common/clock_value.h` | 保留 | 时钟值对象（时间+星期+偏差+状态）供时钟与 profile 共用 |
| `domains/common/parameter_store.h` | 保留 | 消费者定义持久化端口（按 id 读写） |
| `domains/common/power_fsm.c` | 保留 | 四态电源 FSM 与 `active_mask` 休眠投票跨域原语 |
| `domains/common/power_fsm.h` | 保留 | 同上 |
| `domains/common/profile_status.c` | **计划迁出** | IDIS P3-IP-PROF Table 20 状态位非通用原语 → `components/profiles/idis_pack3/cosem/` |
| `domains/common/profile_status.h` | **计划迁出** | 同上 |
| `domains/common/rtc_event.c` | 保留 | 零 OS 三级优先级 RTC 事件分发跨目标共享 |
| `domains/common/rtc_event.h` | 保留 | 同上 |
| `domains/common/secure_wipe.c` | 保留 | 密钥/缓冲安全擦除通用原语（volatile + barrier） |
| `domains/common/secure_wipe.h` | 保留 | 同上 |
| `domains/common/security/esam_result.c` | **计划迁出** | 协议安全结果映射，非通用值对象 → `components/security/esam/` |
| `domains/common/security/esam_result.h` | **计划迁出** | 同上 |
| `domains/common/security/security_mode.c` | **计划迁出** | 698 协议安全模式权限判定 → `components/security/` |
| `domains/common/security/security_mode.h` | **计划迁出** | 同上 |
| `domains/common/security/security_request.c` | **计划迁出** | 协议安全请求校验 → `components/security/` |
| `domains/common/security/security_request.h` | **计划迁出** | 同上 |
| `domains/common/spsc_ring.c` | 保留 | 定长静态 SPSC 环原语（ISR/主环与双核 IPC 共用） |
| `domains/common/spsc_ring.h` | 保留 | 同上 |
| `domains/common/status.h` | 保留 | 语义状态常量（与协议线码解耦） |
| `domains/common/store.c` | 保留 | 消费者定义字节范围存储端口（EEPROM/NOR/RAM/file 适配的契约） |
| `domains/common/store.h` | 保留 | 同上 |
| `domains/common/timer.h` | 保留 | 消费者定义基数 1 定时器能力端口 |

新增 `domains/common/` 文件必须评审并登记在本文表格；无归属说明的杂项文件不得合入。

## 3. `profiles -> domains` 回迁判据

1. **不变量密度高**：包含可独立陈述、可 CBMC/单测证明的业务不变量，或跨协议共享的状态机，
   应迁入 `domains/<context>/`。
2. **与线格式无关**：不依赖 OAD/DI/OBIS/APDU 编码、字节序、帧头或协议错误码映射；
   纯线格式映射、对象表与抓包响应布局留在 `components/profiles/`。
3. **无协议身份耦合**：同一套规则若同时服务 DL/T 645、DL/T 698 与 DLMS（例如校时回滚、
   结算捕获、继电器联锁），优先抽为领域聚合/用例，而不是复制三份协议适配。
4. **禁止为占比搬代码**：不得为凑“领域占比”把纯线格式或协议适配搬进 `domains/`；
   当前四棵边界台账由 `tools/checks/check_domain_target_drift.py` 约束，不启动批量迁移。

## 4. `ND_KIND_OP` / `nd_svc_*` 正式定调

实测（`a13f39d3`）：

```sh
grep -rn "ND_KIND_OP\|nd_svc_" --include='*.c' --include='*.h' .
```

结果：**代码 0 命中**。因此 `ND_KIND_OP` 与 `nd_svc_*` 仅保留为**按需启用的目标态设计**，
当前**尚未施工**，不得在架构文档、验收或汇报中宣称为已实现机制。

- 现有跨聚合编排实际位于 `components/services/`（如 `metering/demand_registry`、
  `time_format`、`block_transfer`、`push`、`maintenance`、`mbus`、`ota_verify`）与各
  target 的组合根 `wiring_*.c` / `app_core.c`。
- 未来只有在出现真实且可复用的跨协议编排用例（645/698/DLMS 共享）时，才按需启用
  `op_id` + `switch` 静态分发，并补齐门禁与文档证据；启用前保持本定调。
- `ARCHITECTURE.md`、`ENDSTATE.md` 与本文口径一致，文档漂移按缺陷处理。
