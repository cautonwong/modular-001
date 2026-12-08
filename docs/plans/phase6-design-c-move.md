# Phase 6 设计 C：application/adapters 迁入 components/protocol

日期：2026-12-01。基准：820ee3f1。用户方向：`application/adapters` 整体
迁到 `components/protocol`，先搬边界再在新位置重写。
参考：`phase6-design-a.md`（重写内容，迁后在新位置执行）、
`phase6-design-b.md`（层门禁分析）。

## 0. 关键发现与裁决

- B 被挡住的唯一原因是 `application → protocol`。C 不需要这个方向：仓库里
  唯一的 application 层 protocol 消费者就是 `application/adapters` 自己；
  迁走后 application 不再 include protocol，`check_components` 的 FORBIDDEN
  表不动。
- 层矩阵阻塞点：适配器还 include 了 protocol 层被禁的 `application/ports`
  五项和 `components/services` 两项（`security/esam_result.h`、
  `time_format/time_format.h`）。按评审推荐走“消费者端口归位”，不改
  FORBIDDEN：
  - 5 个能力端口移到新组件 `core.ports`（core 层，application 和 protocol
    都可 include）：`pipeline_view.h`、`meter_base.{h,c}`、
    `platform.{h,c}`、`record_storage.{h,c}`、`resource_access.{h,c}`。
  - `esam_result.{c,h}` 移到 `domains/common/security/`（语义分类属安全域）；
    `services.security` 组件随之为空，删除。
  - `time_format.{c,h}` 移到 `domains/common/`（`services.time_format` 已依赖
    domain.common，迁移自然；target 和 protocol 都可 include domain）；
    `services.time_format` 组件删除。
  - `application/ports/uart_timeout.h` 只被 target 消费并实现，随消费者迁到
    `targets/metering/stategrid_single/app/`；`application/ports` 组件删除。
- 两个对象端口头内容字节不变，只换路径；每阶段用 sha256 对比证明。
- 先搬边界、后重写：C 只搬位置和端口归属，行为不变；A 的状态机重写在新的
  `components/protocol/dl698|dl645` 内继续（原 P1–P6）。

## 1. 目标模块图

| 组件 | 目录 | 内容 | 依赖 |
| --- | --- | --- | --- |
| `core.ports` | `components/core/ports` | 共享能力端口与派发：`pipeline_view.h`、`meter_base.{h,c}`、`platform.{h,c}`、`record_storage.{h,c}`、`resource_access.{h,c}` | core.types, core.fifo |
| `domain.common.security`（既有） | `domains/common/security` | 新增 `esam_result.{c,h}` | core.types |
| `domain.common`（既有） | `domains/common` | 新增 `time_format.{c,h}` | core.types |
| `protocol.dl698` | `components/protocol/dl698` | 全部 698 引擎/编解码/帧/会话/上报文件 + `nd_dl698_object_port.h` | core.ports, core.*, domain.common.security, domain.common, domain.*（按需） |
| `protocol.dl645` | `components/protocol/dl645` | 全部 645 引擎/帧/打包文件 + `nd_dl645_object_port.h` | core.ports, core.*, domain.common（按需） |
| `protocol.dlms` | 不变 | DLMS | 不变 |

- `application/adapters` 删除；`application.adapters.dl698/dl645` 清单随
  文件迁走。
- target 继续 include 协议头（product 层全开）；组合根绑定不变。
- 数据形状不变：`context_698_t`/`context_645_t`、两个对象端口的值对象、
  `nd_pipeline_view_t` 原样迁移，只改 include 路径。

## 2. 旧文件去留

77 个文件全部搬迁或删除，无字段改动：

- `dl698/*`（58 文件）→ `components/protocol/dl698/`（平铺，实际布局）；
  两个 `component.yaml` 重写为 `protocol.dl698`。
- `dl645/*`（19 文件）→ `components/protocol/dl645/`（平铺）。
- `application/ports/{pipeline_view.h,meter_base.*,platform.*,record_storage.*,
  resource_access.*}` → `components/core/ports/`（平铺，`core.ports`）。
- `components/services/security/esam_result.{c,h}` → `domains/common/security/`；
  `services.security` 清单删除。
- `components/services/time_format/time_format.{c,h}` → `domains/common/`；
  `services.time_format` 清单删除。
- `application/ports/uart_timeout.h` → `targets/metering/stategrid_single/app/`。
- `application/ports/component.yaml`、`application/adapters/*/component.yaml`
  删除；`application/ports` 目录删除。
- 迁后 `phase6-design-a.md` §2 的重写去留表在新位置执行（删除
  `fr_698_action.c` 等）。

## 3. A-XDR 与形式化

- `fr_axdr_codec.c/.h` 随 dl698 迁到 `components/protocol/dl698/`，
  函数名和语义不动。
- CBMC：`formal/cbmc/axdr_698_len.c` 的 include 改为新头路径；
  `tools/check_formal.sh` 的源路径改为新 .c；324 条属性数与属性名不变。
  定长跳过用 DLMS 头、脉冲 header 独立 harness，不引用适配器；Frama-C 证
  `domains/common/store.c` 和 `components/storage/memory/*`，TLA+/Lean 不涉及，均零改动。
- `tools/conversion_baseline.txt` 的 `fr_axdr_codec.c` 路径同步。

## 4. 端口与门禁

- 两个对象端口头字节不变（sha256 门，每阶段对比）。消费者是协议组件，
  端口随消费者放在 `components/protocol/*/include/`，符合“消费者定端口”。
- 共享能力端口归 `core.ports`：它们是跨层能力契约（存储、平台、资源、
  表计基座、管线视图），消费者是协议组件和 target；`application/ports`
  的旧归属取消。`docs/design/consumer-port.md` §2 的放置表补
  `core.ports` 行并说明这是共享能力端口的例外。
- `esam_result` 归 `domains/common/security`（ESAM 结果分类是安全域语义）；
  `time_format` 归 `domains/common`（日期/时间格式化是通用语义）。
- FORBIDDEN 不动。`check:components` 的组件归属、依赖、闭包照常；新清单
  必须列全路径。
- 构建接线：EWP 源表和 include 组、`product.toml` 闭包（源必须与 EWP 完全
  相等）、`firmware_sim_manifest`（随 EWP）、`tests/CMakeLists` 源列表、
  conversion/public-struct/mutable-globals/unused-result/dead-code baseline
  路径、`check_product_callers`（公开函数必须有产品闭包 caller；测试专用
  helper 保持 static）。
- 门禁口径（评审已定）：
  - `check:adapters-size` 替换为 `check:protocol-size`，范围
    `components/protocol/dl698 + dl645` 的 `.c`，语义不变（逐文件 + total，
    只降，`--update` 同前）；`AGENTS.md` 规则行同步改。
  - `folder-shape` 保留全仓规则，搬迁后 `--update` 清旧键。
  - 行数口径统一为 `components/protocol` 两个协议组件的 `.c` 合计
    （不含 DLMS），今天同一批代码是 `application/adapters` 的 9,432。
  - `ARCHITECTURE.md` 的层表、模块图和构建接线同步更新。

### 4.1 P1 起的端口规格（协议定义，target 实现）

用户形状：协议定义端口，`targets/` 实现。domain 只在有纯规则且不属于
线层时使用，不作为默认接收方。四个端口与对象端口同形：端口表 `static
const`、不含 `void *ctx`；`record_ctx/report_ctx/security_ctx/esam_ctx`
放在 `context_698_t`，与端口指针并列，组合根在
`targets/metering/stategrid_single/app/stategrid_meter_entry.c` 一次绑定；方法第一
参数传 ctx。对象端口头保持不变。

**record_read**（`components/protocol/dl698/nd_dl698_record_port.h`）

协议负责线层：读 OAD、解 RSD（选择器分派）和 RCSD、回显 RCSD、安全模式
判断、写选择字节和 DAR 字节、推进 `apdu_rx_offset` 与缓存容量。端口只接收
解码后的选择值和缓冲区，写入记录包（首部 3 字节条数预留 + 记录内容）。

```c
typedef struct nd_dl698_record_req {
    uint32_t oad;              /* requested record OAD */
    uint8_t selector;          /* decoded RSD selector: 0/1/2/9 */
    uint8_t mode;              /* decoded search mode: 0/1/2/3 */
    uint16_t last_no;          /* selector 9: last N records */
    uint32_t start_mark;       /* decoded search start */
    uint32_t end_mark;         /* decoded search end */
    uint32_t interval;         /* decoded search interval (s) */
    uint32_t interval_special; /* month interval override */
    const uint32_t *rcsd;      /* rcsd_n capture OADs; no count slot */
    uint8_t rcsd_n;
    uint8_t *out;              /* package buffer */
    uint16_t capacity;         /* package bytes after the caller's reserve */
} nd_dl698_record_req_t;

typedef struct nd_dl698_record_rsp {
    uint16_t length;     /* package bytes written */
    int16_t dar;         /* positive error */
} nd_dl698_record_rsp_t;

typedef struct nd_dl698_record_port {
    int (*read)(void *ctx, const nd_dl698_record_req_t *req,
                nd_dl698_record_rsp_t *rsp);
} nd_dl698_record_port_t;
```

OAD 到记录键、关联对象筛选、存储读取和打包在实现里
（`targets/metering/stategrid_single/app/dl698_record_port.c` + `mapper_698`）。实现
不 include 协议头、不传协议指针或原始 RSD/RCSD 字节。`context_698_t.record_port`
存端口表，`record_ctx` 指向 target 自己的绑定结构
（`nd_dl698_record_ctx_t`：产品句柄、record_storage/resource/platform 端口、
apdu 暂存和 object_size），组合根在
`targets/metering/stategrid_single/app/stategrid_meter_entry.c` 每链路一次填充并绑定。
单测：假端口验证适配器传参（解码值/容量/DAR）；实现单测验证 OAD→记录键和
容量边界。

**report**（`components/protocol/dl698/nd_dl698_report_port.h`）

```c
typedef enum {
    ND_DL698_REPORT_NONE = 0,
    ND_DL698_REPORT_3011_START,
    ND_DL698_REPORT_3011_END,
    ND_DL698_REPORT_NORMAL
} nd_dl698_report_kind_t;

typedef struct nd_dl698_report_job {
    nd_dl698_report_kind_t kind;
    uint32_t oad;
    uint16_t record_index;
} nd_dl698_report_job_t;

typedef struct nd_dl698_report_port {
    int (*next)(void *ctx, nd_dl698_report_job_t *job);   /* 1 job, 0 none, <0 error */
    int (*commit)(void *ctx, const nd_dl698_report_job_t *job, int delivered);
    int (*retry_next)(void *ctx, uint8_t *wait_seconds);
} nd_dl698_report_port_t;
```

调度/列表/重试状态在 `targets/metering/stategrid_single/app/dl698_report_port.c`，按
job 键或实现自持，协议值对象不携带不透明状态字节；线层编码
（report_encoder、帧布局、list wire）留协议。绑定
`context_698_t.report_port/report_ctx`。单测：假端口驱动 step
（job→encode→commit）；实现单测覆盖列表增删和重试时序。

调度/列表/重试状态在 `targets/metering/stategrid_single/app/dl698_report_port.c`；线层
编码（report_encoder、帧布局、list wire）留协议。绑定
`context_698_t.report_port/report_ctx`。单测：假端口驱动 step
（job→encode→commit）；实现单测覆盖列表增删和重试时序。

**security_verify**（`components/protocol/dl698/nd_dl698_security_port.h`）

```c
typedef struct nd_dl698_security_in {
    uint8_t sid;
    uint8_t verification;
    const uint8_t *apdu;
    uint16_t apdu_len;
    const uint8_t *mac;
    uint8_t mac_len;
} nd_dl698_security_in_t;

typedef struct nd_dl698_security_out {
    uint8_t dar;
    uint16_t apdu_len;
    uint8_t mac_match;
    uint8_t result_code;
} nd_dl698_security_out_t;

typedef struct nd_dl698_security_port {
    int (*verify)(void *ctx, const nd_dl698_security_in_t *in,
                  nd_dl698_security_out_t *out);
} nd_dl698_security_port_t;
```

实现 `targets/metering/stategrid_single/security/security_verify_port.c`；策略表进实现，
纯规则可用 `domains/common/security`。绑定
`context_698_t.security_port/security_ctx`。单测：假端口验证各验证选择的
传参；实现单测覆盖 MAC 失败和 DAR 映射。

**esam**（`components/protocol/dl698/nd_esam_port.h`）

```c
typedef struct nd_esam_req {
    const uint8_t *in;
    uint16_t in_len;
    uint8_t mode;
} nd_esam_req_t;

typedef struct nd_esam_rsp {
    uint8_t *out;
    uint16_t capacity;
    uint16_t length;
    uint8_t err;
} nd_esam_rsp_t;

typedef struct nd_esam_port {
    int (*exchange)(void *ctx, const nd_esam_req_t *req, nd_esam_rsp_t *rsp);
} nd_esam_port_t;
```

实现 `targets/metering/stategrid_single/security/esam_port.c`，包现有芯片 API。绑定
`context_698_t.esam_port/esam_ctx`。单测：假端口验证编排顺序；实现单测覆盖
错误码和长度边界。

视图目录（`event_oad_view`、`record_capture_view` 的 OAD 映射）进 target 的
record/report 端口实现，不单独建端口。645 的 `read_password`、
`report_append` 用 context 回调，不新增 struct。

## 5. 阶段

- C0 设计与接线清单（0.5–1 天）：本文件；sha256 基线（两个对象端口头、
  五个能力端口头）；EWP/product/tests/baseline 逐项清单；门禁口径已定
  （protocol-size 替换 adapters-size）。
- C1 端口归位（2–3 天）：新建 `core.ports` 清单；移动 5 个能力端口、
  `esam_result` 到 domains/common/security、`time_format` 到 domains/common、
  `uart_timeout.h` 到 target；删除 `application/ports` 与两个 services 清单；
  更新所有 include（adapters 此时仍在 application，include core/domain
  合法）、EWP、tests/CMakeLists、baselines。行为不变，语料证据。
- C2 协议栈搬迁（2–3 天）：新建 `protocol.dl698`/`protocol.dl645` 清单；
  77 个文件迁入平铺目录；更新 repo-relative include、EWP、
  product.toml、tests/CMakeLists、baselines、formal 路径；删除
  `application/adapters`。仍在原位置时行为不变，语料证据。
- C3 起重写按 A 的 P1–P6 在新位置执行，并按 <3,000 预算
  （`phase6-protocol-budget.md`）裁线层、迁业务。
- C1/C2 的停止条件：语料非 trace 差异、验收非 clean、CBMC 属性数变化、
  product link 源集不等于 EWP、对象端口头哈希变化，任一即停。

## 6. 行数账

两条计量命令：

- 搬迁前：`find application/adapters -name '*.c' -exec cat {} + | wc -l` = 9,432。
- 搬迁后：`find components/protocol/dl698 components/protocol/dl645 -name '*.c' -exec cat {} + | wc -l`。

C1/C2 后协议代码仍是 9,432（只搬不改）。重写的 <3,000 预算见
`docs/plans/phase6-protocol-budget.md`（逐文件：保留/重写线层、业务迁出、
删除）。`components/protocol` 的 DLMS 821 不计入。

## 7. 风险与开放项

1. 端口归位会改大量 include（adapters、targets、tests 约 40 个文件），但都是
   机械替换；C1 单独提交，语料把关。
2. `check_product_callers`：迁移的公开函数原来由 target 调用；C2 后仍在
   同一产品闭包内（target include protocol），应过；新增的 port 派发
   函数需确认 caller。
3. `public_structs` 基线的路径全部变化，需要 `--update`，内容集合不变。
4. 门禁口径已定：新增 `check:protocol-size`（范围 dl698+dl645，语义同
   adapters-size），`folder-shape` 全仓 `--update`，`ARCHITECTURE.md` 同步。
5. 形式化：C2 只改 `formal/cbmc/axdr_698_len.c` 的 include 和
   `check_formal.sh` 的源路径，属性数 324、属性名、入口不变；搬迁前后
   harness diff 和 324 计数贴进报告；Frama-C/TLA/Lean 零改动。
6. 文档：`ARCHITECTURE.md` 分层表 protocol 行（698/645/DLMS）、
   `docs/monorepo.md` §7“状态机留在 adapters”的旧结论、
   `docs/design/placement-seam.md` §3“wire 编码只能进 application/adapters”
   的推论、`docs/design/consumer-port.md` §2 放置表，全部改写成新边界。
7. 工时：C1 2–3 天、C2 2–3 天，重写按预算另计（<3,000 的逐文件账见
   `phase6-protocol-budget.md`）。
