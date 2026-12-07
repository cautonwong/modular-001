# Phase 5b display 语义端口规格

日期：2026-12-01
适用提交：Phase 5b display 切片

## 目标

display 不再 include 698 协议头，不再调用 `nd_get` 和
`read_record_data_form_698_protocol`。display 定义自己的数据端口，组合根实现
端口，并且只在组合根里把语义键翻译成 OAD。规则来源
`docs/design/consumer-port.md` 4.1。

## 业务规则

1. 当前电量按方向和费率读取。方向是组合、正向、反向；费率是显示 ID 的 D3
   字段。结果字节与迁移前 `nd_get(oad + D3, 9)` 一致，前 1 字节是 A-XDR tag。
2. 历史月结算电量按方向、费率和月份偏移读取。月份偏移是显示 ID 的 D2 字段。
   沿用现有 0x50050200 记录读，成功返回 10 字节，display 去掉 2 字节头。
3. 身份项按显示项读取：表地址、表号、客户编号、有功常数。结果字节与迁移前
   `nd_get(0x40010200/0x40020200/0x40030200/0x41090200, 10)` 一致。
4. 失败路径保持今天的行为。当前电量仍搬 8 字节；历史电量读失败时 8 字节清零；
   身份项忽略返回值。
5. 当前电量与 698 energy 端口共享同一个读取调用（`GET_0_Energy`，mode 0，
   无 698 会话上下文）。

## 不变式

- display 源文件不出现 OAD 常量、OAD 位运算或 `nd_get`。
- 语义键是方向枚举和身份项枚举。OAD 只出现在组合根端口实现里，用显式
  switch 翻译。
- 不新增按 OID/OAD 查找的表。
- 端口是函数表，`static const`；实例上下文由每次调用显式传入。
- display 的显示缓冲字节与迁移前一致。

## 可观测输出与验收

- 单测 `test_display_data_port`：用假底层函数验证方向和费率、月份偏移到
  OAD 的翻译，身份项到 OAD 的翻译，以及 `no_context` 请求字段。
- display 调用侧由整机仿真执行覆盖：仿真运行 `Display()` 路径，端口未接线
  会在运行时失败。
- `./ci.sh` 绿；stategrid 验收全部 verdict=clean；uart-tx、eeprom、flash
  语料字节一致。

## 非目标

- freeze 和 event 语义端口另立切片。
- `display_oad_to_id` 和 `display_id_to_oad` 是协议侧向 display 查询显示项
  的 OAD 转换，迁移到协议 mapper 属于后续清理；它们不使 display include
  协议头。
- `fr_698_env.h` 的删除和 `void *instance` 清理在 5c。
- 不改 698/645 线协议。
