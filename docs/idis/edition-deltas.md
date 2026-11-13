# DLMS 版本差异记录

IDIS Pack 3 文档引用 DLMS Blue Book Ed 12.2 和 Green Book Ed 8.2。
本地只有 Blue Book Ed14 V1.0（623 页）和 Green Book Ed10 V1.0（553 页）。
实现按本地版本读机制，遇到行为差异以 IDIS 要求为准。

Blue Book 只定义接口类和 OBIS 结构，不定义这台表要实例化哪些 OBIS。因此 IDIS 对象模型里的 OBIS 冲突不是 IDIS 与 Blue Book 的冲突，而是 IDIS 文档内部或同一份对象模型内部的冲突。

## Blue Book 类版本

| 接口类 | IDIS 版本 | Blue Book Ed14 当前版本 | 读法 |
|---|---|---|---|
| Data，IC 1 | v0 | v0 | 4.3.1 |
| Register，IC 3 | v0 | v0 | 4.3.2 |
| Extended register，IC 4 | v0 | v0 | 4.3.3 |
| Demand register，IC 5 | v0 | v0 | 4.3.4 |
| Register activation，IC 6 | v0 | v0 | 4.3.5 |
| Profile generic，IC 7 | v1 | v1 | 4.3.6 |
| Clock，IC 8 | v0 | v0 | 4.5.1 |
| Script table，IC 9 | v0 | v0 | 4.5.3 |
| Special days table，IC 11 | v0 | v0 | 4.5.4 |
| Association LN，IC 15 | v3 | v3 | 4.4.4 |
| SAP assignment，IC 17 | v0 | v0 | 4.4.5 |
| Image transfer，IC 18 | v0 | v0 | 4.4.6 |
| IEC local port setup，IC 19 | v0 | v0 | 4.7.1 |
| Activity calendar，IC 20 | v0 | v0 | 4.5.5 |
| Register monitor，IC 21 | v0 | v0 | 4.5.6 |
| Single action schedule，IC 22 | v0 | v0 | 4.5.7 |
| IEC HDLC setup，IC 23 | v1 | v1 | 4.7.2 |
| Modem configuration，IC 27 | v1 | v1 | 4.7.4 |
| Auto answer，IC 28 | v2 | v2 | 4.7.5 |
| Auto connect，IC 29 | v2 | v2 | 4.7.6 |
| Push setup，IC 40 | v1 | v2 | 读 5.4.10 的 v1 |
| TCP-UDP setup，IC 41 | v0 | v0 | 4.9.2 |
| IPv4 setup，IC 42 | v0 | v0 | 4.9.3 |
| MAC address setup，IC 43 | v0 | v0 | 4.9.4 |
| PPP setup，IC 44 | v0 | v0 | 4.9.5 |
| GPRS modem setup，IC 45 | v0 | v0 | 4.9.6 |
| GSM diagnostic，IC 47 | v0 | v0 | 4.9.8 |
| IPv6 setup，IC 48 | v0 | v0 | 4.9.9 |
| Security setup，IC 64 | v1 | v1 | 4.4.7 |
| Disconnect control，IC 70 | v0 | v0 | 4.5.8 |
| Limiter，IC 71 | v0 | v0 | 4.5.9 |
| M-Bus client，IC 72 | v1 | v1 | 4.8.3 |
| M-Bus master port setup，IC 74 | v0 | v0 | 4.8.5 |
| G3-PLC MAC counters，IC 90 | v1 | v1 | 4.13.3 |
| G3-PLC MAC setup，IC 91 | v1 | v2 | 读 5.13.6 的 v1 |
| G3-PLC 6LoWPAN，IC 92 | v1 | v2 | 读 5.13.7 的 v1 |
| NTP setup，IC 100 | v0 | v0 | 4.9.7 |
| Function control，IC 122 | v0 | v0 | 4.4.10 |

## Green Book 差异点

| 主题 | Green Book Ed10 位置 | 处理 |
|---|---|---|
| A-XDR 和数据类型 | 9.1.4.5 | 按 Ed10 实现，IDIS 的对象类型优先 |
| 关联和服务 | 4.5、9.1.3、9.1.4、9.1.7 | 按 Ed10 实现，IDIS 的服务集和 SAP 优先 |
| 安全 | 9.2 | 只实现 IDIS 要求的安全套件 0 和 1 |
| IP 传输 | 7.3 UDP、7.4 TCP | 按 Ed10 wrapper 实现 |
| HDLC | 8 | 按 Ed10 帧格式实现 |
| 通信 profile | 10 | 只取 IDIS 定义的 IP/HDLC/SMS 子集 |
| AARQ 样例 | 11、12 | 用作 host 测试向量 |

## 需要确认的差异

1. Push setup v2 的 `push_protection_parameters` 编码可能和 v1 不同。IDIS 用 v1，按 Blue Book 5.4.10。
2. G3 MAC setup v2 的属性可能与 v1 不同。IDIS 用 v1，按 Blue Book 5.13.6。
3. G3 6LoWPAN v2 的属性可能与 v1 不同。IDIS 用 v1，按 Blue Book 5.13.7。
4. Green Book Ed10 的 AARQ/AARE 样例可能包含 IDIS 不要求的字段。测试向量只取与 IDIS Ed8.2 兼容的部分。
5. 安全套件的算法组合以 Green Book 9.2.3.7 为准，但只启用 IDIS 要求的 suite 0 和 suite 1。
