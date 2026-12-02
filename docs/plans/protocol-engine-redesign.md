# 698/645 协议引擎重设计（评审稿）

日期：2026-12-02
状态：8643ae4b 冻结为检查点，不回滚；本文只做设计，不写代码。
范围：`components/protocol/dl698` 与 `components/protocol/dl645` 的引擎、
帧、会话、安全、上报、645 命令。端口头（object/record/report/security/
esam）保留；`targets/` 实现保留；行为 oracle 不变；行数按重写后实测地板，
3,000 不再作为承诺。

## 1. 目标与评审标准

删除后重写：新引擎写在新文件集里，旧协议文件按 §9 清单整批删除；不再在
旧函数上包端口。评审按五项判定“看不出 legacy 痕迹”：

1. 命名：新前缀 `nd698_` / `nd645_`；没有 `fr_` 文件、宏或函数；没有
   `apdu_rx_offset` 这类跨层隐式状态名。
2. 状态表示：状态用显式 enum + 单一 step 函数；不用 `uint8_t phase`
   加魔数，不用多个可互相矛盾的布尔字段。
3. 控制流：每层一个入口；显式 switch；没有函数指针表、宏生成表、goto；
   没有只为旧调用者保留的跳板。
4. 所有权：缓冲区用 span（指针+容量）；协议不分配；无静态可写；const
   表 static const；每个写入点有容量检查。
5. 错误处理：内部用 typed status；DAR/错误字节只在响应边界转换一次；
   不用负 DAR 当内部返回值。

禁止清单：`fr_` 前缀、魔数相位、隐式共享 scratch、函数指针表、
`ND_RECORD_STORAGE_DISCARD` 式的静默丢弃、只写不读字段、把日志当状态。

## 2. 模块图

698：

```
pipeline rx
  └─ nd698_frame_rx.step(byte)           帧相位机，产出 rx_event
       └─ nd698_segment_rx.step(frame)   分段重组，产出完整 APDU
            └─ nd698_request.parse(apdu) 头解析 → nd698_request 值对象
                 ├─ nd698_session.handle(request)   CONNECT/RELEASE
                 ├─ nd698_security.handle(request)  SECURITY-Request/Response
                 │    ├─ security port（策略/模式表）
                 │    └─ nd698_esam（esam port，芯片调用）
                 ├─ nd698_object.handle(request)    GET/SET/ACTION → object port
                 └─ nd698_record.handle(request)    record GET → record port
                      └─ nd698_response（单一响应构建器）
                           └─ nd698_frame_tx.emit(apdu) → pipeline tx

nd698_report.schedule()  ── report port（next/commit/poll/state/list）
  └─ nd698_report.encode(job) → nd698_frame_tx
```

645：

```
pipeline rx
  └─ nd645_frame_rx.step(byte)            相位机（0..7），校验和
       └─ nd645_request.parse(apdu)       地址/控制码/DI/密码
            ├─ nd645_session（806/807 地址、IR 权限、密码计数）
            ├─ nd645_command.handle()      显式 ctrl switch → 645 object port
            │    └─ read_di/write_di/control/freeze/clear/upgrade/security/other
            └─ nd645_response → nd645_frame_tx.emit()
nd645_report.follow()  ── 0x12 后续帧与 0x11 分段
```

## 3. 数据形状（先命名，再写结构）

### 3.1 698 帧 RX

```c
typedef struct {
    uint8_t phase;            /* enum nd698_rx_phase */
    uint16_t frame_len;       /* 长度域，低 14 位 */
    uint8_t ctrl;
    uint8_t sa;
    uint8_t ca;
    uint8_t la;
    uint8_t addr[6];
    uint8_t addr_len;         /* 地址字节数，来自 SA */
    uint16_t index;           /* PAYLOAD 计数 */
    uint16_t crc_h;           /* 头 CRC，二项式固定 */
    uint16_t crc_f;           /* 全帧 CRC */
    uint8_t err;              /* enum nd698_rx_error，仅供 reject 事件 */
} nd698_rx_frame_t;

typedef enum { ND698_RX_NEED_MORE, ND698_RX_HEADER_OK,
               ND698_RX_FRAME_OK, ND698_RX_REJECT } nd698_rx_event_t;
nd698_rx_event_t nd698_frame_rx_step(nd698_rx_frame_t *rx, uint8_t byte);
```

`frame_len` 语义沿用线协议：0x68 之后的帧长度；拒绝阈值与 err 编号在
§11 的兼容规则里固定。

### 3.2 698 帧 TX

```c
typedef struct {
    nd698_span_t out;         /* 目标绑定的发送缓冲 */
    uint16_t length;          /* 已写字节 */
    uint16_t crc;             /* 发送 CRC 寄存器 */
    struct { uint8_t phase; uint16_t no; uint16_t max; } segment;
} nd698_tx_frame_t;

void nd698_frame_tx_begin(nd698_tx_frame_t *tx, nd698_span_t out,
                          const nd698_addr_t *addr, uint8_t ctrl);
void nd698_frame_tx_apdu(nd698_tx_frame_t *tx, nd698_span_t apdu);
void nd698_frame_tx_finish(nd698_tx_frame_t *tx);
```

### 3.3 请求/响应值对象

```c
typedef struct { const uint8_t *ptr; uint16_t len; } nd698_span_t;

typedef struct {
    uint8_t service;
    uint8_t choice;
    uint8_t piid;
    uint8_t client_index;     /* 0 服务器，1 终端 */
    uint8_t channel;
    nd698_span_t oads;        /* OAD 列表原文 */
    nd698_span_t time_tag;    /* 11 字节或空 */
    uint8_t security_choice;
    uint8_t verification_choice;
    nd698_span_t security_data;
} nd698_request_t;

typedef struct {
    uint8_t service;
    uint8_t piid;
    uint16_t oad_count;
    nd698_span_t body;        /* 响应体暂存 */
    int dar;                  /* 只在写出时转换 */
} nd698_response_t;
```

请求对象由 `nd698_request_parse` 一次填好；handler 只读请求、写响应，
不再直接改 `ctx` 偏移。

### 3.4 会话

```c
typedef enum { ND698_SESSION_NONE, ND698_SESSION_CONNECTED,
               ND698_SESSION_SUSPENDED } nd698_session_phase_t;

typedef struct {
    nd698_session_phase_t phase;
    uint8_t client_index;
    uint8_t channel;
    struct connect_request_t cfg;   /* 38 字节会话参数 */
    uint32_t connect_deadline;
    uint32_t esam_deadline;
    uint8_t rn[64];
    uint8_t rn_len;
} nd698_session_t;
```

会话事件：CONNECT、RELEASE、SECURITY、MAC_SUSPEND、TIMEOUT、RESET。
deadline 由 target 侧 meter_base 时钟递减（用户 alloc 规则：时间资源在
target），协议只比较显式传入的 now。

### 3.5 安全

```c
typedef struct {
    uint8_t choice;           /* 明文/密文 */
    uint8_t verification;     /* SID_MAC/RN/RN_MAC/SID */
    nd698_span_t data;        /* 安全载荷 */
    nd698_span_t rn;
} nd698_security_t;
```

策略问题走 `nd_dl698_security_port_t`（已提交的契约）；芯片问题走
`nd_dl698_esam_port_t`（已提交的契约）。协议不做权限判断，也不碰芯片。

### 3.6 上报

```c
typedef struct {
    nd_dl698_report_kind_t kind;   /* 3011 start/end/normal */
    uint32_t oad;
    uint16_t record_index;
} nd698_report_job_t;

typedef struct {
    nd698_span_t rcsd;             /* RCSD OAD 列表 */
    nd698_span_t record_package;   /* record port 产物 */
    uint32_t mask_2015;
    uint8_t follow;
} nd698_report_source_t;
```

job/重试/列表状态归 target（现有 report port）；协议只做 3011/正常帧的
布局与编码，以及 3320 列表的线解析。

### 3.7 645 请求/命令

```c
typedef struct {
    uint8_t ctrl;
    uint8_t addr[6];
    uint8_t addr_kind;        /* 单地址/通配/广播 */
    nd698_span_t di;          /* DI 列表 */
    nd698_span_t data;        /* 数据域（已解扰） */
    uint8_t password[4];
    uint8_t handler[4];
} nd645_request_t;

typedef enum {
    ND645_READ_DI, ND645_WRITE_DI, ND645_CONTROL, ND645_FREEZE,
    ND645_CLEAR, ND645_UPGRADE_READ, ND645_UPGRADE_WRITE,
    ND645_SECURITY, ND645_OTHER, ND645_FOLLOW, ND645_ADDRESS
} nd645_action_t;
```

控制码到动作的映射是一个显式 switch，位置在请求层，不散在 handler 里。

## 4. 状态机与事件/效果

### 4.1 698 RX 相位机

| 相位 | 输入 | 检查/效果 | 事件 |
|---|---|---|---|
| HEADER | 0x68 | 复位 CRC | NEED_MORE |
| LEN_LO/HI | 长度 | len<11 拒绝 | NEED_MORE/REJECT |
| CTRL | 控制字 | FC_CODE 1/3 | NEED_MORE/REJECT |
| SA/LA/ADDR | 地址 | 按 SA 长度收齐 | NEED_MORE |
| HCS_LO/HI | 头 CRC | 与计算值比较 | HEADER_OK/REJECT |
| PAYLOAD | 数据 | 长度 = frame_len-11-SA_LEN | NEED_MORE/REJECT |
| FCS_LO/HI | 帧 CRC | 比较 | NEED_MORE/REJECT |
| TAIL | 0x16 | 比较 | FRAME_OK/REJECT |

拒绝统一由 `rx_reject(error)` 产生：复位相位、累计错误、返回 REJECT；
错误编号在 §11 固定。

### 4.2 分段

RX：NEED_FIELD → HAVE_FIELD → FIRST/MIDDLE/LAST 判定 → 重组/确认/丢弃
（乱序清块、末段截断、超长丢弃）。TX：IDLE → FIRST → MIDDLE → LAST，
每段带 2 字节段号，确认帧推进段号。

### 4.3 请求管线

相位：FRAME_CHECK → HEADER_PARSE → SECURITY_UNWRAP → SERVICE_SWITCH →
HANDLER → RESPONSE_BUILD → SEND。每相位一个函数，输入/输出都是
`nd698_request_t`/`nd698_response_t` 或事件枚举；管线不共享局部变量。

### 4.4 会话

NONE --CONNECT--> CONNECTED --RELEASE--> NONE；CONNECTED
--MAC_SUSPEND--> SUSPENDED --RESET/TIMEOUT--> NONE。连接动作的
效果由 session 模块返回：写 meter_base 状态、清编程列表、设 deadline。

### 4.5 上报

IDLE → NEXT_JOB → BUILD → SEND → WAIT_ACK → COMMIT，失败回
RETRY_WAIT；3011 开始/结束与正常上报共用同一个 job/编码入口。

### 4.6 645

RX 相位 0..7（0x68、地址、0x68、控制字、长度、校验和、0x16）；
0xFA 长帧有 2 字节长度；0x12 后续帧进入 follow 状态机；0x11 读数据
按最大帧长分段。

## 5. 所有权与缓冲

协议不分配。target 在组合根一次性绑定：

```c
typedef struct {
    nd698_span_t rx_apdu;     /* Max698_apdu_rx */
    nd698_span_t tx_apdu;     /* 645/698 共用或分开 */
    nd698_span_t scratch;     /* 参数表暂存等，容量随协议声明 */
    nd698_span_t report;      /* 上报编码暂存 */
} nd698_engine_mem_t;
```

- 每个写入点显式检查 span 容量；溢出返回 typed error，不写半帧。
- 端口调用携带的 out/mac/rn 缓冲都是调用者 span；target 只写、不保存
  指针。
- 无静态可写；const 表 static const；协议不持有 target 句柄，只持有
  port 表指针与不透明 ctx 指针。
- 旧代码的 `ctx->apdu_cache` 多用途暂存拆成显式 scratch/report 两个
  span，调用点命名用途。

## 6. 统一错误模型

```c
typedef enum {
    ND698_OK, ND698_NEED_MORE, ND698_SILENT,
    ND698_REJECT, ND698_PORT_ERROR
} nd698_status_t;

typedef struct { nd698_status_t status; int dar; } nd698_result_t;
```

- 内部只用 status；`dar` 是 wire 值，只在响应构建器转换一次。
- 端口返回语义结果（ALLOW/DENY_*），协议映射到 DAR。
- 645 用 `nd645_status_t` + error byte；0x08 无需应答用 SILENT。
- 不再有负 DAR 返回值、`return -1` 表示多种错误。

## 7. 时基

- 管线入口显式带 `uint32_t now_seconds`（由 target 从 RTC 提供）。
- 时标解析与有效性只有 `nd698_time_tag_check` 一处：0/1/2 三态语义、
  有效位置、无效时标单字节 0 的响应，都在这一个函数里。
- 会话/重试 deadline 归 target（meter_base 或 report port）；协议只比较
  显式 now，不读全局 RTC。
- 645 校时不经过协议时钟，仍走 object port 的 other 动作。

## 8. 显式分派

- 698 service：CONNECT/RELEASE/GET/SET/ACTION/SECURITY/REPORT 的 switch，
  每个 case 一个 handler；未知 service 走单一错误出口。
- GET choice、SET/ACTION choice、OAD 类、645 ctrl、report kind 都是显式
  switch；没有 `Func_*[]` 表、没有宏生成的枚举/表。
- 所有 handler 返回 `nd698_result_t`；管线决定是否发送。

## 9. 旧文件删除清单与新文件集

删除（698）：

- 实现：`fr_698.c/engine/frame/segment/get/set/gatekeeper/connect/
  security/client/esam_flow/esam_input/esam_encode/axdr/report/
  report_frames`、`report_encoder.c`、`report_list.c`、
  `security_encoder.c`、`dl698_time.c`、`parameter_port.c`。
- 头：`fr_698.h`、`fr_698_context.h`、`fr_698_internal.h`、
  `fr_698_esam.h`、`fr_698_esam_flow.h`、`fr_698_esam_input.h`、
  `fr_698_esam_encode.h`、`fr_698_message.h`、`fr_report*.h`、
  `security_encoder.h`、`report_encoder.h`、`report_list.h`、
  `dl698_time.h`、`parameter_port.h`（其枚举/长度并入 nd698_types.h）。
- 冻结 codec：`fr_axdr_codec.c/.h` 改名 `nd698_axdr_codec.c/.h`，CBMC
  harness、check_formal.sh、formal 文档、conversion baseline 同步；
  属性数仍 324。

删除（645）：`fr_645.c`、`fr_645_matcher.c`、`fr_645_pack.c`、
`fr_645_addr.c`、`fr_645_data.c`、`fr_645_password.c` 及对应头与
`645id_table.h`（DI 表并入显式 switch 或新表文件）。

新文件集（698）：

| 文件 | 职责 |
|---|---|
| `nd698_types.h` | span、DAR、A-XDR 标签、OAD 宏、SA、连接 DTO、公共 target 表面 |
| `nd698_axdr_codec.c/.h` | 冻结的 A-XDR 长度/跳过 codec（CBMC 324） |
| `nd698_axdr.c/.h` | 结构解码、RSD/RCSD 选择器解释、时间标记 |
| `nd698_frame.c/.h` | RX 相位机 + TX 构建器 |
| `nd698_segment.c/.h` | RX 重组 + TX 分段 |
| `nd698_request.c/.h` | 头解析、请求值对象、service switch |
| `nd698_object.c/.h` | GET/SET/ACTION 对象步行与 object port 调用 |
| `nd698_record.c/.h` | 记录 GET 选择/容量/record port 调用 |
| `nd698_session.c/.h` | CONNECT/RELEASE、会话状态与 deadline |
| `nd698_security.c/.h` | SECURITY-Request/Response 线层 + security port |
| `nd698_esam.c/.h` | ESAM port 调用与 security encode 线尾 |
| `nd698_report.c/.h` | 3011/正常帧布局、3320 列表线、report port 驱动 |
| `nd698_engine.c/.h` | 管线入口（server/rx/tx）与组合 |

新文件集（645）：

| 文件 | 职责 |
|---|---|
| `nd645_types.h` | 645 常量、DI 类型、错误字节、公共 target 表面 |
| `nd645_frame.c/.h` | RX 相位机 + TX 打包、地址匹配 |
| `nd645_request.c/.h` | 控制码→动作 switch、密码/地址/DI 解析 |
| `nd645_command.c/.h` | 8 个 object port 动作的调用与响应 |
| `nd645_report.c/.h` | 0x12 后续帧、0x11 分段与 follow 状态 |
| `nd645_engine.c/.h` | 管线入口 |

端口头保留：`nd_dl698_object_port.h`、`nd_dl698_record_port.h`、
`nd_dl698_report_port.h`、`nd_dl698_security_port.h`、
`nd_dl698_esam_port.h`；target 实现文件不动（含
`security_mode_map.c`、`dl698_security_port.c`、各 adapter）。

公共 target 表面：target mapper 现在 include `fr_698.h`/`fr_645.h` 使用
DAR、TYPE、OAD、SA 宏和 `fr_698_get_logic_name`。新设计把这些收进
`nd698_types.h`/`nd645_types.h`，宏名保持不变，target 只改 include 路径；
`fr_698_current_esam_timeout_get` 这类 target 调用改成 target 本地 helper
（它读的是 target 自己的 meter_base 数据）。

## 10. 分阶段落地

每个阶段：新文件落、旧文件在该阶段删除、组合根切换、跑完整 oracle。
不做“旧函数包端口”的中间态。

- S1 设计评审通过（本文）。
- S2 698 帧/分段：nd698_types、nd698_frame、nd698_segment；删除旧
  frame/engine/segment。oracle 全跑。
- S3 698 请求/对象：nd698_request、nd698_object、nd698_axdr（结构+选择
  器）；删除 get/set/gatekeeper/client/axdr。record 暂留旧实现到 S4。
- S4 698 记录/上报：nd698_record、nd698_report、nd698_axdr_codec 改名；
  删除旧 record/report/encoder/list。CBMC 324 同步。
- S5 698 会话/安全/ESAM：nd698_session、nd698_security、nd698_esam；
  删除 connect/security/esam 旧文件；实现 ESAM port。
- S6 645：nd645_* 全套；删除旧 645 文件。
- S7 清理：删除 `fr_698.h`/`fr_645.h` 等公共头，target include 迁移，
  EWP/product/tests/baseline 收尾；最终全量 oracle。

每阶段证据：226 run/2,413 工件 0 非 trace 差异、114 验收 clean、
stack ≤3,928、CBMC 324、对象端口 sha 不变、checker 全绿；新模块补单测
（独立期望值来自本文与验收矩阵）。

## 11. Legacy 怪行为映射

保留的行为写成命名兼容规则，每条有单测；其余由语料钉住。

| 规则名 | 旧行为 | 新设计位置 |
|---|---|---|
| `rx_min_len_11` | 长度 <11 拒绝，err=2 | frame RX 长度相位 |
| `rx_ctrl_fc_1_3` | 控制字 FC_CODE 只收 1/3，err=3 | frame RX CTRL |
| `rx_hcs_fcs_x25` | CRC-16/X-25，HCS 覆盖到 CA，FCS 全帧 | frame RX/TX 单一 CRC |
| `rx_payload_len` | 载荷长 = frame_len-11-SA_LEN，>2048 拒绝 | frame RX PAYLOAD |
| `rx_err_codes` | err 1..10 的编号与 err_n 累计 | frame RX `rx_reject` |
| `rx_tail_16` | 尾字节 0x16，否则 err=9（不累计 err_n） | frame RX TAIL |
| `tx_preamble_fe` | 4×0xFE 前导 | frame TX begin |
| `tx_scrambler_33` | 698 按标志 +0x33，RX -0x33 | frame TX/RX |
| `seg_rx_order` | first/middle/last、乱序清块、末段截断 | segment RX |
| `seg_confirm_3fff` | 确认段号 &= 0x3fff 后回发 2 字节 | segment RX |
| `connect_reject_wildcard_sa` | 通配地址 CONNECT 拒绝，用 sa_type_raw | session CONNECT |
| `connect_len_defer` | 机制不是 visible-string 时 FRM_LEN_DEFER | request time-tag prescan |
| `connect_timeout_clamp` | ESAM 会话超时与配置取小，回写响应槽 | session connect |
| `connect_null_others_err` | NullSecurity 回 OTHERS_ERR 而非成功 | session 机制 switch |
| `connect_signature_unsupported` | 签名回 SIGNATURE_ERR | session 机制 switch |
| `action_then_get_deny_quirk` | 安全失败写外层 p[offset]=0 | object ACTION-then-GET |
| `record_deny_rcsd_echo` | 安全拒绝前回显 RCSD 0 占位 | record GET |
| `record_rsd_fail_double_zero` | RSD 失败先写 0 再 DAR | record GET |
| `record_type_mismatch` | rsd_ret==0 → DAR_TYPE_NOT_MATCH（rcsd 已解） | record GET |
| `time_tag_three_states` | valid 0/1/2；无效回单字节 0；有效才带 11 字节 | time tag |
| `get_next_prescan_2` | GetNext 时标偏移 +2 | request prescan |
| `set_then_get_prescan_5` | ACTION-then-GET 每项 +5 | request prescan |
| `get_item_free_6` | GET 项缓冲 >6 才处理，溢出回 DAR_BUFFER_OVERFLOW | object GET |
| `record_item_free_8` | 记录项缓冲 >8 才处理 | record GET |
| `security_mode_special_oads` | 0x80008300、0x20157f00、F100 参数放行 | security port 实现 |
| `security_mode_factor_bypass` | factor_mode 直接放行 | security port |
| `infrared_auth_rules` | IR 终端拒绝、超时/timeout、命令 1/2 的 DAR | security port |
| `security_request_order` | 头解析→策略→ESAM→offset 复位；0 表示静默 | security handle |
| `esam_abnormal_success` | ESAM 异常时上报确认不验 MAC 直接成功 | esam handle |
| `esam_rn_clamp_64` | RN 存储截断 64 | esam handle |
| `esam_encode_9000` | esam_err 0x9000 且 MAC 0/4 才写尾 | esam encode |
| `report_3011_selector_9` | 3011 用 selector 9、容量 300、end tag 0 | report encode |
| `report_event_esam_tail` | event_type 才带 RN/MAC 尾，异常芯片带随机数 | report encode |
| `report_list_lsb` | 3320 列表 OAD 小端 | report list |
| `report_follow_flag` | 跟随上报标志与时间标记尾 | report |
| `645_scramble_33` | 645 APDU 始终 +0x33 | 645 frame |
| `645_cs_sum` | 校验和=字节和（0x68…0x16 不含尾） | 645 frame |
| `645_long_fa` | 0xFA 长帧 2 字节长度、上限 1024 | 645 frame |
| `645_addr_match` | 单地址/通配/99 广播；0x11 只收通配 | 645 request |
| `645_ctrl_actions` | 0x01/0x04/0x03/0x08/0x11/0x12/0x13/0x14 的映射 | 645 request switch |
| `645_write_preread` | 0x14 先拷密码与 handler 再判地址 | 645 request |
| `645_record_trigger` | 写成功触发 645 记录 | 645 command |
| `645_ir_and_password` | IR 权限、密码计数、mbase 有效 | 645 session |
| `log_wire_oracle` | stdout 日志文本/顺序/次数属于语料 | 全模块，保留原字符串 |

未列出的微行为由 oracle 语料与验收固定；重写若发现表里缺项，先补规则
再写代码。

## 12. 风险与开放问题

1. 日志是 oracle：所有日志字符串、顺序、调用点必须在重写中逐字保留；
   §11 的 `log_wire_oracle` 是硬规则。
2. 缓冲别名：`security_data` 指向 APDU 内部；新设计用 span 表示，禁止
   在端口返回后继续持有指针。
3. ESAM port 已批准契约，实现时要配 `apdu_len_add` 单测。
4. 645 地址低字节序与 0xFA 长帧是历史线格式，改动风险高，只做命名
   迁移，不改字节。
5. 公共头迁移会触碰 target mapper 的 include；宏名保持不变，只改路径，
   按 S7 一次完成。
6. CBMC harness 依赖 `fr_axdr_codec.c` 的文件名和函数名；改名时同步
   formal/cbmc、check_formal.sh、formal 文档与 conversion baseline，
   属性数 324 不变。
7. 重写后行数按实测地板；不再以 3,000 为目标，也不为行数删功能。
8. 阶段切换必须整模块删除旧文件，避免新旧两套引擎同时存在导致
   dead-code/product-callers 告警。
