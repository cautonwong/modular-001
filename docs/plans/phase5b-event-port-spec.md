# Phase 5b event 语义端口规格（Cut 1：记录写入路径）

日期：2026-12-01
适用提交：Phase 5b event 切片 1

## 目标

event 的记录写入路径不再直接调用 `nd_get`、`nd_size`、
`record_change_format`、`get_capture_list`、`get_record_id_info`、
`nd_event_catalog_lookup`、`record_capture_change` 和 `check_scheme`。
event 定义自己的记录数据端口，键是语义记录 id（domain `event_id.h`）和
捕获项序号；组合根实现端口，OAD 只留在实现里。规则来源
`docs/design/consumer-port.md` 4.1。

## 端口方法（只有签名）

- `record_mode(ctx, record_id, &mode)`：记录的开始/结束模式。
- `record_slot(ctx, record_id, &save_index)`：记录日志区域。
- `capture_count(ctx, record_id, &count)`：关联对象数量。
- `capture_value(ctx, record_id, index, mode, payload, out, capacity)`：
  写一个关联对象，返回推进字节数。包含对象 OAD 改写、方案/属性可见性、
  外部载荷匹配、698 编码、存储格式转换和填 0/0xFF 规则。
- `sequence_next(ctx, record_id, out[4])`：读取并累加记录序号，分钟冻结
  走 RAM 序号，其余走参数区。
- `report_committed(ctx, record_id)`：写记录后的上报状态（645 状态、3320
  列表、3011 起止）。

## 业务规则（与迁移前一致）

1. 记录 id 不存在时 `recv_record_process` 返回 0；存储信息失败返回 -1。
2. 结束记录先读上一条记录，有效记录为 0 时返回 -1；结束模式下不可见对象
   只推进不写。
3. 捕获项载荷匹配时用外部载荷，否则取 698 编码；编码成功走存储格式转换，
   失败填 1 字节 0；不可见且结束模式填 0xFF。
4. 开始/结束模式上报：开始记 645 状态并加 3320 列表（scheme 1），结束加
   scheme 4；`PowerOffS`/`PowerOffE` 的 3011 起止和掉电累计秒读写保持原顺序。
5. 结算冻结后的月电量清零和记录标志清除仍留在 event 模块，顺序不变。
6. `remain_size` 目前未初始化，本切片按原样传递，不顺带修。

## 不变式

- 端口方法只有签名；上述业务在组合根适配器里。
- event 写入路径不出现 OAD 常量、`nd_get`、`nd_size`、
  `record_change_format`、`get_capture_list`、`get_record_id_info`。
- 不新增按 OID/OAD 查找的表。
- 语料字节一致。

## 验收

- 单测 `test_event_data_port`：模式/槽位/数量、捕获值各分支（载荷匹配、
  编码成功、编码失败填 0、不可见结束填 0xFF）、序号累加、上报顺序。
- 语料：迁移前后各跑 114 条验收，配对比较 uart/eeprom/flash/lcd/relay/
  backlight；工件保留在 dev/phase5 下。
- `./ci.sh` 绿；stategrid 验收全部 verdict=clean；ARM ELF 增量记录。

## 非目标

- Cut 2：清除路径、上报轮询、上电关闭、env 访问器和 include 清理。
- Cut 3：其余 10 个 event 文件和程序列表 OAD/DI 归属迁移。
- 不改 698/645 线协议。
