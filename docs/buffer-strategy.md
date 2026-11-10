# 协议缓冲与 pbuf 策略

状态：2026-11-10 草案。

## 结论

不建议现在把 lwIP 的 `pbuf` 移植成 698、645 和 DLMS 的内部编码缓冲。

建议保留 `nd_channel` 作为协议组件的字节流边界，继续使用现有的零拷贝 FIFO 通道。等产品需要以太网或 IP 传输时，再把 lwIP 作为 `infra` 的传输组件接进来，在 lwIP 边界用 `pbuf`，协议内部仍然使用自己的消息和游标。

## 理由

1. 这些协议是字节流协议，不是 IP 包协议。698、645 和 DLMS/HDLC 的帧很小，典型上限 544 字节，不需要多段链式包。
2. 现有路径已经零拷贝。`nd_dl698` 和 `nd_dl645` 通过 `nd_fifo_channel_fifo` 直接使用 UART FIFO，不复制整帧；`nd_channel` 只在组件边界表达读写语义。
3. `pbuf` 解决的是链式包和引用计数，不解决环形缓冲回绕。UART FIFO 是环形缓冲，要把它变成 `pbuf` 仍然需要自定义 `pbuf` 或线性化，零拷贝收益没有想象中大。
4. `pbuf` 带入 lwIP 的内存池、`mem_malloc`、引用计数、`SYS_ARCH_PROTECT` 和配置。目标 RAM 只有 24 KB 级的固定 arena，增加一套网络缓冲生命周期会挤压现有 698/645/DLMS 上下文。
5. 组件契约不应该绑定 lwIP 类型。domain 和 protocol 组件如果直接使用 `struct pbuf`，未来换网络栈或换传输都要改协议代码。

## 什么时候 pbuf 合适

- 产品需要 DLMS over IP、698 over TCP、Modbus TCP 或以太网升级。
- 系统已经引入 lwIP，IP 层和网络缓冲生命周期本来就要管理。
- 需要跨多个网络层分片、聚合或引用同一块数据。

在这些场景里，`pbuf` 应该停留在 lwIP 适配层，通过 `nd_channel` 或 `nd_buf` 暴露给协议组件。

## 建议的缓冲契约

如果后续确实需要多段缓冲，先定义传输无关的契约，再提供 pbuf 后端。

```c
typedef struct nd_buf {
    uint8_t *data;
    size_t len;
    size_t cap;
    void *owner;
    void (*release)(struct nd_buf *buf);
} nd_buf_t;
```

多段场景再加链：

```c
typedef struct nd_buf_chain {
    nd_buf_t *first;
    size_t total_len;
} nd_buf_chain_t;
```

协议组件只依赖 `nd_buf` 或 `nd_buf_chain`。实现可以是：

- 连续静态缓冲。
- UART FIFO 的连续窗口。
- lwIP `pbuf` 适配器。
- DMA 描述符适配器。

这样 pbuf 是一个可替换后端，而不是协议层的硬依赖。

## 迁移建议

1. 保持当前 `nd_channel` 和零拷贝 FIFO 通道。
2. 698/645 继续用现有 FIFO 窗口，不引入 pbuf。
3. DLMS 产品化时先用同样的通道和上下文，不引入 pbuf。
4. 只有新增 IP 传输产品时，才在 `infra/net/lwip` 中加入 lwIP，并实现 `nd_buf` 到 `pbuf` 的适配。
5. 如果实测发现某条路径复制开销显著，再用 `nd_buf` 替换该路径的缓冲，不整体重写协议。

## 验收标准

- 协议组件不 include lwIP 头。
- `pbuf` 只出现在 `infra/net/lwip` 适配层。
- 698/645 的零拷贝路径没有新增整帧复制。
- 新增 IP 产品只新增传输组件和产品组合根，不修改协议解析器。
