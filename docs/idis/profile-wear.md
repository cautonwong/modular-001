# IDIS profile flash 写入放大

状态：2026-11-13。结论来自当前 `nd_profile_store_append`、`nd_sector_store`、`nd_idis_profile_table.c` 和 `tests/unit/test_profile_wear.c`。

## 1. 当前写入路径

一次 profile capture 写两块：

1. 记录头和记录数据，合并成一次 store 写，最多 128 B。
2. metadata，每 128 次 capture 写两份 32 B 副本；正常 300 s 周期不强制同步，掉电或退出时只额外写一次。

记录写入空白 slot 时，`nd_sector_store` 检测目标字节全是 0xFF，直接写，不擦除扇区。metadata 变化时才擦除。

## 2. 扇区批量擦除

profile 的 slot 大小为 128 B，NOR 扇区为 4 KiB，因此每 32 个 slot 属于一个扇区。`nd_profile_store_set_sector_slots()` 在扇区边界先擦除整个扇区，然后连续写 32 条空白记录。

slot 0 所在扇区同时存放 metadata，因此 slot 0 不批量擦除；每轮环形回绕时这 32 个 slot 仍逐条擦除。

平均每次 capture：

```text
每轮 1152 条记录：
  slot 0 扇区       32 次擦除
  其余 35 个扇区    35 次擦除
  小计              67 次擦除 / 1152 = 0.058 次/capture
metadata            2 次擦除 / 128 = 0.016 次/capture
合计                约 0.074 次擦除/capture
```

## 3. 按周期估算

| profile | 周期 | 写满后每天 capture | 每天擦除 | 100k 擦除寿命 |
|---|---:|---:|---:|---:|
| Billing | 手动 | 0 | 0 | 不适用 |
| LP1 | 900 s | 96 | 约 7.1 | 很长 |
| LP2 | 86400 s | 1 | 约 0.1 | 很长 |
| PQ | 60 s | 1440 | 约 106 | 约 943 天 |
| M-Bus load 1..4 | 3600 s | 96 total | 约 7.1 | 很长 |
| 事件日志 | 事件触发 | 不定 | 每次约 1 | 取决于事件率 |

PQ 从原来的约 17 天提升到约 2.6 年。剩余瓶颈是回绕时 slot 0 扇区逐条擦除；把它移出 metadata 扇区还能再降低约一半。

## 4. 掉电恢复

- 记录头带 16 位 sequence、长度和 CRC。
- metadata 带 generation、head、entries 和 CRC，双副本。
- 每次 append 立即写记录，metadata 延迟最多 128 次。
- 上电时先读 metadata，再从所有 slot 扫描有效记录，按 sequence 和 generation 恢复 head、entries 和下一个 sequence。
- 恢复只保留以最新记录结尾的连续有效段。扇区擦除中途掉电留下的洞不会把更老的记录错误地当成最新记录。
- reset 把 generation 提升到当前 sequence，旧记录不会被恢复。
- 掉电最多丢失正在写的那一条记录；已写入且 CRC 有效的连续记录可以恢复。

## 5. 测试

`tests/unit/test_profile_wear.c` 用 4 KiB 扇区模拟 70 次 capture：首轮在扇区边界擦除一次，回绕后覆盖 slot 时逐条擦除，总擦除次数不超过 12。`tests/unit/test_profile_store.c` 覆盖 metadata 落后、主 metadata 损坏、reset 后旧记录不复活。

## 6. 剩余策略

要把 PQ 再提高一个数量级，需要：

1. 把 metadata 移到 EEPROM，释放 slot 0 所在扇区做批量擦除。
2. 把 PQ 记录改存到更大的外部 flash 区域或降低采样率，需要产品确认。
3. 用 RAM 缓存整个扇区，进一步减少擦除次数；代价是掉电窗口变大。
