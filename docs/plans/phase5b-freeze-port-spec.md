# Phase 5b freeze 语义端口规格

日期：2026-12-01
适用提交：Phase 5b freeze 切片

## 目标

freeze 模块不再 include 698 协议头，不再做 OAD 分派。freeze 定义自己的语义
端口，键是冻结种类和分钟方案；组合根实现端口，OAD 只在组合根和协议 mapper
边界出现。规则来源 `docs/design/consumer-port.md` 4.1。

## 语义键

- 冻结种类：分钟、小时、日、月、结算、瞬时。
- 分钟冻结方案：0..7。
- 记录标识继续用现有 domain 记录 id（`MinuteFreeze1 + scheme` 等），它同时
  是事件记录的 id 空间。

## 业务规则

1. 记录空间计算：按种类和方案得到存储槽（日志、序号、捕获表、深度表）、
   区域容量、默认深度、是否 flash。分钟冻结区域容量是
   `MinuteFreeze_SECTION_SIZE * 4096`，方案数 8，默认深度 0；小时/日/月用
   flash 区域表；结算/瞬时用 EEPROM 区域表。行为与迁移前一致。
2. 捕获对象长度：端口解析调用方给的捕获表（字节 0 是数量，随后每 4 字节
   一个大端 OAD），按方案过滤，逐项取 698 编码长度，再取存储格式长度；
   编码长度为 0 时按 1 计。合计加上 5 字节序号和 5 字节时间。
3. 记录创建：按种类和方案生成记录，时间戳可选。时间戳字节布局与迁移前
   一致（0x20210200、长度 8、tag 0x1C、7 字节时间）。
4. 分钟冻结序号恢复：读最近一条分钟冻结记录，取序号字段。
5. 校时回滚：读改前/改后时间标记并解码成秒；时间标记的 7 字节布局保持
   不变。
6. 计划、上次冻结时间、掉电时间、回滚标志等参数读写继续走
   `nd_resource_port_t`，不经过端口。
7. 校时回滚的遍历集合是 8 个分钟方案、小时、日、月；不含结算和瞬时。

## 不变式

- freeze 源文件不出现 OAD 常量、OAD 位运算、`get_OAD_Class`、`nd_get`、
  `nd_size`、`record_change_format`、`get_record_id_info`、
  `supply_event_info`、`read_record_data_form_698_protocol`。
- 端口方法只有签名；记录空间、捕获长度、时间戳编码的实现留在组合根适配器。
- `cal_record_size_sectors` 和 `freez_size_sectors_init` 的 OAD 入口只保留在
  协议 mapper 侧；freeze 内部是键版本。
- 事件记录空间计算暂时留在 mapper 侧，作为事件切片前的桥；freeze 不再承担
  事件 OAD 分支。
- 不新增按 OID/OAD 查找的表。

## 可观测输出与验收

- 单测 `test_freeze_data_port`：键到 OAD/记录 id 的翻译、捕获长度合计、
  时间戳载荷字节、序号提取、未知键拒绝。
- 语料：迁移前后各跑 114 条验收，按 run 序号配对比较 uart-tx、eeprom、
  flash、lcd、relay、backlight；工件目录保留在 dev/phase5 下。
- `./ci.sh` 绿；stategrid 验收全部 verdict=clean；ARM ELF 增量记录。

## 非目标

- 事件的语义端口另立切片。
- 记录存储模型本身不重做；本切片只把现有规则搬到端口后面并在边界翻译。
- 不改 698/645 线协议。
