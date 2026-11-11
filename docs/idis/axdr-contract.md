# IDIS P3 A-XDR 契约

状态：2026-11-11。本文定义 `nd_axdr.h` 冻结前必须确认的编码规则，不实现编解码器。

来源：Green Book Ed10 的 `Data ::= CHOICE`、`TypeDescription ::= CHOICE`，IEC 61334-6。

## 1. 类型标签

| 标签 | 类型 | 负载 |
|---|---|---|
| `0x00` | null-data | 无 |
| `0x01` | array | 元素个数 + 元素 |
| `0x02` | structure | 成员个数 + 成员 |
| `0x03` | boolean | 1 字节，0/1 |
| `0x04` | bit-string | 未用位数 + 字节 |
| `0x05` | double-long | 4 字节有符号 |
| `0x06` | double-long-unsigned | 4 字节无符号 |
| `0x09` | octet-string | 长度 + 字节 |
| `0x0A` | visible-string | 长度 + 字节 |
| `0x0C` | utf8-string | 长度 + 字节 |
| `0x0D` | bcd | 1 字节 |
| `0x0F` | integer | 1 字节有符号 |
| `0x10` | long | 2 字节有符号 |
| `0x11` | unsigned | 1 字节无符号 |
| `0x12` | long-unsigned | 2 字节无符号 |
| `0x13` | compact-array | 类型描述 + octet-string |
| `0x14` | long64 | 8 字节有符号 |
| `0x15` | long64-unsigned | 8 字节无符号 |
| `0x16` | enum | 1 字节 |
| `0x17` | float32 | 4 字节 |
| `0x18` | float64 | 8 字节 |
| `0x19` | date-time | 12 字节 |
| `0x1A` | date | 5 字节 |
| `0x1B` | time | 4 字节 |
| `0x1C` | delta-integer | 1 字节 |
| `0x1D` | delta-long | 2 字节 |
| `0x1E` | delta-double-long | 4 字节 |
| `0x1F` | delta-unsigned | 1 字节 |
| `0x20` | delta-long-unsigned | 2 字节 |
| `0x21` | delta-double-long-unsigned | 4 字节 |
| `0xFF` | dont-care | 无 |

## 2. 长度编码

1. `0x00` 到 `0x7F`：单字节长度。
2. `0x80`：保留，不使用。
3. `0x81` 到 `0x84`：后续 1 到 4 字节大端长度。
4. 数组和结构的元素个数也用同一规则，不是固定 `u8`。

## 3. 字段编码

| 类型 | 编码 |
|---|---|
| 整数 | 大端补码 |
| 无符号 | 大端 |
| boolean | `0x00` 假，`0x01` 真 |
| bit-string | 第一字节是最后一个字节未用位数，随后是位 |
| octet/visible/utf8 | 长度 + 原始字节 |
| date-time | year u16，month/day/day_of_week/hour/minute/second/hundredths 各 u8，deviation i16，status u8 |
| date | year u16，month/day/day_of_week 各 u8 |
| time | hour/minute/second/hundredths 各 u8 |
| float32/64 | 4/8 字节，按 IEEE 754 大端 |
| bcd | 1 字节 packed BCD |
| null/dont-care | 只有标签，无负载 |

## 4. 读写语义

1. 写入器容量不足时置 `err`，不部分写入，不返回成功。
2. 读取器越界时置 `err`，返回 0，调用方必须检查 `nd_axdr_reader_ok`。
3. 读取器不跳过未知标签。未知标签直接失败。
4. 数组/结构嵌套深度上限由调用方传入，默认 8。
5. 编码器不分配内存，所有缓冲由调用方提供。
6. 类处理器只通过 writer 写属性值，不直接操作 APDU 字节。

## 5. 当前头文件缺口

`nd_axdr.h` 现在只有无标签的原始读写，缺少：

1. `nd_axdr_put_tag` / `nd_axdr_get_tag`。
2. `nd_axdr_put_length` / `nd_axdr_get_length`。
3. `nd_axdr_put_array` / `nd_axdr_put_structure` / 对应的 begin/end。
4. `nd_axdr_put_datetime` / `nd_axdr_get_datetime`。
5. 错误码区分 `overflow`、`underflow`、`bad_tag`、`bad_length`。

在这些缺口关闭前，`nd_axdr.h` 不能标为 frozen。

## 6. 最小测试向量

| 值 | 编码 |
|---|---|
| null | `00` |
| boolean true | `03 01` |
| unsigned 0x12 | `11 12` |
| long-unsigned 0x1234 | `12 12 34` |
| double-long-unsigned 0x01020304 | `06 01 02 03 04` |
| octet-string "AB" | `09 02 41 42` |
| structure {unsigned 1, octet-string "A"} | `02 02 11 01 09 01 41` |
| array of 2 unsigned | `01 02 11 01 11 02` |

这些向量先写成 host 测试，再实现标签层。

## 7. 不在本期

1. compact-array 的完整实现。
2. float 的算术，只做字节透明传输。
3. 超过 4 字节的长度。
4. 压缩编码和选择性访问的 A-XDR 组合。
