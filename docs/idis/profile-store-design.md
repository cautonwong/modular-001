# Profile Store 详细设计

捕获值由 `domain/freeze/capture.h` 的 `nd_capture_snapshot_t` 提供；store 只序列化，不取值。

状态：原型 v0.1，2026-11-11。代码在 `targets/idis_ip_meter/cosem/nd_profile_store.c`。

## 1. 目标

为 Billing、LP1、LP2、PQ、事件日志、M-Bus profile 和 control log 提供统一的环形记录存储。复用 `nd_store_t`，不依赖 698 冻结格式，不引入动态内存。

## 2. 数据布局

```text
base_offset
  +0    metadata copy 0 (32 bytes)
  +32   metadata copy 1 (32 bytes)
  +64   slot 0 (slot_size bytes)
  +64+slot_size   slot 1
  ...
```

### 2.1 Metadata

| 偏移 | 长度 | 内容 |
|---|---|---|
| 0 | 4 | magic `IDP1`，大端 |
| 4 | 1 | version = 2 |
| 5 | 2 | slot_size |
| 7 | 2 | capacity |
| 9 | 2 | head，下一个写槽 |
| 11 | 2 | entries，当前记录数 |
| 13 | 17 | reserved，0 |
| 30 | 2 | CRC16，覆盖 0..29 |

### 2.2 Record

| 偏移 | 长度 | 内容 |
|---|---|---|
| 0 | 4 | magic `REC1`，大端 |
| 4 | 1 | version = 2 |
| 5 | 1 | profile status |
| 6 | 2 | year |
| 8 | 1 | month |
| 9 | 1 | day |
| 10 | 1 | hour |
| 11 | 1 | minute |
| 12 | 1 | second |
| 13 | 2 | payload length |
| 15 | 3 | reserved，0 |
| 18 | 2 | CRC16，覆盖 header 0..17 + payload |
| 20 | N | payload |

每个槽固定 `slot_size`，payload 最大 `slot_size - 20`。固定槽简化擦除和随机读，代价是短记录有 padding。

## 3. 状态

```text
head      next write slot, 0..capacity-1
entries   stored records, 0..capacity
oldest    (head + capacity - entries) % capacity
index k   (oldest + k) % capacity
```

append：

1. 校验 payload 长度。
2. 写 record header 和 payload 到 `head`。
3. `head = (head + 1) % capacity`。
4. `entries = min(entries + 1, capacity)`。
5. 写 metadata 主副本和备份副本。

metadata 最后写。掉电发生在步骤 2 和 5 之间时，record 是孤儿，metadata 仍指向旧状态；读路径按 entries 忽略它。主副本损坏时，init 读备份并修复主副本。

read：

1. 校验 index < entries。
2. 计算 slot，读 header 和 payload。
3. 校验 magic、version、长度、CRC。
4. 返回 payload。

reset：

1. `head = 0`，`entries = 0`。
2. 写 metadata。

init：

1. 读 metadata。
2. 校验 magic、version、slot_size、capacity、CRC、head/entries 范围。
3. 失败时写空 metadata，旧 record 被 entries=0 忽略。

## 4. 错误处理

| 条件 | 返回 |
|---|---|
| store 为空、capacity 0、slot_size 太小 | -1 |
| payload 超过槽容量 | -1 |
| store 读/写失败 | -1 |
| index 越界 | -1 |
| magic/version/length/CRC 失败 | -1 |
| 成功 | 0 |

读失败时调用方保留旧缓冲内容，不应使用。

## 5. 内存和并发

- `nd_profile_store_t` 约 20 字节，不含 record buffer。
- 读直接写调用方缓冲，不用 VLA。
- 每个 profile 一个 writer。EEPROM/SPI 驱动不可重入，由 target persistence 串行化。
- 秒/冻结任务写，协议任务读；用短临界区或任务串行化。

## 6. 测试

`tests/unit/test_profile_store.c`：

1. append/read/reopen。
2. 容量 3 写 4 条，保留最新 3 条。
3. reset 清空。
4. 篡改 payload，CRC 拒绝。
5. 篡改主 metadata，init 从备份恢复。

结果：5/5 通过。

## 7. Selective access 和压缩

`nd_ic_profile_generic_get(attr=2)` 接受一个 selector。selector 按 Green Book 的 `Selective-Access-Descriptor` 编码：

```text
SEQUENCE {
    access-selector    Unsigned8,
    access-parameters  Data
}
```

A-XDR 是 `structure(2) { unsigned(selector), <parameter> }`。

| selector | 参数 | 行为 |
|---|---|---|
| 1 | range_descriptor | 按限制对象的值范围选行；`selected_values` 选列 |
| 2 | entry_descriptor | 按 1-based 行号 `from_entry..to_entry` 选行，按列号选列 |

range_descriptor 的限制对象必须在本 profile 的 capture 列表里，支持 date-time、整数、无符号整数、octet-string。行边界包含在内。列号从 1 开始，`to_entry=0` 表示最后一条，`to_selected_value=0` 表示最后一列。没有 selector 时返回全部行和全部列。

压缩是 profile 的可选行为，`nd_idis_profile_config_t.compressed` 控制：

- 普通值：与上一条已传值相同，写 `null-data`。
- 时钟：`date_time(k) == date_time(k-1) + capture_period` 时写 `null-data`。
- 状态：profile status 作为普通 capture 列（`0-0:96.10.1.255`、`.2`、`.4`），值相同写 `null-data`。
- 压缩只作用于同一响应内选中的行；第一条始终完整。

`nd_idis_profile_config_t.delta` 打开 Green Book 的 delta-value encoding：

- 有符号值按差值选 `delta-integer`、`delta-long`、`delta-double-long`。
- 无符号值只在非负差值时选 `delta-unsigned`、`delta-long-unsigned`、`delta-double-long-unsigned`。
- 差值放不进对应类型时退回完整值。
- delta 与 null-data 同时开启时，先判断 null-data，再尝试 delta。

selector 的解析在 target 类里，DLMS 组件只转交原始字节。APDU 的 GET 解析仍未实现，当前测试直接构造 selector。

## 8. 未决问题

1. 固定槽大小按哪个 profile 定，是否需要可变槽。
2. flash 块擦除由 `nd_store_t` 还是 target flash 驱动负责。
3. profile status 的 8 位定义按 IDIS 表 20；当前只透传字节，不解释位。
4. 时间戳是否需要时区/毫秒。
5. record 迁移和版本升级。
