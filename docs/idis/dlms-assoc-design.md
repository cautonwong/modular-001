# DLMS Association 和 Security 原型

状态：原型 v0.1，2026-11-11。代码在 `components/protocol/dlms/src/nd_dlms_assoc.c` 和 `nd_dlms_security.c`。

## 1. 范围

本原型验证关联状态机、HLS 验证点、SAP 访问、帧计数器重放和 AARQ/AARE 最小 APDU。它不做 GCM 加密，不实现完整 HLS。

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

## 5. AARQ/AARE 编码

`nd_dlms_apdu_encode_aarq` 和 `nd_dlms_apdu_decode_aarq` 实现 LN referencing、no ciphering 的 AARQ：

- application-context-name：`A1 09 06 07 60 85 74 05 08 01 01`
- LLS/HLS：`8A 02 07 80`、`8B 07 ...`、`AC 0A 80 08` + 8 字节认证值
- user-information：`BE 10 04 0E` + 14 字节 InitiateRequest
- 认证机制 OID 最后字节：LLS 1，HLS GMAC 5，HLS SHA-256 6，HLS ECDSA 7
- max PDU 编码在 InitiateRequest 最后两字节

编码结果和 Green Book Ed10 表 119 的三组向量逐字节一致：

1. 无安全：31 字节。
2. LLS：54 字节，密码 `12345678`。
3. HLS GMAC：54 字节，challenge `K56iVagY`。

解码支持上述三类 AARQ，并拒绝短帧和错误 tag。

AARE 支持 LN/no ciphering 的成功响应：

- 无安全/LLS：`61 29 ... A2 03 02 01 00 A3 05 A1 03 02 01 00 BE 10 ...`，41 字节。
- HLS GMAC：`61 42 ... A3 05 A1 03 02 01 0E 88 02 07 80 89 07 ... 05 AA 0A 80 08 ...`，66 字节。
- HLS 响应 challenge 为 `P6wRJ21F`。

AARE 编码结果与 Green Book Ed10 表 121 的成功向量逐字节一致。

## 6. 测试

`tests/unit/test_dlms_assoc.c`：6 个状态机/计数器测试。
`tests/unit/test_dlms_apdu.c`：8 个 AARQ/AARE 向量/往返/错误帧测试。

合计 14 个测试通过。

## 7. 未做

1. HLS GMAC/SHA-256/ECDSA 真实计算。
3. AES-GCM 加解密和密钥派生。
4. 密钥传输/key agreement。
5. SAP 表和 Association LN 对象。
6. 安全策略到访问权限的完整矩阵。

## 8. 下一步

1. 把 `nd_crypto_port_t` 注入关联，完成 HLS challenge/response。
3. 用标准向量验证 GCM 和帧计数器。
4. 把 `nd_dlms_assoc_can_access` 接到 `nd_cosem_port` 的 GET/SET/ACTION 前。
