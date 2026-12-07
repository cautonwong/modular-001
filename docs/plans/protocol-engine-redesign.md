# 698/645 协议引擎重设计（评审稿 v5）

日期：2026-12-02
状态：8643ae4b 冻结为检查点，不回滚；本文只做设计，不写代码。
v2 按 D0 首轮改 4 个阻断项和 4 个必改项；v3 补 3 个契约缺口和 4 个小项；
v4 收 4 项；v5 把 codec 改名同步提前到 S2，并钉住 645 记录触发的返回
语义；实现审批前不动。
范围：`components/protocol/dl698` 与 `components/protocol/dl645` 的引擎、
帧、会话、安全、上报、645 命令。端口头（object/record/report/security/
esam）保留、sha 不变；`targets/` 实现保留；行为 oracle 不变；行数按重写
后实测地板，3,000 不再作为承诺。

## 0. 评审响应

| 项 | 位置 | 处理 |
|---|---|---|
| 阻断 1 引擎 API 面 | §2.1 | 给出 init/feed/tick/take_response/report_poll/take_effects 签名、所有权和 target 替换点 |
| 阻断 2 阶段接缝 | §9.5 | 桥接不干净，改为 S2 整个 698 垂直替换、S3 整个 645 垂直替换、S4 收尾；无 bridge |
| 阻断 3 span 类型 | §3.0 | 拆 `nd_span_t`（只读）与 `nd_mut_span_t`（可写），放 core.types；645 共用中性类型；端口头不变 |
| 阻断 4 645 撞名 | §3.7 | wire 请求改 `nd645_rx_request_t`；动作只用端口的 `nd_dl645_action_t`；FOLLOW/ADDRESS 是 engine dispatch |
| 必改 5 enum 状态 | §3.1/§3.2/§4 | 相位/错误字段用 enum 类型；645 命名相位 |
| 必改 6 deadline | §3.4/§7 | session 存绝对 deadline，target 只传 now；会话写状态改 effect 枚举，由 target 应用 |
| 必改 7 公共头 | §3.9 | fr_698.h 从 S2 起只是转发头；唯一宏定义在 nd698_types.h；列出全部 include 点 |
| 必改 8 端口字段来源 | §3.8 | 五个端口的字段来源表，含 no_context/time_tag_valid/selector/sa/ca；v3 补 645 行 |
| 契约 1 request 解码字段 | §3.3 | 新增 `nd698_header_t`（ctrl/sa/ca/la/addr_len/addr/time_tag_valid） |
| 契约 2 TIMEOUT effect | §2.1/§4.4 | 新增 `ND698_EFFECT_SESSION_TIMEOUT` |
| 契约 3 645 引擎 API | §2.4 | bind/init/feed/tick/take_response/take_effects、645 effect 枚举、target 三处替换 |
| 小项 4 connect 类型前缀 | §3.4/§3.7/§3.9 | `connect_request_t` → `nd698_connect_t` |
| 小项 5 删除清单 | §9.1/§9.2 | 去掉不存在的 fr_698.c；补 legacy_message.h、fr_645_message.h |
| 小项 6 bridge 时点 | §9.5 | 若用 bridge 必须在 S2 结束删除；本计划不用 |
| 小项 7 双 tx span | §2.1 | bind 只留 scratch；tx/report 每次调用传入 |
| 小项 8 effect 容量 | §2.1 | 队列固定 8 条，取不完保留，满则丢最新并计数 |
| v4-1 effect 自包含 | §2.4 | `nd645_effect_t.bytes` 改内联 `uint8_t[4]`，不带生命周期风险 |
| v4-2 codec 命名 | §9.1/§9.6 | **v5 改为 S2 直接改名并同步 formal**，不用转发头 |
| v4-3 645 记录触发 | §2.4/§11/§12 | 移入 target 的 write_di 端口实现；bind 不持 record_storage |
| v4-4 丢弃计数读取方 | §2.1/§2.4 | 增加 `effects_dropped` getter；单测覆盖队列满语义 |
| v5-1 codec 提前改名 | §9.1/§9.6/§10/§12 | S2 改名 `nd698_axdr_codec`，formal/check_formal/conversion 同提交，CBMC 324 重跑 |
| v5-2 触发返回语义 | §11/§12 | 规则 `645_record_trigger_result_ignored`：结果不进响应，DISCARD 计数仍 2 处，不新增 |

## 1. 目标与评审标准

删除后重写：新引擎写在新文件集里，旧协议文件按 §9 清单整批删除；不再在
旧函数上包端口。评审按五项判定“看不出 legacy 痕迹”：

1. 命名：新前缀 `nd698_` / `nd645_`；没有 `fr_` 文件、宏或函数；没有
   `apdu_rx_offset` 这类跨层隐式状态名。
2. 状态表示：状态字段用显式 enum 类型 + 单一 step 函数；不用
   `uint8_t phase` 加注释，不用多个可互相矛盾的布尔字段。
3. 控制流：每层一个入口；显式 switch；没有函数指针表、宏生成表、goto；
   没有只为旧调用者保留的跳板。
4. 所有权：缓冲区用 span；协议不分配；无静态可写；const 表 static const；
   每个写入点有容量检查。
5. 错误处理：内部用 typed status；DAR/错误字节只在响应边界转换一次；
   不用负 DAR 当内部返回值。

禁止清单：`fr_` 前缀、魔数相位、隐式共享 scratch、函数指针表、
`ND_RECORD_STORAGE_DISCARD` 式的静默丢弃、只写不读字段、把日志当状态。

## 2. 模块图与引擎 API

### 2.1 引擎 API（target 唯一调用面）

target 只 include `nd698_engine.h`/`nd645_engine.h` 和端口头；引擎内部
结构不透明，存储由 target 分配。

```c
/* 中性 span，见 §3.0 */
typedef struct { const uint8_t *ptr; uint16_t len; } nd_span_t;
typedef struct { uint8_t *ptr; uint16_t cap; uint16_t len; } nd_mut_span_t;

typedef enum {
    ND698_EFFECT_CONNECT_SET,      /* client, channel */
    ND698_EFFECT_CONNECT_CLEAR,    /* client, channel：status false + connect/esam 清零 */
    ND698_EFFECT_CONNECT_REJECT,   /* client, channel：status false + connect 清零，esam 保留 */
    ND698_EFFECT_CONNECT_DEADLINE, /* client, channel, value=秒 */
    ND698_EFFECT_ESAM_DEADLINE,    /* client, channel, value=秒 */
    ND698_EFFECT_SESSION_TIMEOUT,  /* client, channel；target 清状态并回 NONE */
    ND698_EFFECT_PROGRAM_LIST_CLEAR,
    ND698_EFFECT_TERM_AUTH_CLEAR,
    ND698_EFFECT_CLIENT_ADDR_SET   /* channel, value=CA */
} nd698_effect_kind_t;

typedef struct {
    nd698_effect_kind_t kind;
    uint8_t client;
    uint8_t channel;
    uint32_t value;
} nd698_effect_t;

typedef struct {
    nd_mut_span_t scratch;         /* 协议暂存，容量随引擎声明 */
    const nd_dl698_object_port_t *object_port;  void *object_ctx;
    const nd_dl698_record_port_t *record_port;  void *record_ctx;
    const nd_dl698_report_port_t *report_port;  void *report_ctx;
    const nd_dl698_security_port_t *security_port; void *security_ctx;
    const nd_dl698_esam_port_t *esam_port;      void *esam_ctx;
    const nd_dl698_connect_security_port_t *connect_port; void *connect_ctx;
    void *meter;                  /* opaque product context */          /* 只读状态 */
    const uint8_t *tsa;            /* 6 字节表地址 */
    uint8_t channel;               /* 链路通道 */
} nd698_engine_bind_t;

size_t nd698_engine_size(void);
void nd698_engine_init(void *storage, size_t size,
                       const nd698_engine_bind_t *bind);

/* 送入一个接收字节；FRAME_READY 表示可以取响应。 */
nd698_engine_rx_t nd698_engine_feed(void *engine, uint8_t byte);

/* 推进上报重试与会话 deadline；只读 now。 */
void nd698_engine_tick(void *engine, uint32_t now_seconds);

/* 取出待发响应：返回长度，0 = 静默，<0 = 错误。 */
int nd698_engine_take_response(void *engine, nd_mut_span_t out);

/* 取一条到期主动上报：返回长度，0 = 无，<0 = 错误。 */
int nd698_engine_report_poll(void *engine, uint32_t now_seconds,
                             nd_mut_span_t out);

/* target 驱动的断开（超时或复位）：client/channel 越界返回 -1。产生
 * CONNECT_CLEAR；同通道另一 client 未连接时再产生 PROGRAM_LIST_CLEAR；
 * 匹配的 session 清 phase/deadline。 */
int nd698_engine_disconnect(void *engine, uint8_t client, uint8_t channel);

/* 取待应用 effect；target 逐条写 meter_base。 */
uint8_t nd698_engine_take_effects(void *engine, nd698_effect_t *effects,
                                  uint8_t capacity);

/* effect 队列丢弃计数，供单测和调试读取。 */
uint32_t nd698_engine_effects_dropped(void *engine);
```

effect 队列固定 8 条：`take_effects` 取走至多 `capacity` 条，剩余保留到
下次；队列满时保留已入队的较早条目、丢弃最新一条（不打乱 target 已见的
顺序），并计数；`nd698_engine_effects_dropped` 提供读取方，避免只写不读。
8 条远大于单请求的 effect 数，队列满属于实现缺陷，单测要注入超限并断言
计数。

target 侧替换（`stategrid_meter_entry.c`）：

- `stategrid_698_poll`：删掉 `fr_rx_698_entry` → `fr_gatekeeper_698_server`
  链，改成逐字节 `nd698_engine_feed`；`FRAME_READY` 时 `take_response` 到
  target 自己的 tx 缓冲（每次调用传入，不是 bind 字段），再写
  `link->out`；末尾 `tick(now)` 并把 effects 应用到 meter_base。
- `stategrid_698_send` / `stategrid_dl698_send`：删掉 `fr_tx_698_entry`，
  改成 `nd698_engine_report_poll(engine, now, out)`，长度为 0 表示本次无
  上报。
- `communication_channel_init`：分配 `nd698_engine_size()` 字节（
  `nd_malloc`），填 `nd698_engine_bind_t` 后 `nd698_engine_init`；端口表与
  ctx 从这里一次性绑定。
- 645 用同一形状：`nd645_engine_init/feed/tick/take_response`（§2.4）。

所有权：storage、scratch，以及 tx/report 帧缓冲都由 target 分配；tx/report
每次调用传入（不是 bind 字段）；引擎只写 span，不保存 span 指针；
take_response 在返回后不再引用 out。

### 2.2 698 模块图

```
feed(byte) ── nd698_frame_rx.step ── FRAME_OK ──> nd698_segment_rx
                                                      │ 完整 APDU
                                                      ▼
                                    nd698_request_parse → nd698_request_t
                                                      │ service switch
              ┌───────────────┬───────────────┬───────┴────────┐
              ▼               ▼               ▼                ▼
        nd698_session    nd698_security   nd698_object    nd698_record
        (effects)        (+esam)          (object port)   (record port)
              └───────────────┴───────┬───────┴────────────────┘
                                      ▼
                            nd698_response_build（单一出口）
                                      ▼
                            nd698_frame_tx.emit → tx_frame span

nd698_report_run ── report port（next/source/commit/poll/state/list/follow/
                    storage）── nd698_report_encode ── nd698_frame_tx
```

### 2.3 645 模块图

```
feed(byte) ── nd645_frame_rx.step ── FRAME_OK ──> nd645_rx_request_t
                                                      │
                                    nd645_request_route（ctrl switch）
                     ┌────────────────┬───────────────┴────────────┐
                     ▼                ▼                            ▼
              ND645_DISPATCH_OBJECT  FOLLOW                     ADDRESS
              nd_dl645_action_t      nd645_report             address reply
                     ▼
              object port（8 方法）── nd645_response_build
                     ▼
              nd645_frame_tx.emit → tx_frame span
```

### 2.4 645 引擎 API（target 唯一调用面）

```c
typedef enum {
    ND645_EFFECT_COMM_DISPLAY,   /* channel：IR/485 或 PLC 通信显示计时 */
    ND645_EFFECT_BACKLIGHT,      /* value=秒 */
    ND645_EFFECT_HANDLER_STORE   /* bytes[4]：0x14 handler code */
} nd645_effect_kind_t;

typedef struct {
    nd645_effect_kind_t kind;
    uint8_t channel;
    uint32_t value;
    uint8_t bytes[4];            /* HANDLER_STORE 内联，effect 自包含 */
} nd645_effect_t;

/* 冻结端口把 struct context_645_t 作为链路上下文传给 target；见 §3.7。
 * 引擎每请求填一次，只含 target mapper 读的字段。scratch 由 target
 * 提供（≥1200，旧 645 端口缓冲宽度），可与 698 引擎共用，见 §9.8。 */
typedef struct {
    nd_mut_span_t scratch;       /* 端口 tx 缓冲与响应暂存 */
    const nd_dl645_object_port_t *object_port;  void *object_ctx;
    void *meter;                  /* opaque product context */
    const uint8_t *tsa;
    uint8_t channel;
    nd645_follow_report_fn follow_report;  /* 0x91 后续上报块，可为 NULL */
    void *follow_ctx;
} nd645_engine_bind_t;

size_t nd645_engine_size(void);
void nd645_engine_init(void *storage, size_t size,
                       const nd645_engine_bind_t *bind);
nd645_engine_rx_t nd645_engine_feed(void *engine, uint8_t byte);
void nd645_engine_rx_reset(void *engine);
int  nd645_engine_take_response(void *engine, nd_mut_span_t out);
uint8_t nd645_engine_take_effects(void *engine, nd645_effect_t *effects,
                                  uint8_t capacity);
uint32_t nd645_engine_effects_dropped(void *engine);
```

`nd645_engine_rx_t` 只有 `NEED_MORE` / `FRAME_READY`（见 §9.8）：645 没有
698 的 HEADER_OK，重同步在引擎内部完成；`FRAME_READY` 表示消耗了一帧，
响应可能为空（静默）。effect 队列语义同 §2.1（固定 8 条，取不完保留，
满则丢弃最新并计数）。`PASSWORD_COUNT` 在落地时删除：密码计数与 IR 权限
是 target 策略，见 §9.8。

target 侧替换（`stategrid_meter_entry.c`）：

- `dispatch_645_rs4851`：保留 0x68/第 7 字节的 645/698 分流判断，把 `rx`
  的字节逐个 `nd645_engine_feed`；`FRAME_OK` 时 `take_response` 到 target
  的 tx 缓冲并写 `link->out`；末尾 `tick(now)`。
- `fr_rx_645_entry` / `fr_gatekeeper_645_server` 两个调用点（当前
  309/324-326 一带）删除；`rx645_view` 链路上下文由引擎内部状态取代。
- `communication_channel_init` 或 645 初始化处：`nd645_engine_size()` 分配、
  填 bind、`nd645_engine_init`；effects 由 target 应用
  （COMM_DISPLAY/BACKLIGHT/PASSWORD_COUNT/HANDLER_STORE）。

## 3. 数据形状

### 3.0 span 类型

```c
/* components/core/types/nd_span.h（中性，698/645 共用） */
typedef struct { const uint8_t *ptr; uint16_t len; } nd_span_t;
typedef struct { uint8_t *ptr; uint16_t cap; uint16_t len; } nd_mut_span_t;
```

- 只读数据（请求体、安全载荷、RCSD、上报源）用 `nd_span_t`。
- 出参（tx_frame、body、port out、scratch、report）用 `nd_mut_span_t`，
  写入前检查 `len < cap`。
- 端口头保持 `uint8_t * + capacity` 字段不变（sha 门），引擎调用时从
  `nd_mut_span_t` 取 ptr/cap 传入。
- 645 复用同一对中性类型，不定义 `nd645_span_t`。

### 3.1 698 帧 RX（enum 状态）

```c
typedef enum {
    ND698_RX_HEADER, ND698_RX_LEN_LO, ND698_RX_LEN_HI, ND698_RX_CTRL,
    ND698_RX_SA, ND698_RX_LA, ND698_RX_ADDR, ND698_RX_HCS_LO,
    ND698_RX_HCS_HI, ND698_RX_PAYLOAD, ND698_RX_FCS_LO,
    ND698_RX_FCS_HI, ND698_RX_TAIL
} nd698_rx_phase_t;

typedef enum {
    ND698_RX_ERR_NONE = 0, ND698_RX_ERR_START, ND698_RX_ERR_LENGTH,
    ND698_RX_ERR_CTRL, ND698_RX_ERR_HCS_LO, ND698_RX_ERR_HCS_HI,
    ND698_RX_ERR_SIZE, ND698_RX_ERR_FCS_LO, ND698_RX_ERR_FCS_HI,
    ND698_RX_ERR_TAIL, ND698_RX_ERR_PHASE
} nd698_rx_error_t;

typedef struct {
    nd698_rx_phase_t phase;
    nd698_rx_error_t err;
    uint16_t frame_len;
    uint8_t ctrl, sa, ca, la;
    uint8_t addr[6];
    uint8_t addr_len;
    uint16_t index;
    uint16_t crc_h, crc_f;
} nd698_rx_frame_t;

typedef enum { ND698_RX_NEED_MORE, ND698_RX_HEADER_OK,
               ND698_RX_FRAME_OK, ND698_RX_REJECT } nd698_rx_event_t;
nd698_rx_event_t nd698_frame_rx_step(nd698_rx_frame_t *rx, uint8_t byte);
```

`frame_len` 语义沿用线协议：0x68 之后的帧长度；拒绝阈值与 err 枚举在
§11 的兼容规则里固定，错误编号按枚举值一一对应旧 err_type。

### 3.2 698 帧 TX

```c
typedef enum { ND698_TX_FIRST, ND698_TX_MIDDLE, ND698_TX_LAST,
               ND698_TX_SINGLE } nd698_tx_segment_t;

typedef struct {
    nd_mut_span_t out;
    uint16_t length;
    uint16_t crc;
    uint8_t ctrl;
    uint8_t sa, ca;
    uint8_t addr[6];
    uint8_t addr_len;
    nd698_tx_segment_t segment;
    uint16_t segment_no;
} nd698_tx_frame_t;

void nd698_frame_tx_begin(nd698_tx_frame_t *tx, nd_mut_span_t out,
                          const nd698_engine_bind_t *bind, uint8_t ctrl);
int  nd698_frame_tx_apdu(nd698_tx_frame_t *tx, nd_span_t apdu);
int  nd698_frame_tx_finish(nd698_tx_frame_t *tx);
```

### 3.3 请求/响应值对象

```c
typedef struct {
    uint8_t ctrl;
    uint8_t sa;
    uint8_t ca;
    uint8_t la;
    uint8_t addr_len;
    uint8_t addr[6];
    uint8_t time_tag_valid;   /* 0/1/2，解析结果 */
} nd698_header_t;

typedef struct {
    nd698_header_t header;    /* 帧头解码值 */
    uint8_t service;
    uint8_t choice;
    uint8_t piid;
    uint8_t client_index;     /* 0 服务器，1 终端 */
    uint8_t channel;
    nd_span_t oads;           /* OAD 列表原文 */
    nd_span_t time_tag;       /* 11 字节或空 */
    uint8_t security_choice;
    uint8_t verification_choice;
    nd_span_t security_data;
} nd698_request_t;

typedef struct {
    uint8_t service;
    uint8_t piid;
    nd_mut_span_t body;       /* 响应体暂存 */
    uint16_t oad_count;
    nd698_status_t status;
    int dar;                  /* 只在写出时转换 */
} nd698_response_t;
```

请求对象由 `nd698_request_parse` 一次填好；handler 只读请求、写响应，
不再直接改 APDU 偏移。

### 3.4 会话

```c
typedef enum {
    ND698_SESSION_NONE, ND698_SESSION_CONNECTED, ND698_SESSION_SUSPENDED
} nd698_session_phase_t;

typedef struct {
    nd698_session_phase_t phase;
    uint8_t client_index;
    uint8_t channel;
    nd698_connect_t cfg;            /* 38 字节会话参数 */
    uint32_t connect_deadline;      /* 绝对秒；0 表示未设 */
    uint32_t esam_deadline;         /* 绝对秒；0 表示未设 */
    uint8_t rn[64];
    uint8_t rn_len;
} nd698_session_t;
```

deadline 归属：**session 存绝对 deadline，target 只传 now**（§7）。会话
状态变化不直接写 meter_base，改为返回 `nd698_effect_t`，target 应用。
effect 语义：CONNECT_SET = status true + 当前通道 + 超时计数清零；
CONNECT_DEADLINE = 写协商后的 connect 超时秒（总是发，含 clamp 后值）；
ESAM_DEADLINE = 写 ESAM 会话秒；CONNECT_CLEAR = status false + connect/esam
超时清零（RELEASE、SESSION_TIMEOUT）；CONNECT_REJECT = status false +
connect 超时清零、esam 保留（对称密钥协商失败，对齐旧
`__symmetry_process` 失败路径）；SESSION_TIMEOUT = 清状态；
PROGRAM_LIST_CLEAR = 清编程列表；TERM_AUTH_CLEAR = 终端认证超时清零；
CLIENT_ADDR_SET = 写客户机地址。没有 raw setter 式 effect；session 里不再
出现 `ND_RECORD_STORAGE_DISCARD`。effect sink 满时丢弃最新一条并计数。

### 3.5 安全

```c
typedef struct {
    uint8_t choice;           /* 明文/密文 */
    uint8_t verification;     /* SID_MAC/RN/RN_MAC/SID */
    nd_span_t data;           /* 安全载荷 */
    nd_span_t rn;
} nd698_security_t;
```

策略问题走 `nd_dl698_security_port_t`；芯片问题走
`nd_dl698_esam_port_t`（verify/encode/report_sign 三方法）。上报签名由
report 构建经 `esam_port->report_sign` 取得 4 字节 MAC；异常芯片映射为
`ff ff ff ff`，不调用端口。协议不做权限判断，也不碰芯片。

### 3.6 上报

```c
typedef struct {
    nd_dl698_report_kind_t kind;   /* 3011 start/end/normal */
    uint32_t oad;
    uint16_t record_index;
} nd698_report_job_t;

typedef struct {
    nd_span_t rcsd;
    nd_span_t record_package;
    uint32_t mask_2015;
    uint8_t follow;
} nd698_report_source_t;
```

`nd_dl698_report_port_t` 共 8 个方法（next/source/commit/poll/state/list/
follow/storage）。`state` 的 `CONFIRM_2015` 返回 1 表示清掉了 pending，
0 表示没有可确认数据；协议 ACK 在 0 时立即返回，跳过 PIID 与 EventOut
（旧 `fr_report.c:267-272`）。PIID 由 target 在 `EVENT_OUT` 时按是否
有确认发生自增一次，协议不存 PIID。

job/重试/列表状态归 target（现有 report port）；协议只做 3011/正常帧的
布局与编码，以及 3320 列表的线解析。

`nd_dl698_record_port_t` 有两个方法：`read`（记录包）与 `captures`
（RCSD count 0 的默认采集列表）。协议在解码时就调用 `captures`，让回显、
security deny 和 DAR 失败三条路径看到同一份展开列表；`read` 的
rcsd_n==0 内部扩展只作兜底。

### 3.7 645 请求与动作（不与端口撞名）

端口 `nd_dl645_object_port.h` 已有 `nd_dl645_action_t` 和
`nd_dl645_request_t`；新设计不定义第二套动作词汇表。

```c
/* wire 请求，改名避免与端口 DTO 冲突 */
typedef struct {
    uint8_t ctrl;
    uint8_t addr[6];
    uint8_t addr_kind;        /* 单地址/通配/广播 */
    nd_span_t di;
    nd_span_t data;           /* 已解扰 */
    uint8_t password[4];
    uint8_t handler[4];
} nd645_rx_request_t;

/* 控制码 switch 的输出：要么端口动作，要么 engine 自己处理 */
typedef enum {
    ND645_DISPATCH_OBJECT,    /* action 有效，调 object port */
    ND645_DISPATCH_FOLLOW,    /* 0x12 后续帧 */
    ND645_DISPATCH_ADDRESS,   /* 0x13 读地址 */
    ND645_DISPATCH_SILENT     /* 0x08 等无需应答 */
} nd645_dispatch_t;

typedef struct {
    nd645_dispatch_t dispatch;
    nd_dl645_action_t action;      /* 仅 OBJECT */
    nd645_rx_request_t rx;
} nd645_route_t;

nd645_route_t nd645_request_route(const nd645_rx_request_t *rx);
```

FOLLOW/ADDRESS/SILENT 不是 object port 动作，不进 `nd_dl645_action_t`。

冻结端口的函数签名是 `nd_dl645_action_fn(void *ctx,
struct context_645_t *link, const nd_dl645_request_t *req)`，target 的
mapper_645 会读 `link`。因此 `struct context_645_t` 作为**端口链路上下文**
保留，定义在 `nd645_types.h`，只含 target mapper 实际读的字段，不是引擎
状态：

```c
/* 冻结端口契约要求的链路上下文；引擎每请求填一次。 */
struct context_645_t {
    uint8_t channel;
    uint8_t SA;                 /* 地址匹配类型 */
    uint8_t ctrl;               /* 控制码 */
    uint8_t password[4];        /* 本条命令的密码 */
    uint16_t apdu_rx_len;       /* 本条 APDU 长度 */
    uint8_t first_segment_MaxLen;
    uint8_t follow_segment_MaxLen;
};
```

这是唯一的命名例外：端口头 sha 冻结，类型名不能改；它不是旧引擎上下文，
字段集由 target 的实际读取决定，多余字段不保留。

698 侧对应地把 `struct connect_request_t` 改名 `nd698_connect_t`（38 字节
连接 DTO），在 `nd698_types.h` 定义；target 的 `cfg_connect`/`default_connect`
绑定在 S2 机械改名（字段与字节序不变）。

### 3.8 端口字段来源

保留端口头的每个字段在新管线中的来源：

| 端口/字段 | 新来源 |
|---|---|
| object req.oad | 请求 OAD（GET/SET/ACTION 的目标） |
| object req.oid | `oad >> 16`，派生 |
| object req.data/data_len | SET/ACTION 请求体 span；GET 为 NULL/0 |
| object req.access | service switch 的 GET/SET/ACTION case |
| object req.selector | 恒 0（对象 GET 无 RSD；字段保留，命名规则 `object_selector_zero`） |
| object req.channel | engine bind 的 channel |
| object req.sa/ca | `request.header.sa/ca` |
| object req.security_choice/verification_choice | 安全层解析结果 |
| object req.time_tag_valid/time_tag | `request.header.time_tag_valid`（0/1/2）与 `request.time_tag` span |
| object req.no_context | 仅 ACTION-then-GET 的合成 GET 置 1（规则 `then_get_no_context`），其余 0 |
| object rsp.data/capacity | 响应缓冲 span 的 ptr/cap |
| object rsp.length/dar/no_reply | 端口返回值 |
| record req.oad | 请求 OAD |
| record req.selector/mode/last_no/start/end/interval/interval_special | RSD 结构解码结果 |
| record req.rcsd/rcsd_n | RCSD 结构解码结果 |
| record req.out/capacity | 响应缓冲 span |
| record rsp.length/dar | 端口返回值 |
| report job.kind/oad/record_index | 3011/正常上报的 source 选择 |
| report query.get_data/skip_3011_start | 引擎上报循环状态 |
| report source.* | 列表/记录包/2015 掩码，来自 target 策略与 record port |
| security access.oad/cmd | 对象 dispatcher 的请求 OAD 与动作 |
| security access.security_choice/verification_choice | 已解析的安全字段 |
| security access.client_index/channel_is_ir | CA 与 bind.channel |
| security access.scratch | engine scratch span |
| security req.* | wire choice 解码 + 帧头 + 载荷首字节 |
| esam verify.sid/attach/rn/mac | 安全层按 choice 解码的值与长度 |
| esam verify.out/mac_out/rn_store | engine 各 span |
| connect password.password | 机制 visible-string 解码值；client/channel 来自会话 |
| connect symmetry.body | CONNECT 38 字节体中 version 之后的 span |
| connect symmetry.rn_out | engine scratch（RN/MAC 写回） |
| connect info.info | 预填 CONNECT 体的 scratch；timeout 出参 |
| 645 req.action | `nd645_route_t.action`（来自 ctrl switch） |
| 645 req.rx/rx_len | 本帧 APDU span；偏移按动作（规则 `645_rx_offset_quirk`） |
| 645 req.tx | engine scratch 的响应缓冲 |
| 645 req.tx_len | 8-bit 契约（规则 `645_tx_len_u8`），端口写入后引擎读回 |
| 645 req.channel | engine bind 的 channel |
| context_645_t.channel/SA/ctrl/password/apdu_rx_len/first·follow_segment_MaxLen | 引擎每请求填的链路上下文（§3.7） |

### 3.9 公共 target 表面（转发头，无双份定义）

从 S2 起，`fr_698.h` 只保留：

```c
#ifndef FR_698_H
#define FR_698_H
#include "nd698_types.h"
#endif
```

所以 S2–S6 期间 DAR/TYPE/OAD/SA 宏只有 `nd698_types.h` 一份定义；S7 删除
转发头并替换 include 路径。`nd698_types.h` 对每个宏值加
`_Static_assert`（DAR 码、TYPE 标签、SA 类型位）或等价的 checker，防止
迁移漂移。645 同理：`fr_645_context.h` 从 S3 起只转发 `nd645_types.h`。

include 点清单（S4/S7 一次替换；协议内部用户在 S2/S3 随旧文件删除，
这里列的是 target 与测试的存量）：

- `fr_698.h`（43 个 target + 3 个测试）：
  - `targets/metering/stategrid_single/app/`：`adapters/fr_645_report.c`、
    `apps/app_meter_base_entry.c`、`display_data_adapter.c`、
    `dl698_object_port.c`、`freeze_data_adapter.c`、`metering/runstatus.c`、
    `relay_control_adapter.c`、`stategrid_context.h`、
    `stategrid_meter_entry.c`、`tariff/legacy/touFee.c`。
  - `mapper_645/`：`ctl_01_.c`、`ctl_03_SafeAuthen.c`、`ctl_04_.c`、
    `ctl_11_read03.c`、`ctl_11_read05.c`。
  - `mapper_698/`：`factory_cfg.c`、`mapper_698.c`、
    `map_698_action/{action_2_Variable, action_3_Event,
    action_4_Parameter, action_5_Frozen, action_8_Control,
    action_f_Other}.c`、
    `map_698_get/{get_0_Energy, get_1_Demand, get_2_Variable,
    get_3_Event, get_4_Parameter, get_5_Frozen, get_6_Collection,
    get_7_Aggregate, get_8_Control, get_e_Monitor, get_f_Other}.c`、
    `map_698_record/{record_sel_0, record_sel_11}.c`、
    `map_698_set/{set_2_Variable, set_3_Event, set_4_Parameter,
    set_5_Frozen, set_8_Control, set_f_Other}.c`。
  - `security/fr_698_esam.c`；`tests/unit/{test_dl698_object_port.c,
    test_dl698_security_mode.c, test_event_data_port.c}`。
- `fr_698_esam.h`（7 个 target + 4 个测试）：`app/driver_entry.c`、
  `mapper_645/ctl_03_SafeAuthen.c`、`mapper_698/{action_f_Other.c,
  get_4_Parameter.c, get_f_Other.c}`、`security/{esam_pro.c,
  fr_698_esam.c}`；`tests/unit/{test_dl698_security_mode.c,
  test_fr_698_connect_len.c, test_fr_698_get_len.c,
  test_fr_698_set_len.c}`。
- `fr_645_context.h`（11 个 target + 5 个测试）：
  `app/adapters/fr_645_report.c`、`app/stategrid_meter_entry.c`、
  `mapper_645/{ctl_01_.c, ctl_03_SafeAuthen.c, ctl_04_.c, ctl_11_read.c,
  ctl_11_read05.c, ctl_14_write.c, ctl_other.c, upgrade_645_97.c,
  upgrade_645_97.h}`；`tests/unit/{test_dl645_object_port_mapping.c,
  test_dl645_object_port_root.c, test_fr_645_matcher.c,
  test_fr_645_pack.c, test_protocol_corpus.c}`。

以上两种 include 写法（裸文件名与 repo 相对路径）都出现过；迁移时一并
改成 `nd698_types.h` / `nd645_types.h`。`stategrid_context.h` 的传递
包含会在 S4 断开，使用它的 app 文件同时列入上面的直接清单。

## 4. 状态机与事件/效果

### 4.1 698 RX 相位机

| 相位 | 输入 | 检查/效果 | 事件 |
|---|---|---|---|
| ND698_RX_HEADER | 0x68 | 复位 CRC | NEED_MORE |
| ND698_RX_LEN_LO/HI | 长度 | len<11 → ERR_LENGTH | NEED_MORE/REJECT |
| ND698_RX_CTRL | 控制字 | FC_CODE 1/3 → ERR_CTRL | NEED_MORE/REJECT |
| ND698_RX_SA/LA/ADDR | 地址 | 按 SA 长度收齐 | NEED_MORE |
| ND698_RX_HCS_LO/HI | 头 CRC | 比较 | HEADER_OK/REJECT |
| ND698_RX_PAYLOAD | 数据 | 长度=frame_len-11-SA_LEN；>2048 | NEED_MORE/REJECT |
| ND698_RX_FCS_LO/HI | 帧 CRC | 比较 | NEED_MORE/REJECT |
| ND698_RX_TAIL | 0x16 | 比较 | FRAME_OK/REJECT |

拒绝统一由 `rx_reject(nd698_rx_error_t)` 产生：复位相位、累计错误、返回
REJECT；错误枚举值对应 §11 的旧 err_type。

### 4.2 分段

RX：NEED_FIELD → HAVE_FIELD → FIRST/MIDDLE/LAST → 重组/确认/丢弃
（乱序清块、末段截断、超长丢弃）。TX：IDLE → FIRST → MIDDLE → LAST，
每段带 2 字节段号，确认帧推进段号。

### 4.3 请求管线

相位：FRAME_CHECK → HEADER_PARSE → SECURITY_UNWRAP → SERVICE_SWITCH →
HANDLER → RESPONSE_BUILD → SEND。每相位一个函数，输入/输出是
`nd698_request_t`/`nd698_response_t` 或事件枚举；管线不共享局部变量。

### 4.4 会话

NONE --CONNECT--> CONNECTED --RELEASE--> NONE；CONNECTED
--MAC_SUSPEND--> SUSPENDED --RESET/TIMEOUT--> NONE。会话动作返回
`nd698_effect_t`：CONNECT_SET/CLEAR、CONNECT_DEADLINE、ESAM_DEADLINE、
SESSION_TIMEOUT（tick 到 deadline 时产生）、PROGRAM_LIST_CLEAR、
TERM_AUTH_CLEAR、CLIENT_ADDR_SET；target 在 `take_effects` 后逐条应用，
协议不写 meter_base 状态。

target 驱动的断开走 `nd698_engine_disconnect(client, channel)`：client>1
或 channel>3 返回 -1；产生 CONNECT_CLEAR；若同通道另一 client 未连接再
产生 PROGRAM_LIST_CLEAR；session 的 client/channel 匹配时清
phase/deadline。旧 `fr_handle_disconnect_all_channel` 由 target 遍历各
link 调用本 API 实现。

### 4.5 上报

IDLE → NEXT_JOB → BUILD → SEND → WAIT_ACK → COMMIT，失败回
RETRY_WAIT；3011 开始/结束与正常上报共用同一个 job/编码入口。

### 4.6 645（命名相位，不用数字 step）

```c
typedef enum {
    ND645_RX_START, ND645_RX_ADDR, ND645_RX_START2, ND645_RX_CTRL,
    ND645_RX_LEN_LO, ND645_RX_LEN_HI, ND645_RX_DATA, ND645_RX_CS,
    ND645_RX_END
} nd645_rx_phase_t;
```

0xFA 长帧在 LEN_LO/HI 收 2 字节；0x12 后续帧进入 follow 状态机；0x11
按最大帧长分段。

## 5. 所有权与缓冲

协议不分配。target 在组合根一次性绑定 `nd698_engine_bind_t`（§2.1）：
bind 只含 scratch；tx_frame/report 是 target 自己的缓冲，每次
take_response/report_poll 传入；端口 out/mac/rn 缓冲也都是调用者 span。

- 每个写入点显式检查 cap；溢出返回 typed error，不写半帧。
- 端口只写调用者 span，不保存指针。
- 无静态可写；const 表 static const；协议只持 port 表指针和不透明 ctx。
- 旧 `ctx->apdu_cache` 多用途暂存拆成显式 scratch/report 两个 span。

## 6. 统一错误模型

```c
typedef enum {
    ND698_OK, ND698_NEED_MORE, ND698_SILENT, ND698_REJECT, ND698_PORT_ERROR
} nd698_status_t;

typedef struct { nd698_status_t status; int dar; } nd698_result_t;
```

内部只用 status；dar 只在响应构建器转换一次。端口返回语义结果
（ALLOW/DENY_*），协议映射 DAR。645 用 `nd645_status_t` + error byte；
0x08 无需应答为 SILENT。不再用负 DAR 或 `return -1` 表示多种错误。

## 7. 时基

- 管线入口显式带 `uint32_t now_seconds`（target 从 RTC 提供）。
- 时标解析与有效性只有 `nd698_time_tag_check` 一处：0/1/2 三态、有效
  位置、无效时标单字节 0 的响应，都在这里。
- session 存绝对 deadline；`tick(now)` 比较并产生
  `ND698_EFFECT_SESSION_TIMEOUT`；target 只传 now，不存剩余时间。重试
  deadline 同样由报告端口/target 策略存，协议传 now。
- 645 校时仍走 object port 的 other 动作。

## 8. 显式分派

- 698 service：CONNECT/RELEASE/GET/SET/ACTION/SECURITY/REPORT 的 switch，
  每 case 一个 handler；未知 service 单一错误出口。
- GET choice、SET/ACTION choice、OAD 类、645 ctrl、report kind 都是显式
  switch；没有 `Func_*[]` 表、没有宏生成的枚举/表。
- 645 ctrl switch 产出 `nd645_route_t`：端口动作或 engine 动作，见 §3.7。
- 所有 handler 返回 `nd698_result_t`；管线决定是否发送。

## 9. 旧文件删除清单、新文件集与阶段接缝

### 9.1 删除（698）

- 实现：`fr_698_engine.c/frame/segment/get/set/gatekeeper/connect/
  security/client/esam_flow/esam_input/esam_encode/axdr/report/
  report_frames`、`report_encoder.c`、`report_list.c`、
  `security_encoder.c`、`dl698_time.c`、`parameter_port.c`。
- 头：`fr_698.h`、`fr_698_context.h`、`fr_698_internal.h`、
  `fr_698_esam.h`、`fr_698_esam_flow.h`、`fr_698_esam_input.h`、
  `fr_698_esam_encode.h`、`fr_698_message.h`、`legacy_message.h`
  （零引用）、`fr_report*.h`、`security_encoder.h`、`report_encoder.h`、
  `report_list.h`、`dl698_time.h`、`parameter_port.h`（枚举/长度并入
  nd698_types.h）。
- 冻结 codec：`fr_axdr_codec.c/.h` 在 **S2** 改名 `nd698_axdr_codec.c/.h`；
  CBMC harness、check_formal.sh、formal 文档、conversion baseline 同一
  提交；属性数 324 不变。不用转发头。

### 9.2 删除（645）

`fr_645.c`、`fr_645_matcher.c`、`fr_645_pack.c`、`fr_645_addr.c`、
`fr_645_data.c`、`fr_645_password.c`、`fr_645_message.h` 及对应头。
`struct context_645_t` 不删除，按 §3.7 收窄为端口链路上下文并移入
`nd645_types.h`。三个 target 依赖的头不做删除：`645id_table.h` 与
`ctl_other.h` 移入 `targets/metering/stategrid_single/mapper_645/`，`fr_645_report.h`
移入 `targets/metering/stategrid_single/app/adapters/`（常量并入 `nd645_types.h`）。
`fr_645_context.h` 变为 `nd645_types.h` 的转发头，S4 删除。

### 9.3 新文件集（698）

| 文件 | 职责 |
|---|---|
| `nd698_types.h` | span 引用、DAR、A-XDR 标签、OAD 宏、SA、连接 DTO、公共 target 表面 |
| `nd698_axdr_codec.c/.h` | 冻结 A-XDR 长度/跳过 codec（CBMC 324） |
| `nd698_axdr.c/.h` | 结构解码、RSD/RCSD 选择器解释、时间标记 |
| `nd698_time.c/.h` | 时标字段校验与换算（旧 `dl698_time.c` 逐函数重命名） |
| `nd698_frame.c/.h` | RX 相位机 + TX 构建器 |
| `nd698_segment.c/.h` | RX 重组 + TX 分段 |
| `nd698_request.c/.h` | 头解析、请求值对象、service switch |
| `nd698_object.c/.h` | GET/SET/ACTION 对象步行与 object port |
| `nd698_record.c/.h` | 记录 GET 选择/容量/record port |
| `nd698_session.c/.h` | CONNECT/RELEASE、会话状态、deadline、effects |
| `nd698_security.c/.h` | SECURITY-Request/Response 线层 + security port |
| `nd698_esam.c/.h` | ESAM port 调用与 security encode 线尾 |
| `nd698_report.c/.h` | 3011/正常帧布局、3320 列表线、report port 驱动 |
| `nd698_engine.c/.h` | 引擎 API（§2.1）与模块组合 |

### 9.4 新文件集（645）

| 文件 | 职责 |
|---|---|
| `nd645_types.h` | 645 常量、DI 类型、错误字节、公共 target 表面 |
| `nd645_frame.c/.h` | RX 相位机 + TX 打包、地址匹配 |
| `nd645_request.c/.h` | 控制码→route、密码/地址/DI 解析 |
| `nd645_command.c/.h` | 8 个 object port 动作的调用与响应 |
| `nd645_report.c/.h` | 0x12 后续帧、0x11 分段与 follow 状态 |
| `nd645_engine.c/.h` | 引擎 API 与组合 |

端口头保留（record 含 read/captures 两方法）：`nd_dl698_object_port.h`、`nd_dl698_record_port.h`、
`nd_dl698_report_port.h`、`nd_dl698_security_port.h`、
`nd_dl698_esam_port.h`；S2 新增
`nd_dl698_connect_security_port.h`（CONNECT 的密码/对称/ESAM 会话信息，
3 方法、status 枚举、无 ctx），从 S2 起冻结。target 实现不动（含
`security_mode_map.c`、`dl698_security_port.c`、各 adapter）。

### 9.5 阶段接缝

逐模块替换的接缝不成立：旧 session/security/record 共享
`context_698_t` 和旧 frame 内部 API（`fr_pack_698_check`、
`fr_timetag_check`、`fr_segments_handle`、`fr_timeTag_optional` 等），
S2 删旧帧后旧 gatekeeper 无法链接；任何 bridge 都要复刻整套旧内部 API，
等于第二套引擎。因此阶段改为垂直替换，无 bridge：

- S1 设计评审通过（本文）。
- S2 **整个 698**：新文件集全部落地（含 codec 改名与 formal 同步），物理
  删除全部旧 698 文件，target 切到 §2.1 引擎 API；跑完整 oracle。
- S3 **整个 645**：同上。
- S4 收尾：公共头 include 迁移（§3.9）、EWP/product/tests/baseline、最终
  全量 oracle。

每阶段必须物理删除对应旧文件，不能两个实现同时链接。中间桥不采用：
若评审坚持，唯一允许的是命名临时文件 `nd698_legacy_bridge.c`，且必须在
**S2 结束时删除**（垂直替换没有“等 S3”的理由）；本文不建议使用。

### 9.6 S2 文件级落地顺序

S2 同一阶段内按依赖顺序写、最后一次性删旧文件并切换：

1. `nd698_types.h`（含 `nd_span.h` 引用、DAR/TYPE/OAD/SA、`nd698_connect_t`
   连接 DTO）。
2. `nd698_axdr_codec.c/.h` 改名（formal/check_formal/conversion baseline
   同提交，CBMC 324 重跑）。
3. `nd698_axdr.c`（结构解码 + 选择器）。
4. `nd698_frame.c`、`nd698_segment.c`、`nd698_time.c`。
5. `nd698_request.c`（头解析 + service switch）。
6. `nd698_object.c`、`nd698_record.c`。
7. `nd698_session.c`、`nd698_security.c`、`nd698_esam.c`。
8. `nd698_report.c`。
9. `nd698_engine.c`（API + 组合）+ target `entry.c` 切换 + 公共头转发。
10. 物理删除 §9.1 全部旧文件；跑完整 oracle，报 diff 与 oracle 数字。

S3 用同样的顺序写 `nd645_*`（types → frame → request → command → report →
engine → target 切换 → 删旧文件）。8643ae4b 保留做 diff 对照。

### 9.7 target 引用的旧 698 符号归属

S2 删除旧文件前，`targets/` 对这些旧符号的引用必须为 0（零残留检查）。

| 旧符号 | 新归属 | 调用点 | 规则/测试 |
|---|---|---|---|
| `fr_rx_698_entry` / `fr_gatekeeper_698_server` / `fr_tx_698_entry` | `nd698_engine_feed` / `take_response` / `report_poll` | `stategrid_meter_entry.c` | §2.1 |
| `fr_handle_disconnect2` | `nd698_engine_disconnect` | `mapper_698.c`、`map_698_action/action_f_Other.c` | `disconnect_channel_scope` 单测 |
| `fr_handle_disconnect_all_channel` | target 遍历 link 调 `nd698_engine_disconnect` | `mapper_698.c`、`action_f_Other.c` | 同上 |
| `active_report_handle` | `nd698_engine_report_poll` | `app_meter_base_entry.c` | §2.1 |
| `report_2015state_judge` | target 2015 状态适配器（report port） | `events/gs_record.h`、`event_data_adapter.c`、`metering_energy_adapter.h` | §3.6 |
| `report_2015state_update` | 同上 | `relay_control_adapter.c` | §3.6 |
| `report_3320list_add` / `2015state_clear` | target 列表状态；3320 线编码/解析留在 `nd698_report` | `event_data_adapter.c` | §3.6 |
| `report_3320list_confirmed` | 同上 | `adapters/fr_645_report.c` | §3.6 |
| `report_3320list_confirmed_All_channel` | target 遍历 link 实现 | `action_3_Event.c`、`set_3_Event.c` | §3.6 |
| `EventOut_698_check` | target 事件上报适配器（report port） | `fr_645_report.c`、`gs_record.h`、`mapper_698.c`、`action_2_Variable.c`、`set_2_Variable.c`、`set_3_Event.c`、`set_4_Parameter.c` | §3.6 |
| `fr_698_current_connect_status_get` | target 读 `nd_mb_get_connect_status` | `runstatus.c`、`mapper_698.c`、`action_8_Control.c`、`get_f_Other.c`、`security/fr_698_esam.c` | 无协议符号 |
| `fr_698_current_esam_timeout_get` | target 读 `nd_mb_get_esam_connect_timeout` | `get_f_Other.c` | 无协议符号 |
| `fr_698_get_logic_name` | target OAD helper | `get_0_Energy.c`、`get_1_Demand.c`、`get_2_Variable.c`、`get_3_Event.c`、`get_4_Parameter.c`、`get_5_Frozen.c`、`get_8_Control.c`、`get_f_Other.c` | 无协议符号 |
| `get_default_connect_para` | `nd698_session_default_config` 或 target 存储值 | `map_698_get/get_4_Parameter.c` | §3.4 |
| `get_interval_basic_value` | **target/domain helper**（645 mapper 的 interval 计算，不跨到 698 协议）；698 内部如仍需用，留在 `nd698_axdr` 改名 | `mapper_645/ctl_11_read05.c` | 单测 |

映射表落地时同步 `check:product-callers` 与 `ci_matrix.py` 的 target 构建，
确认删除旧文件后 target 无未定义引用。

### 9.8 S3 落地偏差（实现记录）

S3 按 §9.4 写 `nd645_types/frame/request/command/report/engine`，旧文件物理
删除。与计划的差异及理由：

1. **IR 权限与密码计数留在 target**。它们读 `metertype`、`infrared_auth_timeout`、
   `factor_mode`、`Pass02/04Err_Cnt` 和 EEPROM 密码块，且被 target mapper 在
   逐 DI 循环内调用（`ctl_11_read.c` 的 `Comm_Read`、`ctl_other.c` 的 clear /
   remote 路径）。收窄后的 `context_645_t`（§3.7）不含这些数据，因此按
   “消费者定接口”迁到 `targets/metering/stategrid_single/mapper_645/dl645_policy.c`：
   `nd645_ir_chl_check`、`nd645_cmp_password`。`PASSWORD_COUNT` effect 随之
   删除；`HANDLER_STORE` 仍由引擎在 0x14 帧上产生。
2. **副作用/显示计时按 effect 交给 target**：`COMM_DISPLAY` 每帧一条，
   `BACKLIGHT` 仅 IR 通道（值=2×list_num×keep_sec），target 写 meter_base。
   旧 `fr_pack_645_check` 的 mbase 门是死代码（`0 == mvalid?1:-1` 恒假），
   不迁移；mbase 有效性由 handler 自己的 `nd_mb_valid` 检查。
3. **follow 窗口移入引擎存储**（`ND645_FOLLOW_WINDOW_MAX`=260，前缀 4 字节
   放 0x12 回显的标识）。协议 scratch（1200，旧 `apdu_tx` 宽度）由此可与三个
   698 引擎共用：组合根在单线程 poll 循环里串行调用两个协议，引擎不跨请求
   持有 scratch。这是本产品 32 KiB RAM 下唯一可行的分配；共用一个 scratch
   与三个 698 link 已有做法一致。target 的 645 线帧缓冲复用 `dl698_tx`。
4. **RX 事件只有 NEED_MORE / FRAME_READY**：旧 filter 的“失败回卷 rd、成功
   丢弃前导垃圾”语义由引擎内部“丢弃首字节后重解析”复现；target 在扫描结束
   仍无帧时调 `nd645_engine_rx_reset` 并保留队列字节。`FRAME_READY` 表示
   “消耗了一帧”，响应可为空。
5. **无 `tick`**：645 没有会话/超时状态，时间语义全在 meter_base 与 handler。
6. **TX 地址恒为表地址**：旧 packer 的 `ctrl==0x08→0x99`、`0x13→0xAA` 分支
   以响应 ctrl 比较，而响应 ctrl 必然带 0x80，分支不可达；新 packer 直接用
   `bind.tsa`。
7. **0xFA 解扰偏移是旧行为**：旧 gatekeeper 对所有 ctrl 都从帧偏移 10 起解扰
   `data_len` 字节，长帧因此把长度高字节一并解扰、最后一个数据字节保持加扰。
   `nd645_request_decode` 原样保留，由单测钉住。
8. **错段号应答保留旧字节**：0x12 段号不符时回 `ctrl|0xC0` + 1 字节（取自
   follow 窗口当前 rd 处）；旧代码额外写 `apdu_tx[0]=0x34` 只在 rd==0 时可见，
   窗口保证 rd≥4，故不迁移。
9. **0x14 记录触发移到 target**：`dl645_object_port.c` 的 `write_di` 在
   `Comm_Write` 返回 0 后调用 `nd_record_storage_trigger_645_record` 并
   DISCARD；旧栈的两个分支在端口里合成一处，丢弃总数 3→2。
10. **`report_push_data_judge` 改为纯函数**：target 侧签名去掉 `context_645_t`
    与死分支，只保留 MeterRunWord 位与待上报状态字检查；引擎仅在非分段
    0x91 响应后调用它，并保证剩余容量 ≥110（状态块上界）。

### 9.9 边界修复 wave（2026-12-03，fix/698-bounds）

OCR 收工评审确认的三条发现中，#1 和 #2 在本 wave 用运行证明修复；#3 只把
过时注释改为产品阻塞说明，不动实现。

1. **698 地址缓冲上界**。`nd698_rx_frame_t`/`nd698_tx_frame_t` 的
   `addr[6]` 扩到 `addr[16]`：SA 长度半字节最大 15，地址阶段写
   `addr_len+1` 字节。RX 在 SA 阶段检查 `frame_len < 11 + addr_len` 即按
   `ND698_RX_ERR_LENGTH` 拒绝（L 从长度字段起算，空载荷需 11+addr_len；
   旧代码在 PAYLOAD 用无符号减法下溢）。TX 拒绝 `addr_len > 16`。
   两个 `_Static_assert` 把 SA 半字节上界绑到缓冲容量，engine 内
   `rx.addr` 与 `request.header.addr` 的整块 memcpy 由断言钉住长度相等。
2. **security_wrap 头部容量**。`header[4]` 改为 `header[2 + 3]`：A-XDR
   长度形式最多 3 字节（0x82 + 2 字节长度），`protected_len >= 256` 时旧
   数组被写越界 1 字节。响应容量检查保留。由于 `esam_verify` 仍是返回
   -1 的产品阻塞桩，公开管线到不了 wrap；测试用 `#include nd698_engine.c`
   的 harness 直接调 static `security_wrap`，fake ESAM encode 返回 256 与
   65535 两种长度。`dl698_esam_port.c` 的注释改为明确的产品阻塞说明
   （端口已有 `data/data_len`，缺的是芯片 verify 实现与
   ESAM/HIL 证据）。
3. **有意行为偏离与基线可比性**。合法帧的字节行为不变：语料 224 对
   /2,169 个非 trace 工件 0 差异。偏离仅发生在旧代码会写越界或下溢的
   畸形帧上（SA 半字节 >5 且 L 不足，或 TX 地址 >6 字节）：旧代码可能
   接受、错位或破坏相邻字段，新代码统一拒绝且不回响应。这类帧不在
   8643ae4b 语料里，故基线对比不可覆盖该分支；由单测红→绿和验收用例
   ACC-698-021 钉住（修复前 sim-san 在 `nd698_frame.c:96` UBSan 中止，
   修复后该用例 clean）。**这是安全性修复，不承诺对畸形帧保持旧行为。**
4. **RAM 预算**。698 引擎 ARM 存储上界 4672→4676（Cortex-M0 实测
   `sizeof`），host 保持 4992（实测恰为 4992）；645 引擎 ARM 上界
   1536→1512（实测），以吸收 698 地址缓冲的 3×12 字节且保住 32 KiB
   链接。ARM 产品链接 233 objects / 340,664 bytes，比 495ffddc 少 16
   字节；`_Static_assert` 与 `check:user-alloc` 继续把关。

## 10. 分阶段落地与证据

S2 开始前：按 §9.6 给出文件级落地顺序（已列）。
S2 结束后：报 `git diff 8643ae4b..S2` 的统计和完整 oracle 数字。
S2 的实测语料：222 run/2,373 工件、0 非 trace 差异、114 验收 clean、
stack 峰值 3,800、CBMC 324；BOOT-002 的 fail-closed 循环随 boot malloc
49→45 少 4 次（226→222 run），差额记入 S2 报告。S3/S4 的每阶段证据：
同一口径、114 验收 clean、stack ≤3,928、CBMC 324、对象端口 sha 不变、
checker 全绿；新模块
补单测（期望值来自本文与验收矩阵）。S2 的 oracle 已包含 codec 改名后的
CBMC 324（formal 文档/check_formal.sh/conversion baseline 同一提交）；
S4 只做公共头迁移与清理。8643ae4b 保留做 diff 检查点，不回滚。

S3 的实测语料（vs 8643ae4b，按 case 内 run 顺序配对）：224 对/2,393 工件、
0 非 trace 差异；ACC-BOOT-002 51→49 run（S3 boot malloc 47 vs 基线 49，多
出的一个 645 engine 分配与一个 add_block 记账），配对区间内有 2 个
fail-malloc 点因分配序列前移多一行 `eeprom-used` trace；stack 峰值 3,864。
host 173/173（含 114 clean）、strict 173/173、analyzer/sim-san 绿、ARM
233 objects/340,680 bytes、CBMC 324、checker 全绿、端口 sha 不变
（645 对象端口 cec28320）。

边界修复 wave（fix/698-bounds，基于 495ffddc）的实测：语料仍 114 个共享
case、224 对/2,169 个非 trace 工件、0 差异，旧基线 ACC-BOOT-002 的 2 个
trace 差异不变；新增验收 ACC-698-021（畸形 SA 长度帧）只在修复树存在，
故不计入配对。host 174/174（含 115 验收 clean）、strict 172/172、
sim-san 2/2 且 115/115 clean、analyzer 绿、conversion 26 warn/8 groups、
stack 峰值 3,864（上限 3,928，未增长）、ARM 233/340,664、formal 全绿且
698 A-XDR harness 的 324 属性 pin 未变。红→绿运行证据：修复前 UBSan
`nd698_frame.c:96`（RX 地址写）与 `:183`（TX 地址拷）、ASan
`axdr_len_encode` 经 `security_wrap`（`nd698_engine.c:210`）栈溢出；
修复后对应单测与 harness 全绿。运行工件属临时证据，保留在交付报告
约定的临时构建目录，清理前可供复核。

## 11. Legacy 怪行为映射

保留的行为写成命名兼容规则，每条有单测；其余由语料钉住。

| 规则名 | 旧行为 | 新设计位置 |
|---|---|---|
| `rx_min_len_11` | 长度 <11 拒绝，err=2 | frame RX LEN_HI |
| `rx_ctrl_fc_1_3` | FC_CODE 只收 1/3，err=3 | frame RX CTRL |
| `rx_hcs_fcs_x25` | CRC-16/X-25；HCS 覆盖到 CA，FCS 全帧 | frame RX/TX |
| `rx_payload_len` | 载荷长=frame_len-11-SA_LEN，>2048 拒绝 | frame RX PAYLOAD |
| `rx_err_codes` | err 编号 1..10 与 err_n 累计 | frame RX `rx_reject` |
| `rx_tail_16` | 尾 0x16，否则 err=9（不累计 err_n） | frame RX TAIL |
| `tx_preamble_fe` | 4×0xFE 前导 | frame TX begin |
| `tx_scrambler_33` | TX 按标志 +0x33，RX -0x33 | frame TX/RX |
| `seg_rx_order` | first/middle/last、乱序清块、末段截断 | segment RX |
| `seg_confirm_3fff` | 确认段号 &=0x3fff 后回发 2 字节 | segment RX |
| `connect_reject_wildcard_sa` | 通配地址 CONNECT 拒绝 | session CONNECT |
| `connect_len_defer` | 机制非 visible-string 时 FRM_LEN_DEFER | request prescan |
| `connect_timeout_clamp` | ESAM 会话超时与配置取小，回写响应槽 | session CONNECT |
| `connect_null_others_err` | NullSecurity 回 OTHERS_ERR | session 机制 switch |
| `connect_signature_unsupported` | 签名回 SIGNATURE_ERR | session 机制 switch |
| `connect_password_port` | 解码密码 span 交 target 比对参数块；BAD_PASSWORD → 旧 PASSWORD_ERR 响应路径 | session 机制 switch + connect port |
| `connect_symmetry_port` | consult 把 RN/MAC 写调用者缓冲；会话固定 rn_len 64/48、MAC 4 字节；NO_KEY → 旧 SYMMETRIC_DECODE_ERR 路径 | session 机制 switch + connect port |
| `connect_esam_info_port` | info 缓冲预填 CONNECT 体，target 读 ESAM 后返回 60×值；ESAM_INFO_ERROR 时**用缓冲首 4 字节**（旧“忽略返回”路径），不回退 timeout 0 | session connect + connect port |
| `connect_status_dar` | status 枚举统一映射：OK→成功、BAD_PASSWORD→PASSWORD_ERR、NO_KEY→SYMMETRIC_DECODE_ERR、ESAM_INFO_ERROR→沿用 info 缓冲的 timeout | session 机制 switch |
| `disconnect_channel_scope` | `nd698_engine_disconnect`：client>1 或 channel>3 返回 -1；CONNECT_CLEAR；同通道另一 client 未连接才 PROGRAM_LIST_CLEAR；匹配 session 清 phase/deadline；All_channel 由 target 遍历 link | session disconnect 单测 |
| `action_then_get_deny_quirk` | 安全失败写外层 p[offset]=0 | object ACTION-then-GET |
| `then_get_no_context` | 合成 GET 置 no_context=1 | object 请求构造 |
| `object_selector_zero` | object 请求 selector 恒 0 | object 请求构造 |
| `record_deny_rcsd_echo` | 安全拒绝前回显 RCSD 0 占位 | record GET |
| `record_rsd_fail_double_zero` | RSD 失败先写 0 再 DAR | record GET |
| `record_type_mismatch` | rsd_ret==0 → TYPE_NOT_MATCH（rcsd 已解） | record GET |
| `time_tag_three_states` | valid 0/1/2；无效回单字节 0 | time tag |
| `get_next_prescan_2` | GetNext 时标偏移 +2 | request prescan |
| `set_then_get_prescan_5` | ACTION-then-GET 每项 +5 | request prescan |
| `get_item_free_6` | GET 项缓冲 >6 才处理，溢出回 BUFFER_OVERFLOW | object GET |
| `record_item_free_8` | 记录项缓冲 >8 才处理 | record GET |
| `security_mode_special_oads` | 0x80008300/0x20157f00/F100 放行 | security port |
| `security_mode_factor_bypass` | factor_mode 直接放行 | security port |
| `infrared_auth_rules` | IR 终端拒绝/超时/命令 1/2 的 DAR | security port |
| `security_request_order` | 头解析→策略→ESAM→offset 复位；0 静默 | security handle |
| `esam_abnormal_success` | ESAM 异常时上报确认不验 MAC 直接成功 | esam handle |
| `esam_rn_clamp_64` | RN 存储截断 64 | esam handle |
| `esam_encode_9000` | esam_err 0x9000 且 MAC 0/4 才写尾 | esam encode |
| `report_3011_selector_9` | 3011 用 selector 9、容量 300、end tag 0 | report encode |
| `report_event_esam_tail` | 3011 与正常帧都带 `02 0c 随机12 04 MAC` 尾；异常芯片用 `ff ff ff ff` 且不取 ESAM 签名；随机数始终在尾里 | report encode |
| `report_list_lsb` | 3320 列表 OAD 小端 | report list |
| `report_follow_flag` | 跟随上报标志与时间标记尾 | report |
| `record_default_capture_list` | RCSD count 0 且 OAD≠0x50020200：协议解码时经 `record_port->captures(oad)` 查询默认采集列表，回显展开后的 count+CSD0+OAD BE；成功、security deny、DAR 失败路径共用同一列表；target read 的 rcsd_n==0 扩展只作兜底 | record port 单测 |
| `record_special_oad_reject` | 0x50020200 且 count 0 返回 DAR_RW_REJECT | record 单测 |
| `programming_record_side_effect` | SET/ACTION 成功后编程记录登记在 target object port 的 SET/ACTION 实现内完成，协议不调用 record_storage | target 验收 |
| `report_3320_confirm_side_effect` | 3320 列表确认与索引保存在 target record read（或 report list action，按旧调用点）内完成 | target 验收 |
| `get_next_unsupported` | GET-Next（choice 5）不实现 block transfer：空体 → ERROR-S-Response / DAR_OTHERS_ERROR | object 单测 |
| `report_2015_ack_early_return` | 2015 ACK 时 `report_2015_state==0`：立即返回，跳过 PIID 与 EventOut；pending 时清 2015 state/cmdtype/retry 并走 EventOut | report ACK + state 单测 |
| `645_scramble_33` | 645 APDU 始终 +0x33 | 645 frame |
| `645_cs_sum` | 校验和=字节和 | 645 frame |
| `645_long_fa` | 0xFA 长帧 2 字节长度、上限 1024 | 645 frame |
| `645_addr_match` | 单地址/通配/99 广播；0x11 只收通配 | 645 request |
| `645_ctrl_actions` | 0x01/0x04/0x03/0x08/0x11/0x12/0x13/0x14/0x15/0x16/0x17/0x1A/0x1B/0x1C/0x1D/0x1F/0x60/0x61/0xFA 映射 | 645 route |
| `645_rx_offset_quirk` | 部分动作 rx 从 APDU+10 起，0xFA 从 +11 起，其余传帧基址 | 645 route |
| `645_tx_len_u8` | 端口 tx_len 是 uint8_t 指针，长度按 8-bit 截断后读回 | 645 command |
| `645_write_preread` | 0x14 先拷密码/handler 再判地址 | 645 request |
| `645_record_trigger` | 0x14 write_di 成功后触发 645 记录（仅该动作，两个地址分支参数相同）；触发在 target 的 `dl645_object_port.c` write_di 内调用 record_storage | 645 command（target 侧） |
| `645_record_trigger_result_ignored` | 触发结果不进入响应；target 实现用带原因的 DISCARD 保留旧行为；两个旧分支在端口里合成一处，丢弃总数 3→2 | 645 command（target 侧） |
| `645_ir_and_password` | IR 权限与密码计数读 meter_base/EEPROM，由 target mapper 在请求内调用；mbase 门 `fr_pack_645_check` 恒假（死代码），不迁移 | target `mapper_645/dl645_policy.c` |
| `645_long_decode_offset` | 所有 ctrl（含 0xFA）都从帧偏移 10 解扰 data_len 字节；长帧末数据字节保持加扰 | 645 request |
| `645_wrong_seq_byte` | 0x12 段号不符回 ctrl|0xC0 + follow 窗口当前 rd 处 1 字节，并清 follow 状态/上限 | 645 report |
| `645_tx_address_tsa` | 线帧地址恒为表地址；旧 packer 的 0x08/0x13 特殊地址分支不可达 | 645 frame TX |
| `645_follow_window_owned` | follow 窗口（首帧之后待拉取的数据/上报块）存引擎存储 260B，前缀 4B 放 0x12 回显标识；协议不跨请求持有 target scratch | 645 report/engine |
| `645_shared_scratch` | 1200B 协议 scratch 由三个 698 引擎与 645 端口在单线程 poll 循环里串行共用；645 线帧复用 dl698_tx | 组合根（target） |
| `log_wire_oracle` | stdout 日志文本/顺序/次数属于语料 | 全模块，保留原字符串 |

未列出的微行为由 oracle 与验收固定；重写若发现缺项，先补规则再写代码。

**行为修正（非兼容规则）**：`set_action_value_step`。旧 SET/ACTION 成功
路径不前进 A-XDR 值长度，多 item 与 then-GET 会读错；新引擎按值长度前进。
S2 oracle 须 0 非 trace 差异；多 item SET/ACTION 与 then-GET 有单测覆盖。
语料若红，先查这一项并在 S2 报告单列给用户。

## 12. 风险与开放问题

1. 日志是 oracle：所有日志字符串、顺序、调用点逐字保留；`log_wire_oracle`
   是硬规则。
2. 缓冲别名：`security_data` 指向 APDU 内部；span 不得在端口返回后继续
   持有。
3. ESAM port 已批准契约；实现时配 `apdu_len_add` 单测。
4. 645 地址低字节序与 0xFA 长帧是历史线格式，只做命名迁移，不改字节。
5. 公共头迁移触碰 target 的 43/7/11 个文件（fr_698.h / fr_698_esam.h /
   fr_645_context.h）；宏名和值不变，S4 一次完成，转发头保证无双份定义。
6. CBMC harness 依赖 `fr_axdr_codec.c` 文件名与函数名；S2 改名时同步
   formal/cbmc、check_formal.sh、formal 文档与 conversion baseline，并
   重跑 324。
7. 会话 deadline 存绝对秒，target 传 now；effects 由 target 应用；effect
   队列固定 8 条，取不完保留，满则丢弃最新并计数。
8. 645 端口签名内嵌 `struct context_645_t`，该类型保留为端口链路上下文
   （唯一命名例外），字段集按 target 实际读取收窄。
9. 行数按实测地板，不再以 3,000 为目标，也不为行数删功能。
10. 垂直替换阶段必须整模块删除旧文件，避免两套实现同时链接。
11. 645 记录触发移入 target 的 write_di 端口实现（仅 0x14）：引擎 bind 不
    持 record_storage；触发结果不进入响应，target 用带原因的 DISCARD 保留
    旧行为，unused-result 基线仍为 2 处（同一组调用移动，不新增）。
12. effect 自包含（645 handler 字节内联）；丢弃计数有 getter，单测覆盖
    队列满的语义。
13. CONNECT 机制端口：`nd_dl698_connect_security_port.h` 从 S2 起冻结；
    session 不直接调 target、meter_base setter 或 record_storage，所有
    状态写入走 effect。
14. 日志：`components/core/utils/utils.h` 的 `log_info`/`log_hex` 是空宏，
    host 语料不能钉日志文本；`log_wire_oracle` 只是兼容意图，不算已验证
    证据。若未来构建启用日志，需要另建语料 oracle。新引擎不携带空日志
    调用。
15. 端口 sha（变更后口径）：`nd_dl698_esam_port.h` = 237b4b08（新增
    report_sign 与 verify 的 data/data_len）；`nd_dl698_report_port.h` =
    bd253e71（state 新增 CONFIRM_2015）；`nd_dl698_record_port.h` =
    663ed003（新增 captures）；`nd_dl698_object_port.h` = dbf63730
    （冻结基线，未改）。
    S2 报告记录三个值与 `sha256sum` 检查命令。
16. S2 删除旧文件前执行零残留检查：`targets/` 对 §9.7 旧符号的引用必须
    为 0，且 target 全量链接通过，避免转发头掩盖未迁移调用。
