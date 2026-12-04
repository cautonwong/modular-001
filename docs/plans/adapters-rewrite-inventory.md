# application/adapters 重写盘点（Phase 0a）

日期：2026-11-30。
状态：盘点完成，行为未改。
基线：ca0870bc。
范围：整个 `application/adapters`（`dl698` 和 `dl645`），不是单个类的改动。

本文只记录现状和迁移映射，不做设计决策。结束状态、阶段顺序和门禁以重写 program 为准。
通用端口写法见 `docs/design/consumer-port.md`；该文件在 main 的 ccc8cb3c 增加了
“协议端口不表达 UART/PLC/IR 传输动作”的约束，本分支 merge main 后生效。

## 1. 规模

| 目录 | .c | .c 行 | .h | .h 行 |
| --- | --- | --- | --- | --- |
| `application/adapters/dl698` | 32 | 8,186 | 25 | 1,391 |
| `application/adapters/dl645` | 6 | 907 | 12 | 442 |
| 合计 | 38 | 9,093 | 37 | 1,833 |

实现侧（不在本 program 的改写范围，但要跟着端口收缩）：

| 文件/目录 | 行数 | 内容 |
| --- | --- | --- |
| `targets/metering/stategrid_single/mapper_698` | 12,852（26 个 .c） | OIA1 分派、11 个 GET 类、6 个 SET 类、6 个 ACTION 类、记录选择器、factory 配置 |
| `targets/metering/stategrid_single/mapper_645` | 9,131 | 17 个命令 handler、`CommTab`、格式检查表 |
| `targets/metering/stategrid_single/app/fr_698_env_adapter.c` | 116 | 698 env 访问器 |
| `targets/metering/stategrid_single/app/fr_645_env_adapter.c` | 162 | 645 env 访问器 |
| `targets/metering/stategrid_single/app/adapters/fr_645_report.c` | 816 | 645 主动上报，名字是 645 但住在 target |

最大的适配器文件：

| 文件 | 行数 |
| --- | --- |
| `application/adapters/dl698/fr_axdr.c` | 1,534 |
| `application/adapters/dl698/fr_report.c` | 933 |
| `application/adapters/dl698/fr_698_connect.c` | 801 |
| `application/adapters/dl645/fr_645.c` | 628 |
| `application/adapters/dl698/fr_698.h` | 474 |
| `application/adapters/dl698/fr_698_security.c` | 450 |

语料规模：stategrid 验收共 109 条，其中 698/645 相关 22 条
（`ACC-698-001`..`ACC-698-016`、`ACC-645-001`..`ACC-645-009`）。
host 单测里有 27 个直接覆盖两个适配器的文件。

## 2. 入口与调用图

### 2.1 698

```text
target: stategrid_698_poll
  -> fr_rx_698_entry                       (application/adapters/dl698/fr_698.c:10)
  -> fr_gatekeeper_698_server              (fr_698_gatekeeper.c)
     -> fr_handle_connect / disconnect     (fr_698_connect.c)
        -> fr_698_get(instance, oad, ...)  (fr_698_connect.c:198，BUG-02 所在)
     -> fr_handle_get_request              (fr_698_get.c:305)
        -> fr_get_one_object               (fr_698_get.c:63)
           -> fr_698_get = nd_get          (fr_698_comm.h:5)
     -> fr_handle_set_action_request       (fr_698_set.c)
        -> fr_698_set / fr_698_action      (fr_698_set.c:119/123/262)
  -> fr_tx_698_entry                       (fr_698_tx.c)
     target 提供 FIFO 和 send 回调（stategrid_meter_entry.c:158）
```

`fr_698_get/set/action` 是宏（`fr_698_comm.h:5-14`），固件展开为
`nd_get/nd_set/nd_action`，WIN32 单测展开为 `__nd_get/__nd_set/__nd_action`。
`nd_get` 由 `targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.c:505`
实现：`look_up_map` 遍历注册表，命中 `resource_map_698`
（`mapper_698.c:2177`），后者按 OIA1 再分派到 `GET_x/SET_x/ACTION_x`。
`res_map_698` 在 `stategrid_meter_entry.c:811` 注册。

### 2.2 645

```text
target: fr_rx_645_entry                    (application/adapters/dl645/fr_645.c:582)
  -> fr_gatekeeper_645_server              (fr_645.c:283)
     switch (ctx->ctrl) 直接调用 17 个 target handler
  -> fr_tx_645_entry
     target 提供 FIFO 和 forward 回调
```

645 没有 `nd_get` 宏路径。适配器把命令码直接分派给 target 函数，声明放在
`application/adapters/dl645/645id_table.h`、`ctl_other.h`、`fr_645_report.h`。

| ctrl | 语义 | target 实现 |
| --- | --- | --- |
| 0x01 / 0x04 | 97 升级读/写 | `mapper_645/ctl_01_.c`、`ctl_04_.c` |
| 0x03 | 安全认证 | `mapper_645/ctl_03_SafeAuthen.c:601` |
| 0x08 | 广播校时 | `mapper_645/ctl_other.c:26` |
| 0x11 | 读数据 | `mapper_645/ctl_11_read.c:95`（Comm_Read）→ CommTab |
| 0x12 | 后续帧 | 适配器内 `__fr_segment_tx_645_handle` |
| 0x13 | 读地址 | 适配器内联 |
| 0x14 | 写数据 | `mapper_645/ctl_14_write.c:699`（Comm_Write）→ CommTab |
| 0x15 | 写通信地址 | `mapper_645/ctl_other.c:187` |
| 0x16 | 冻结 | `mapper_645/ctl_16_freeze.c`（ctl_freeze） |
| 0x17 | 改波特率 | `mapper_645/ctl_17_baut.c`（chg_baut） |
| 0x1A | 电表清零 | `mapper_645/ctl_other.c:256` |
| 0x1B | 事件清零 | `mapper_645/ctl_other.c:350` |
| 0x1C | 远程控制 | `mapper_645/ctl_1c_*.c`（CommRemoteCtl_Process） |
| 0x1D | 多功能口控制 | `mapper_645/ctl_other.c:209` |
| 0x1F | 飞腾扩展 | `mapper_645/ctl_1f_other.c:19` |
| 0xFA | 升级长帧 | `targets/metering/stategrid_single/upgrade/`（upgrade_file_handle） |
| 0x60 / 0x61 | 飞腾校表读/写 | `mapper_645/ctl_60_ft.c`、`ctl_61_ft.c` |

### 2.3 target 反向调用适配器

| 698 | 位置 |
| --- | --- |
| `fr_rx_698_entry` / `fr_tx_698_entry` / `fr_gatekeeper_698_server` | `stategrid_meter_entry.c:190/193/154` |
| `fr_698_current_connect_status_get` | `metering/runstatus.c:39`、`security/fr_698_esam.c:355` |
| `fr_dl698_sec_task` / `fr_dl698_power_on` | 定义在 `mapper_698.c:2599/2660`，不是适配器 |

| 645 | 位置 |
| --- | --- |
| `fr_rx_645_entry` / `fr_gatekeeper_645_server` | `stategrid_meter_entry.c:258/260` |
| `fr_dl645_sec_task` / `fr_dl645_power_on` | 定义在 `mapper_698.c:2580/2648` |
| `report_push_data_judge` | `app/adapters/fr_645_report.c:769` |

## 3. 边界泄漏现状

### 3.1 env 访问器

| 头 | 函数数 | 实现分布 |
| --- | --- | --- |
| `application/adapters/dl698/fr_698_env.h` | 33 | 19 个 `app/fr_698_env_adapter.c`；3 个 `mapper_698.c`（`update_plc_baut_tick`、`app_handle_mac_suspend`、`fr_698_MeterWr_program_judge`）；1 个 `resource_tool.c`（`nd_size`）；10 个 `components/core/types`（`utils.c`、`rtc.c`） |
| `application/adapters/dl645/fr_645_env.h` | 21 | 全部 `app/fr_645_env_adapter.c` |

env 头把 `void *instance` 当 service locator，返回内部字段的可写指针
（例如 `nd_fr698_report_flag` 返回 `uint16_t *`）。这是 Phase 5 要删的路径。

### 3.2 适配器头里声明的外部符号

适配器头同时给 target 当接口头，声明了一批由 target/核心实现、适配器不实现的函数。

| 头 | 外部符号数 | 实现位置 |
| --- | --- | --- |
| `fr_698_comm.h` | 3 | `nd_get/nd_set/nd_action` → `resource_tool.c:505` |
| `fr_698.h` | 10 | `GET_record_sel_1/2/9` → `map_698_record/`；`check_record_table_oad__support`、`get_event_oad_class`、`read_event_report_flag_mode` → `get_3_Event.c`；`get_capture_list`、`update_connect_timeout_cnt` → `mapper_698.c`；`get_event_para_pack` → `app/events/legacy/gs_record.c:145`；`get_upreport_esam_rn_mac` → `security/fr_698_esam.c` |
| `fr_698_esam.h` | 11 | 全部 `targets/metering/stategrid_single/security/fr_698_esam.c` |
| `fr_report_frames.h` | 1 | `report_port_open` → `app/driver_entry.c:434` |
| `fr_axdr.h` | 1 | `axdr_data_len_decode` 无实现（见第 7 节） |
| `fr_698_env.h` | 33 | 见 3.1 |
| `645id_table.h` | 24 | `CommTab`、`GetCommTable` 和 22 个命令/格式函数，其中 23 个在 `mapper_645/`，`read_record_data_form_698_protocol` 在 698 适配器 |
| `ctl_other.h` | 12 | `Comm_Read/Write/Other`、`safe_Authen03_645`、`dlt645_image_*`、`MulPort_set` 等，全部 `mapper_645/ctl_other.c` 和相邻文件 |
| `fr_645_report.h` | 14 | `app/adapters/fr_645_report.c`、`mapper_645` |
| `fr_645_env.h` | 21 | 见 3.1 |

合计：698 头声明 59 个外部函数（58 个有实现；`axdr_data_len_decode` 无实现），
645 头声明 71 个（70 个在 target，1 个在 698 适配器）。

### 3.3 domain 依赖

`application` 层允许依赖 `domain`，但重写结束状态要求适配器连 domain 也不
include。现状：

| 文件 | domain 头 |
| --- | --- |
| `security_mode_map.c/.h` | `domains/common/security/security_mode.h`、`security_request.h` |
| `fr_698_security.c` | `domains/common/status.h`、`domains/common/security/*` |
| `fr_report.c`、`fr_report_frames.c` | `domains/common/status.h` |
| `dl698_time.c` | `domains/common/calendar.h` |
| `record_capture_view.h` | `domains/telemetry/events/record_capture.h` |

645 目前不 include domain。

### 3.4 发送回调

`context_698_t` 有 `send`、`forward` 两个 `nd_dl698_send_fn`；
`context_645_t` 有 `forward` 一个 `nd_dl645_send_fn`。目标状态是 target 收发字节，
协议不再持有发送回调（`docs/design/consumer-port.md` 第 4、6 节）。

## 4. 表

| 表 | 位置 | 规模 | 键 | 去向 |
| --- | --- | --- | --- | --- |
| `CommTab` | `mapper_645/645id_table.c:23` | 55 条（头里声明 `[242]`，与实际不符） | 645 DI → 地址/格式/信息 | Phase 4 逐类生成显式 switch，表退役 |
| `data_645read_table` / `data_645write_table` | `mapper_645/645id_table.c:1146/1168` | 按 format 编号 | format → 校验函数 | Phase 4 |
| `resource_map_698` | `mapper_698/mapper_698.c:2177` | 3 个 mode × 23 个 OIA1 分支 | OIA1 → 类 handler | Phase 2/3 收缩，最终退役 |
| `format_conversion_tab` | `mapper_698/mapper_698.c:1968` | 按 format 编号 | format → 编码函数 | Phase 3/6 |
| `record_item[]`、`record_item_1/2[]` | `mapper_698/mapper_698.c:52/99/113` | 记录定义 | 记录 id → 存储位置 | Phase 3 |
| `parameter_item[]`、`parameter_item_1[]` | `mapper_698/mapper_698.c:120/487` | 参数定义 | 参数 id → 存储位置 | Phase 3 |
| `record_head_t0..t9[]`、`record_head_freez[]` | `mapper_698/mapper_698.c:677-712` | 记录头脚本 | 冻结类型 → OAD 列表 | Phase 3 |
| `fr698_remote_oi[]`、`fr698_prepay_oi[]` | `mapper_698/mapper_698.c:715/727` | OI 白名单 | 表类型 → 允许的 OI | Phase 3 |
| `security_mode_exact/high_byte/high_half_byte[]` | `application/adapters/dl698/security_mode_map.c:31/60/68` | 26/5/4 条 | OI → 安全模式字 | 保留在适配器，属于线级安全映射 |
| `security_plain_read_oads[]` | `security_mode_map.c:79` | OAD 白名单 | OAD → 允许明文读 | 保留 |
| 上报 OAD 列表 | `fr_report.c`、`report_list.c` | 运行时注册 | 通道 → OAD 列表 | Phase 3，属于上报状态不是分派表 |

`CommTab` 的 extern 声明长度 `[242]` 与实际 55 条不一致（`645id_table.h:120`）。
它没有引发过 bug，是因为 `CommTabNum` 用定义处的 `sizeof`。Phase 4 删表时一并消失。

## 5. 协议上下文

### 5.1 `context_698_t`（`fr_698_context.h:39`）

- 公开字段：连接配置/版本指针、`channel`、地址/控制字/服务/choice、安全
  （`security_choice`、`verification_choice`、`RN_data[64]`）、分段状态、
  下一帧状态、`timeTag[11]`、主站侧 `dst_addr[6]`、超时/重发。
- 内嵌缓冲：`apdu_d_rx[2048]`、`RN_data[64]`、`addr[16]`、`timeTag[11]`、
  `rx_frames[6]`。
- 回调/指针：`apdu`（FIFO 指针）、`security_data`、`send`、`forward`、
  `pipeline`（注释 to-be-deleted）、`connect_info`、`factory_version`。
- 块大小：`targets/metering/stategrid_single/app/ram_budget.h` 的
  `STG_698_CHANNEL_SIZE` = `sizeof(context_698_t)` + 3 个 FIFO + 2000 + 2×544。
- 死声明：`fr_698_context.h:130-131` 的 `ctx_698`、`client_ctx_698` 没有定义，
  也没有引用。

### 5.2 `context_645_t`（`fr_645_context.h:12`）

- 公开字段：`channel`、地址、`SA`、`ctrl`、`step`、`cs`、`ver`、长度、错误计数、
  主站侧 `dst_addr[6]`、超时/重发、分段/上报状态、`password[4]`。
- 内嵌缓冲：`apdu_tx[1200]`、`apdu_d_rx[544]`、`apdu`（内嵌 FIFO 结构）。
- 回调/指针：`forward`、`pipeline`（to-be-deleted）。
- 死声明：`fr_645_context.h:55-69` 的 14 个 `ctx_msta_*`/`ctx_proxy` 全局没有
  定义也没有引用；只有 target 定义并使用 `ctx_645_server`。

两个 context 都按 link 一份，target 在 `stategrid_meter_entry.c:199`
（698，3 个 link）和 645 的静态 `ctx_645_server` 处创建。

## 6. 类 → 分派键与语料

### 6.1 698 GET（`resource_map_698` 的 GET 分支）

| OIA1 | handler | 行数 | 分派键 | 现有语料 OAD |
| --- | --- | --- | --- | --- |
| 0x0 | `map_698_get/get_0_Energy.c:9` | 393 | `OI` ∈ {0x0000, 0x0010, 0x0020}，再按 attribute/index/mode | 0x00000200、0x00000201、0x00100200、0x00000401 |
| 0x1 | `get_1_Demand.c:40` | 92 | `OI == 0x1100`，attribute 1/2/3 | 无 |
| 0x2 | `get_2_Variable.c` | 315 | `switch(oad)`；另有 `id & 0xFFFF1FFF` | 0x20000200、0x20010200、0x20040200、0x20150400 |
| 0x3 | `get_3_Event.c` | 1,422 | `switch(id)`；OI 0x3000..0x3008、0x300B、0x3011、0x3026、0x303C | 0x301B0A00、0x33000200（记录头） |
| 0x4 | `get_4_Parameter.c` | 973 | `switch(id)`、`switch(oad)`、attribute/index | 0x40010200、0x40120200 |
| 0x5 | `get_5_Frozen.c` | 162 | OI 0x5002/0x5006，`switch(oad & 0x1F00)` | 0x50000200、0x50060200、0x50060300 |
| 0x6 | `get_6_Collection.c:7` | 30 | `switch(id)`，只有 0x60000200 | 0x60000200 |
| 0x7 | `get_7_Aggregate.c:6` | 14 | 无条件 `-DAR_OBJECT_NOT_EXIST` | 无 |
| 0x8 | `get_8_Control.c` | 109 | `switch(oad)`，0x8000/0x8001 + attribute/index | 0x80000200、0x80000400 |
| 0xe | `get_e_Monitor.c:7` | 32 | `switch(id)`，只有 0xE0000200 | 0xE0000200 |
| 0xf | `get_f_Other.c` | 723 | `switch(oad)`：0xF100/0xF101/0xF201/0xF202/0xF205/0xF207/0xF209/0xF300/0xF301/0xFFFF；另有 `switch(id)` | 0xF3000401 |

### 6.2 698 SET / ACTION（`resource_map_698` 的 SET/ACTION 分支）

| OIA1 | SET handler | ACTION handler | 现有语料 |
| --- | --- | --- | --- |
| 0x2 | `set_2_Variable.c`（63 行） | `action_2_Variable.c`（57 行） | SET 0x20150400；ACTION OI 0x2015 method 0x7F |
| 0x3 | `set_3_Event.c`（372 行） | `action_3_Event.c`（381 行） | SET 0x301B0800 |
| 0x4 | `set_4_Parameter.c`（1,300 行，52 个 case） | `action_4_Parameter.c`（309 行） | SET 0x40120200 |
| 0x5 | `set_5_Frozen.c`（354 行） | `action_5_Frozen.c`（574 行） | SET 0x50060300；ACTION OI 0x5000 method 3 |
| 0x8 | `set_8_Control.c`（85 行） | `action_8_Control.c`（330 行） | SET 0x80000200；ACTION OI 0x8000 method 0x7F/0x80 |
| 0xf | `set_f_Other.c`（324 行） | `action_f_Other.c`（1,094 行） | SET 0xF3000401 |

ACTION 还有 OI 0x4300 method 3（电表清零，ACC-698-012）。

### 6.3 698 记录读取

`fr_698_get.c:163` 的 `__fr_handle_get_record_request` 按 RSD selector 分派：
selector 1/2/9 分别进 `GET_record_sel_1/2/9`（`map_698_record/`）。selector 0
是空实现。语料覆盖：0x301B0200（事件）和 0x50060200（冻结），用 LAST_N、
EVENT_NUMBER、FREEZE_TIME、FREEZE_RANGE 四种 selector。

### 6.4 645

| ctrl | 语料 |
| --- | --- |
| 0x04 | `test_upgrade.py`（升级传输，ACC 未编号为 645-*） |
| 0xFA | `test_upgrade.py`（升级长帧 start/data/bitmap） |
| 0x11 | DI 00010000、02010100、02020100、04000102、04000207、04000401 |
| 0x13 | 读地址（ACC-645-004/005） |
| 0x14 | DI A8000100（工厂模式）、04000401（表地址）、04000207（阶梯数） |
| 0x1C | 跳闸/合闸（ACC-645-003，`test_control_time.py`） |
| 0x01、0x03、0x08、0x12、0x15、0x16、0x17、0x1A、0x1B、0x1D、0x1F、0x60、0x61 | 无验收语料 |

Phase 4 的“每类先有语料”对这些命令码意味着先补用例。`CommTab` 的 55 条 DI
里只有上表 6 条被测过。

## 7. 死代码、死宏、异常声明

| 项 | 位置 | 结论 |
| --- | --- | --- |
| `fr_698_action.c` | 178 行 | 死文件。`fr_handle_action_request` 只在 `fr_698_internal.h` 有声明，没有任何调用；ACTIONS 实际由 `fr_698_set.c` 的 `fr_handle_set_action_request` 处理 |
| `axdr_data_len_decode` | `fr_axdr.h:66` | 声明无实现、无调用 |
| `get_event_para_pack` | `fr_698.h:439` | 适配器不调用，target 的 `get_3_Event.c:433`、`set_3_Event.c:204` 调用；属于 target 接口借住适配器头 |
| `ctx_698`、`client_ctx_698` | `fr_698_context.h:130-131` | 无定义、无引用 |
| 14 个 `ctx_msta_*`/`ctx_proxy` | `fr_645_context.h:50-64` | 无定义、无引用 |
| `rx_count`、`pipeline`、`len` | `context_698_t`、`context_645_t` | 源码注释标 to-be-deleted |
| `__nd_get/__nd_set/__nd_action` 声明 | `fr_698_comm.h:16-18` | 声明 4 参，定义和调用点都是 5 参（`fr_698_comm.c:12`）；只在 WIN32 分支可见 |
| `CommTab[242]` | `645id_table.h:120` | 实际 55 条 |

## 8. 已知缺陷位置（Phase 0b 输入）

| ID | 位置 | 现象 |
| --- | --- | --- |
| BUG-01 | `fr_698_security.c:190` | `if (__explicit_security_mode(...))` 把 -1 当 true；读失败时 `mode` 保持 0xffff，`__security_mode_word_check` 把 0xffff 当“不限制”放行 |
| BUG-02 | `fr_698_connect.c:185-205` | `oad = 0` 去读口令，`p_password` 和 `password` 都指向 `cache->buf_ptr`；没有按 A-XDR 解接收报文和校验长度 |
| BUG-03 | `fr_645.c:535` | 同一字节 `*(apdu_rx+10)` 同时判 `0x01` 和 `0x98`，条件恒假；应为 `+10`/`+11` |
| BUG-04 | `fr_645.c` 13 处 | `(uint8_t *)&tx_len` 强转 `uint16_t *`（`ctx->apdu_tx` 长度参数），严格别名 UB |
| BUG-05 | `fr_axdr.c:150-179`、`fr_axdr.c:25-64` | `ti_to_second` 的 month/year 换算多乘了 12/365；`axdr_record_len_get` 改写调用方缓冲的 `*(p-1)` 来借 `axdr_get_len` |
| BUG-06 | `docs/design/board-state.md:46,64,73-78` | 板级 ISR 与主循环共享状态缺同步；需要 HIL 证据，先做代码级隔离 |

## 9. 阶段映射

| 阶段 | 本盘点提供的输入 |
| --- | --- |
| Phase 1 | 端口头位置（`consumer-port.md` 第 2 节）；698/645 context 注入点（第 5 节）；发送回调必须在 Phase 1 保持原样，Phase 5 才换成 target 收发字节 |
| Phase 2 | energy 的 OI 集合和语料（6.1）；`resource_map_698` 的 GET 分支（第 4 节）；`nd_get` 链路（2.1） |
| Phase 3 | 其余 10 个 GET 类、6 个 SET 类、6 个 ACTION 类、记录 selector（6.1-6.3）；语料缺口（demand、aggregate 无用例） |
| Phase 4 | 17 个 ctrl 和语料缺口（6.4）；`CommTab` 55 条 DI 里 6 条有语料 |
| Phase 5 | env 33+21 个函数（3.1）；57+61 个外部声明（3.2）；domain include 清单（3.3）；内嵌缓冲（第 5 节） |
| Phase 6 | 表清单（第 4 节）和 BUG 位置（第 8 节） |
| Phase 7 | 死代码清单（第 7 节） |

## 10. 开放问题

1. 11 个 OIA1 类如何映射到 8 个端口方法。`consumer-port.md` 只给了方法名，
   0x2（变量）、0x6（采集）、0x7（集合）没有直接对应。Phase 1 前必须定死，
   否则组合根 switch 和协议调用点会各写一套。
2. OIA1 之后组合根按 OI 还是按完整 OAD switch。现有 handler 两种都出现
   （6.1 的分派键列），端口请求必须带够字段。
3. selector 语义：GET normal 没有 RSD，GET record 有。端口请求的 `selector`
   字段在 Phase 2 是否只留 0，还是 Phase 3 记录类直接用。
4. 645 的 `read_di`/`write_di` 以 DI 为键，但 0x11 和 0x14 共用 `CommTab`。
   表和 switch 的边界在 Phase 4 定。
5. `fr_698_action.c` 删除时机：Phase 6 还是更早。删之前先确认没有外部工程引用。
6. `context_698_t` 的 2048 B 接收缓冲按通道配额还是切片注入，影响
   `ram_budget.h` 和 3 个 link 的块大小（Phase 5）。
