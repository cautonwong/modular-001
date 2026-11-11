# DLMS Association 和 Security 原型

状态：原型 v0.1，2026-11-11。代码在 `components/protocol/dlms/src/nd_dlms_assoc.c` 和 `nd_dlms_security.c`。

## 1. 范围

本原型只验证关联状态机、HLS 验证点、SAP 访问和帧计数器重放。它不解析 AARQ/AARE 字节，不做 GCM 加密，不实现完整 HLS。

## 2. 关联状态机

```text
IDLE
  -> begin(NONE/LLS)       -> ASSOCIATED
  -> begin(HLS_*)          -> HLS_CHALLENGE
HLS_CHALLENGE
  -> hls_verify(true)      -> ASSOCIATED
  -> hls_verify(false)     -> IDLE
ASSOCIATED
  -> release()             -> RELEASED
RELEASED
  -> begin()               -> AARQ -> ...
```

`can_access` 只有在 `ASSOCIATED` 且 SAP 匹配时返回真。

## 3. AARQ 输入

```c
typedef struct {
    uint8_t client_sap;
    uint8_t auth;
    uint8_t security_policy;
    uint8_t security_suite;
    uint16_t max_rx_pdu;
    uint16_t max_tx_pdu;
    uint8_t client_system_title[8];
} nd_dlms_aarq_t;
```

校验：

- `auth <= HLS_ECDSA`
- `security_policy <= 3`
- `security_suite <= 1`
- PDU 非 0

## 4. 安全帧计数器

```c
int nd_dlms_security_accept_fc(nd_dlms_security_ctx_t *ctx,
                               uint32_t frame_counter, int broadcast);
uint32_t nd_dlms_security_next_tx(nd_dlms_security_ctx_t *ctx);
```

单播和广播各自维护 last 和 valid 标志。第一次接受任意值，之后只接受严格递增。重放返回 -1。

`next_tx` 返回当前 TX 计数再递增。到达 `UINT32_MAX` 后停在最大值，调用方必须重新关联或换密钥。

## 5. 测试

`tests/unit/test_dlms_assoc.c`：

1. NONE 直接关联。
2. HLS 进入 challenge，验证后关联。
3. HLS 拒绝回到 IDLE。
4. release 和非法 AARQ。
5. 单播/广播重放拒绝。
6. TX 计数递增。

结果：6/6 通过。

## 6. 未做

1. AARQ/AARE APDU 编解码。
2. HLS GMAC/SHA-256/ECDSA 真实计算。
3. AES-GCM 加解密和密钥派生。
4. 密钥传输/key agreement。
5. SAP 表和 Association LN 对象。
6. 安全策略到访问权限的完整矩阵。

## 7. 下一步

1. 用 `nd_axdr` 写 AARQ/AARE 最小 TLV。
2. 把 `nd_crypto_port_t` 注入关联，完成 HLS challenge/response。
3. 用标准向量验证 GCM 和帧计数器。
4. 把 `nd_dlms_assoc_can_access` 接到 `nd_cosem_port` 的 GET/SET/ACTION 前。
