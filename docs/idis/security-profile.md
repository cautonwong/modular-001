# IDIS P3 安全准备说明

状态：2026-11-11。本文只定安全边界、密钥所有权、帧计数器顺序和验收材料，不实现 HLS/GCM。

来源：IDIS P3 IP Profile 9.4，Green Book Ed10 9.2.7.4、11.5/11.6。

## 1. 安全上下文

IDIS 有两个安全设置对象：

| 对象 | OBIS | 用途 |
|---|---|---|
| Security setup | `0-0:43.0.0.255` | 管理关联和预建立关联 |
| Security setup CIP | `0-0:43.0.1.255` | 可选 CIP 客户端关联 |

每个上下文有独立的密钥和帧计数器。全表只有一个 master key。

## 2. 认证机制

| mechanism_id | 名称 | 用途 |
|---|---|---|
| 0 | no authentication | 公共/调试 |
| 1 | LLS | 本地/兼容 |
| 5 | HLS GMAC | IDIS 必做 |
| 6 | HLS SHA-256 | IDIS 必做 |
| 7 | HLS ECDSA | IDIS 必做 |

安全套件首期只做 suite 0，AES-GCM-128。suite 1 的 ECDSA 签名/验签在阶段 4 评估。

HLS 关联建立按 Green Book 9.2.7.4。pass 3/4 使用 global unicast encryption key 和 authentication key。HLS 下 LLS secret 和 `change_HLS_secret` 不参与。

## 3. 密钥所有权

| 密钥 | 生命周期 | 建议存储 | 备注 |
|---|---|---|---|
| master key | 设备级 | ESAM 优先 | 唯一，key_transfer/key_agreement 更新 |
| global unicast encryption key | 持久 | ESAM 优先 | 每个安全上下文一套 |
| global broadcast encryption key | 持久 | ESAM 优先 | 广播 |
| authentication key | 持久 | ESAM 优先 | GMAC/SHA-256 |
| dedicated unicast key | 单次关联 | RAM | 关联关闭销毁，FC 归零 |
| CIP authentication key | 持久 | ESAM/EEPROM | 可选 CIP |
| CIP global unicast key | 持久 | ESAM/EEPROM | 可选 CIP |
| digital signature key pair | 持久 | ESAM | ECDSA |
| key agreement key pair | 持久 | ESAM | key_agreement |

决策：

1. 长期密钥不放普通 EEPROM 明文。ESAM 容量不够时，才用受保护 EEPROM 分区，并记录风险。
2. 密钥只通过 target security adapter 访问，DLMS 组件只拿 `nd_crypto_port_t` 的运算接口。
3. `nd_dlms_security_ctx_t` 不持有明文长期密钥；target key store 按 key_id 取用。
4. dedicated key 只放 RAM，关联关闭时清零。

## 4. 帧计数器

IDIS 表 47 要求每个安全上下文存：

| 计数器 | 方向 | 持久化 |
|---|---|---|
| FCTxu | unicast TX | EEPROM，双副本 |
| FCRxu | unicast RX | EEPROM，双副本 |
| FCRxb | broadcast RX | EEPROM，双副本 |

规则：

1. 全局密钥变更时对应 FCRx 清零。
2. dedicated key 的 FC 在 meter 内部，关联建立时归零，关联关闭销毁，不通过 COSEM 暴露。
3. 公共客户端只能读 FCRxu/FCRxb，不能写。
4. TX 计数器在发送前持久化。写失败则拒绝发送。
5. RX 计数器在认证通过后、处理 payload 前持久化。写失败则拒绝该帧。
6. 计数器到达 `UINT32_MAX` 后必须换密钥或重新关联。

## 5. 关联策略

| 客户端 | 可访问 |
|---|---|
| Management | security setup 全部属性/方法、key_transfer、key_agreement |
| Pre-established | global unicast/broadcast/auth、Data Notification |
| Public | 只读 FCRxu/FCRxb 和其他公共对象 |
| CIP | 独立 security setup，独立 FC |

`client_system_title` 规则：

1. 远程 Management 的 title 从 AARQ 复制到 security setup 属性。
2. 本地 Management 的 title 只用于本地口，不写属性。
3. Pre-established 使用 security setup 里存的 title。
4. Public 本地口不传 title。

## 6. Crypto port 边界

```c
typedef struct {
    void *ctx;
    int (*aes_gcm_encrypt)(...);
    int (*aes_gcm_decrypt)(...);
    int (*sha256)(...);
    int (*ecdsa_verify)(...);
    int (*random)(...);
} nd_crypto_port_t;
```

责任划分：

- `components/protocol/dlms`：APDU 安全头、FC 校验、HLS 流程、错误码。
- target security adapter：密钥查找、ESAM 命令、密钥生命周期、FC 持久化。
- `infra/security/crypto`/ESAM：AES-GCM、SHA-256、ECDSA、随机数。
- 类处理器不直接接触密钥。

## 7. 验收材料

1. Green Book 表 119 的 AARQ 向量。
2. Green Book 表 121 的 AARE 向量。
3. AES-GCM 标准向量。
4. HLS GMAC/SHA-256/ECDSA 的关联向量。
5. FC 重放、掉电、密钥变更后清零测试。
6. 公共/管理/预建立/CIP 的访问矩阵测试。

## 8. 待确认

1. ESAM 是否支持全部密钥和 ECDSA，容量和命令集。
2. Cortex-M0 上 AES-GCM/SHA-256/ECDSA 的时间和临时 RAM。
3. HLS pass 3/4 的精确密钥派生和 challenge 处理。
4. 生产密钥注入和工装流程。
5. suite 1 是否首期实现。
