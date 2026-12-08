# Phase 6 目标设计（融合稿）

日期：2026-12-01。基准提交：01805b8c，合并 main 后为 18921ed5。
候选：`docs/plans/phase6-design-a.md`（原地重构）、`phase6-design-b.md`
（机制分层）。交叉评审按六项标准打分 A 25 / B 25，建议基准 A；本文件是
融合稿，A 的逐文件去留表仍以 `phase6-design-a.md` §2 为准。

## 综合裁决

- 基准 A：所有 698/645 机制留在 `application/adapters`，按“纯编解码、
  帧层、会话/上报状态机、命令适配”重写，靠删死代码和合并重复线层收缩。
- 不采纳 B 的整体分层：`check_components.py` 今天禁止 application→protocol，
  B 的第一步是单独的策略评审；B 自己也承认报告/连接引擎仍留在适配器，
  复用收益是预期的（固件消费者只有 stategrid 一个），而形式化路径和
  2,413 工件字节一致的风险是实打实的。
- 从 B 吸收三处（graft）：
  1. 构建接线附录：每个阶段同步 EWP、product.toml 闭包、
     firmware_sim_manifest（随 EWP 派生）、tests/CMakeLists、conversion/
     public-struct/unused-result/mutable-globals/dead-code baseline，以及
     check_product_callers 的“测试专用 helper 必须 static”规则。
  2. P0 残留决策：先修 `gs_record.c` 的 `remain_size` 未初始化 UB；display 的
     OAD 转换（`display.c:426/489`，调用方 `get_f_Other.c:254/300`、
     `action_f_Other.c:1070`）记录为留在 target，不进协议层。
  3. 645 上报回调带 channel：`report_append(void *ctx, uint8_t *buf,
     uint16_t capacity, uint8_t channel)`；三个 CRC 副本收敛为显式出口检查
     （`fr_698_matcher.c`、`fr_698_pack.c`、`fr_698_frame.c` 各一份）。

## 1. 模块图与数据形状

引擎实例就是 target 已分配的每链路记录（三个 `context_698_t`、一个
`ctx_645_server`），不新增第二份分配。状态分组在这份记录里；`application/**`
公开头不新增聚合（`check:public-structs` 棘轮），机器状态和事件/效果类型
放 `.c` 内部，内部头只放枚举和原型。

数据形状：

- 帧层：`rx_phase`/`tx_phase` 枚举替代数字 `step` 和 `segment_tx` 位；
  HCS/FCS、长度、地址、`nd_block_t rx_block` 保留。
- 会话：`session_phase`（idle/connect/auth/established/release/reject），
  认证是子状态。
- 端口请求/响应：沿用两个对象端口的值对象，不新增请求聚合；APDU 窗口是
  `(offset,len)`，GET 不拷贝。
- 上报：`report_phase` 枚举 + 现有 `nd_report_retry_t`（已经是 step 形状）。
- 645：`frame_phase`/`session_phase`/`address_mode` 枚举；每条命令一个
  `nd_dl645_request_t`。

状态机（`step(State, Event) -> Effects`，调用方执行效果）：698 帧/
重组/会话/安全/上报，645 帧/分段/密码锁定。`fr_698_gatekeeper`、
`fr_698_connect`、`fr_645.c` 的控制码 switch 各变成一个 dispatch step。

新文件：`fr_698_engine.c`（RX/TX/状态清理）、`fr_698_frame.c`（吸收
matcher/pack、单一 CRC）、`fr_698_segment.c`、`fr_698_session.c`（吸收
connect/gatekeeper/client）、`fr_698_security.c`（吸收 ESAM flow/encode/
input）、`fr_698_get.c`、`fr_698_set.c`（吸收 action）、`fr_698_record.c`
（从 `fr_axdr.c` 拆出的记录选择/打包）、`fr_645_engine.c`、
`fr_645_frame.c`、`fr_645_session.c`、`fr_645_command.c`、`fr_645_wire.h`。
纯模块（report_encoder/list/policy/retry、security_mode_map/encoder、
parameter_port、event/record view、dl698_time、fr_axdr_codec）按 A §2
保留或小改。

## 2. 旧文件去留

77 个受跟踪文件（38 `.c`、37 `.h`、2 `component.yaml`）的逐文件行数和
keep/rewrite/split/merge/delete 以 `phase6-design-a.md` §2 为准。要点：

- 删除：`fr_698_action.c`、`fr_698_client.c`、`fr_698_comm.c/.h`、
  `legacy_message.h`、`fr_698_esam_flow.h`、`fr_698_esam_input.h`、
  `fr_698_matcher.h`、`fr_698_pack.h`、`fr_report_frames.h`、
  `dl698_time.h`、`ctl_other.h`、`fr_645_addr.h`、`fr_645_data.h`、
  `fr_645_matcher.h`、`fr_645_pack.h`、`fr_645_password.h`、`fr_645_report.h`
  （后两组声明移位或并入 context）。
- 拆分：`fr_698.h`（入口/上报/记录三个公开头）、`fr_axdr.c`（纯解码 vs
  记录打包）、`fr_698_frame.c` 从 matcher/pack 合并而来、
  `645id_table.h`（wire 常量留 `fr_645_wire.h`，target mapper 声明移到
  `targets/metering/stategrid_single/mapper_645/`）。
- 645 适配器不再声明 target 函数：`ctl_other.h` 删除后，其声明与
  `645id_table.h` 的 target 原型一起进 mapper_645 的公开头。
- 645 上报回调签名按 graft 带 channel；密码改为
  `read_password(void *ctx, uint8_t level, uint8_t out[4])`，适配器不再摸
  资源偏移。

## 3. A-XDR 与形式化

- `fr_axdr_codec.c/.h` 原地冻结：路径、函数名、语义都不动。
  `formal/cbmc/axdr_698_len.c:14` 的 include 和
  `tools/check_formal.sh` 的 324 条属性保持不变；定长跳过用 DLMS 头
  （`formal/cbmc/axdr_skip.c`）、脉冲 header 用独立 harness，都不引用适配器。
- `fr_axdr.c` 拆成纯解码（留原文件）和记录选择/打包
  （`fr_698_record.c`，读 `ctx->resource/record_storage/platform` 和 target
  capture helper）。`read_record_data_form_698_protocol` 保持公开包装，
  display/freeze 适配器继续调用。
- Frama-C/Eva 证明的是 `domains/common/store.c` 和 `components/storage/memory/*`，不引用
  适配器，零改动。TLA+/Lean 不涉及。

## 4. 端口

- `nd_dl698_object_port.h` 和 `nd_dl645_object_port.h` 字节不变，仍是 8 方法。
- 698：GET 0x2/0x4 加入端口映射后，删 `fr_698_comm.*`、所有
  `nd_get/nd_set/nd_action` 回退和 ACTION-then-GET 直调；
  `GET_record_sel_1/2/9` 只是回调 `record_data_package` 的跳板，删掉，
  记录读取改为适配器直接调用并扩展已基线的
  `nd_record_storage_port_t`/参数端口（不新增公开聚合）。
- 645：0x12 后续帧是会话状态，0x13 读地址用帧过滤同一 tsa 值；端口只收
  语义动作。`Func_security[]`、`Func_verification[]`、广播 OAD 表改成显式
  switch；const 安全策略数据保留。
- 目标态：`application/adapters` 内没有 `nd_get/nd_set/nd_action/
  resource_map_698/CommTab`，P6 的零残留扫描只扫这个范围，写清它是受控
  范围。target mapper 内仍有 `nd_get` 调用点（如 `mapper_645/645id_table.c`、
  `ctl_11_read00.c`、`ctl_11_read05.c`、`ctl_14_write.c`、
  `mapper_698/map_698_set/set_4_Parameter.c`、`app/event_data_adapter.c`），
  这些列进清单、另立单元清理，不计入本重写，也不被 P6 扫描误判为清零。

## 5. 阶段计划

每阶段独立落地、行为不变；oracle 是 114 条验收（verdict=clean）、226 run /
2,413 工件语料（仅 `trace.txt` 不同）、`host:strict`、`host:sim-san`，
IDIS 数值不动。每阶段同时更新构建接线：EWP 源表与 include 组、
product.toml 闭包（`product_manifest.py` 会 rglob 组件路径下所有 .c）、
`tests/CMakeLists.txt` 源列表、conversion/public-struct/unused-result/
mutable-globals/dead-code baseline；新 helper 保持 static 以过
`check:product_callers`；`check-firmware-link` 要求 product 闭包源与 EWP
完全相等。

- P0 证据与残留（1–2 天）：重跑并归档验收/语料/ELF 快照；修
  `gs_record.c` 的 `remain_size` 未初始化（初始化或改为带容量的
  read_record_capture），加 focused 单测 + ASan 证据，并单独提交、附修复
  前后的语料对比（这是唯一的定义性行为变化）；记录 display OAD 留在
  target 的决策。其余无协议行为变化。
- P1 698 命令/端口收口（4–6 天，最高风险）：GET/SET 0x2/0x4 进端口，删回退、
  `fr_698_comm.*`、`fr_698_action.c`；ACTION-then-GET 走端口；广播/安全/
  校验表改 switch；OIA1 覆盖单测。
- P2 上报/记录（5–7 天）：拆 `fr_axdr.c`/`fr_698_record.c`；上报改 step
  状态机；删 `GET_record_sel_*` 跳板；去 domain include；`remain_size` 的
  行为在 P2 语料中复验。
- P3 帧/分段（3–4 天）：matcher/pack 并入 `fr_698_frame.c`，单一 CRC 出口
  检查；`fr_698_segment.c` 用 RX/TX phase 枚举；更新调用 helper 头的测试。
- P4 会话/安全（4–6 天）：connect/gatekeeper 并入 session/engine；
  ESAM flow 并入 security；两处函数表改 switch；`fr_698_esam.h` 冻结。
- P5 645（3–5 天）：拆 engine/command/session/frame；target 原型移出适配器；
  `read_password`/`report_append` 回调；重复 `break` 消失。
- P6 清理与零残留（2–3 天）：删死文件/helper 头/死字段；缩 component.yaml
  依赖；`nd_get`/`fr_698_comm`/`GET_record_sel_` 零残留扫描；发布实测
  `wc`/ELF 数字。target mapper 内的 `nd_get` 另有清单，不计入本重写。

每阶段的停止条件：语料出现非 trace 差异、验收非 clean、IDIS 数值变化、
check:arm 失败、CBMC 属性数变化，立即停并回到设计。

### P1 起的硬性前置

1. 0x1 demand 和 0x7 aggregate 今天没有语料。P1 若触碰这两类，先补语料
   或影子抓包并保留原始字节；每个被触碰的 OIA1 类都要有字节一致证据，
   不允许“单测兜底”。
2. CRC 收敛为单一出口后，用已知测试向量固定算法，语料覆盖不同帧长。
3. 每个阶段加 `sizeof(context_698_t)` 的编译期断言并与
   `STG_698_CHANNEL_SIZE` 对比，防 RAM 漂移；每阶段记录 stategrid ELF 段。
4. P6 的零残留扫描做成带 `--self-check` 的真 checker，范围先限
   `application/adapters`；target mapper 的 `nd_get` 清单进文档和后续单元，
   不靠手工 grep。
5. 两个对象端口头每阶段用 diff 或哈希证明字节不变；需要改先停，评审后
   再动。
6. 形式化门每阶段绿：CBMC 的 include 路径和 324 属性数不变；Frama-C、
   TLA+、Lean 的数值不动。
7. P0 的 `remain_size` 修复是唯一行为变化，前后语料、focused 证据和
   `host:strict` 的 ASan/UBSan 运行一起保留。

## 6. 行数账

计量命令：`find application/adapters -name '*.c' -exec cat {} + | wc -l`。
实测（01805b8c）：adapters `.c` 9,432（dl698 8,438、dl645 994），
`components/protocol` 821；合计 10,253。头文件 1,905 + 314。评审侧同日
用 `wc -l` 逐文件相加得 9,433，差一个换行，属计量方式差异；P6 统一用上面
这条命令。

估计终态（P6 后以 `wc` 实测替换）：adapters `.c` 7,400–8,000，protocol 821
不变，合计 8,200–8,800（约降 18%）。下降来自删除与合并，不靠搬迁。
工期估计 22–33 工程师日（A §5 分摊）。

## 7. 风险

1. 未覆盖类：demand（0x1）和 aggregate（0x7）没有验收语料，靠 OIA1 覆盖
   单测和 P1 影子抓包兜底。
2. target 侧 `nd_get` 残留：`resource_map_698` 完全删除受 target mapper
   调用点阻塞，P6 门只在计数为零时启用。
3. RAM：`STG_698_CHANNEL_SIZE = sizeof(context_698_t)`；新增 phase 字段必须
   用删除死字段（`rx_count`、`pipeline`、死 extern 上下文）抵消，每阶段
   记录 stategrid ELF 段。
4. 公开 struct 棘轮挡住新端口聚合；本轮用 context 回调/既有端口扩展，
   不为此改门禁。
5. 645 头迁移影响约 15 个 target 文件（机械改动，但面最宽）。
6. 行为保持包括怪路径（如 `fr_698_get.c` 的 `cache->wr += n`）；只有
   `remain_size` UB 在 P0 被显式修正并留证据。
