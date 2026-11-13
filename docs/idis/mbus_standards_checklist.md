# M-Bus 标准核对清单

M-Bus 部分依赖 EN 13757 和 EN 60870-5。父目录里没有这些标准，只有 IDIS 和 DLMS 文档。
下面列出实现前必须拿到的章节，以及拿到后要核对的内容。

| 标准 | 需要的章节 | 用途 | 状态 |
|---|---|---|---|
| EN 13757-2 | 物理层和链路层，两线总线，电平，冲突检测 | wired M-Bus 物理层 | 缺 |
| EN 13757-3 | 应用层，VIF/VIFE，数据记录，加密模式 5/7，表 48 和 clause 9.4.6.6 表 51，键更换 9.7 | wired M-Bus 应用层和加密 | 缺 |
| EN 13757-4 | C1/C2、T1/T2 模式，FT3，SND-IR/CNF-IR，Annex E 安装时序 | wireless M-Bus | 缺 |
| FprEN 13757-7:2016 | Annex A SITP，A.3 CI 字段，A.4 SITP 结构，A.7 wrapping | M-Bus 键传输 | 缺 |
| EN 60870-5-1 | FT1.2 和 FT3 格式类 | 帧格式 | 缺 |
| EN 60870-5-2 | 报文结构 | 帧结构 | 缺 |

## 拿到标准后要核对

1. 模式 5 的 16 字节初始化向量，prEN 13757-3 2017 表 48。
2. 模式 7 的 12 字节初始化向量，prEN 13757-3 2017 clause 9.4.6.6 表 51。
3. AES-CBC 和 AES-GCM 在 M-Bus 帧上的认证字段和填充规则。
4. `transfer_key` 的 SITP 块编码，A.4 结构。
5. M-Bus 帧通过 SND-UD2/RSP-UD 和 CI 字段的封装，A.3。
6. SITP 块的 wrapping 机制，A.7。
7. wireless 安装 SND-IR/CNF-IR 的时序和超时，EN 13757-4 Annex E。
8. wired 总线的冲突检测、重试和最大帧长。
9. VIF/VIFE 到 COSEM scaler_unit 的完整映射表。
10. 键更换流程 9.7 和 `encryption_key_status` 状态迁移。

## 已实现的 COSEM/domain 部分

1. `domain/mbus/mbus_client.c`：4 通道 client、安装/卸载、值读取、身份一致性校验、告警/时钟命令、密钥状态机。
2. `nd_ic_mbus_client.c`：IC72 属性 1–14、方法 1–8（帧编码留给 link driver）。
3. `nd_ic_mbus_value.c`：4×8 个 class 4 值对象，value/scaler_unit/status/capture_time，scaler_unit 可 SET。
4. `nd_ic_mbus_port_setup.c`：IC74 两个端口对象，comm_speed 默认 2400 baud。
5. M-Bus load profile 的捕获列已非 null；值来自 `nd_mbus_port_t.read`。

## 当前能确定的部分

1. wired 2400 b/s，E,8,1，两线双向。
2. wireless C1/C2、T1/T2，FT3，至少缓冲 10 条消息。
3. M-Bus client 的 8 个方法：`slave_install`、`slave_deinstall`、`capture`、`reset_alarm`、`synchronize_clock`、`data_send`、`set_encryption_key`、`transfer_key`。
4. 模式 0 不加密，模式 5 AES-CBC，模式 7 AES-GCM。
5. `encryption_key_status` 属性 14 的状态机。
6. SITP 由 E-meter 透明转发，不解析内容。
