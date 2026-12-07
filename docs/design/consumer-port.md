# 组件端口通用写法：消费者定义，组合根显式实现

状态：提案。2026-11-30。
范围：所有需要外部能力的组件。本文只写端口、分派和边界，不写目录模型。

## 1. 规则

1. 需要能力的组件是消费者。消费者定义端口。
2. 端口头文件放在消费者组件里：协议端口在 `components/protocol/<protocol>/`，服务端口在 `components/services/<name>/`，共享能力端口在 `components/core/ports/`。`application/`、`application/ports`、`application/adapters` 是禁用路径，不再是端口位置。
3. 组合根实现端口。组合根是唯一同时看见消费者和实现的地方。
4. 端口方法表达语义动作，不表达设备类型、寄存器或线协议。协议端口不表达 UART、PLC、IR 或任何收发字节的传输动作。传输由 target 负责。方法数保持 1 到 8 个，按能力或对象类分组。
5. 组合根的实现用显式 `switch` 或 `if`。每个 case 直接调用 domain 或 infra。运行时没有按 key 查找的数据表。
6. 端口在构造时注入一次。`void *ctx` 不透明。没有绑定函数，没有文件级可变指针。
7. 消费者只 include 自己的端口头和 foundation。消费者不 include infra、target 或 platform；`application/` 路径被门禁拒绝。
8. 终态没有通用对象访问 API。`nd_get`、`nd_set`、`nd_action`、`resource_map_698`、`CommTab` 这类按 OAD 或 DI 查数据的接口在终态不存在。645 也走消费者端口。

## 2. 端口放在哪

端口跟着消费者走，不跟实现走。

| 消费者 | 端口位置 | 实现位置 |
| --- | --- | --- |
| services 用例 | `components/services/<name>/<capability>_port.h` | `targets/<t>/app/<capability>_adapter.c` |
| `components/protocol/dl698` | `components/protocol/dl698/nd_dl698_object_port.h`（新增） | `targets/<t>/app/dl698_object_port.c` |
| `components/protocol/dl645` | `components/protocol/dl645/nd_dl645_object_port.h`（新增） | `targets/<t>/app/dl645_object_port.c` |
| 跨层共享能力（存储、平台、资源、表计基座、管线视图） | `components/core/ports/<capability>.h` | `targets/<t>/app/` 的对应适配器 |
| `components/services/mbus` | `components/services/mbus/` 下的公开端口头（新增） | `targets/<t>/app/mbus_adapter.c` |
| `infra/drivers/metering/rn8209` | `infra/drivers/metering/rn8209/rn8209.h` 的 bus 端口 | `targets/<t>/board/board_rn8209.c` |
| domain 聚合 | `domains/<context>/<aggregate>_port.h` | `targets/<t>/app/` 或 `infra/` 的具体实现 |

`components/core/ports` 是共享能力端口的例外：同一能力同时被多个层（如协议组件和 target）消费时，端口头放在 core 层，实现仍在组合根，调用方各自 include core；不因此放宽任何 FORBIDDEN 边。

`targets/<t>` 是组合根。它把端口结构填好，传给消费者的构造函数。一个协议引擎实例对应一个 link。target 负责 UART、PLC、IR 的收发，把字节喂给引擎，取回应答后发送。协议不定义传输端口。

表中的协议端口已经落地：698 的 object/record/report/security/esam/connect 端口和 645 的 object 端口都在各自协议组件里；表格里的“新增”是本文提案时的状态。端口跟着消费者走，组件目录是否调整不在本文范围。

## 3. 端口形状

```c
typedef struct {
    void *ctx;
    int (*read)(void *ctx, const nd_example_req_t *req, nd_example_rsp_t *rsp);
    int (*write)(void *ctx, const nd_example_req_t *req, nd_example_rsp_t *rsp);
} nd_example_port_t;
```

规则。

- `ctx` 不透明。头文件不解释它指向什么。
- 方法按语义动作命名。不要 `dev_ops`、`ioctl`、`board_ops`。
- 返回值用 `int`，0 表示成功，负数表示失败。
- 请求和响应是值对象。协议端口的类型由协议定义，不出现 domain 类型。
- 端口头文件独立可编译，只 include 标准头和自己的类型。
- 端口是固定接口，不是按 key 查找的数据表。

## 4. 组合根显式分派

```c
static int board_read(void *ctx, const nd_example_req_t *req,
                      nd_example_rsp_t *rsp)
{
    switch (req->oid) {
    case 0x0000:
        return domain_example_read_total(ctx, req, rsp);
    case 0x0100:
        return infra_example_read_cached(ctx, req, rsp);
    default:
        rsp->dar = -DAR_OBJECT_NOT_EXIST;
        return -1;
    }
}
```

每个 case 显式调用 domain 或 infra。错误在组合根翻译成协议要的返回码。组合根只做翻译和分派，不放业务规则。

## 4.1 内部模块不共用协议端口

display、freeze、event 这类内部模块不 include 协议端口，也不复用组合根的协议端口适配。

- 每个内部消费者定义自己的语义端口。display 的显示项端口、freeze 的冻结查询端口、event 的事件查询端口各自独立。
- 组合根实现这些端口。它可以把同一个 domain 或 infra 调用接到多个端口上。
- OAD 是 698 的线键，只在协议端口边界出现。内部模块用 domain key 或值对象。
- 同一个数据被协议和内部模块同时需要时，共享 domain 或 infra 调用，不共享协议端口。
- 禁止通用 `read_oad` 或 `nd_get` 查找。内部模块不做 OAD 分派。

例子。display 需要总电能时调用 domain 的电能读操作，698 的 energy 端口也调用同一个读操作。freeze 需要日冻结时调用冻结查询端口，698 的 freeze 端口也调用同一个查询。event 同理。

终态不保留 `nd_get` 及其宏。`resource_map_698` 和 `CommTab` 在 645 迁移完成后删除。

## 5. 无表规则

禁止。

- 按 OID、DI 或命令码索引的 handler 数组。
- `CommTab` 这类 DI 到地址和格式的数据表。
- `lookup(key)`、`dispatch_table[]`、按 key 索引的函数指针数组。
- 协议层持有业务映射。

允许。

- 端口结构。它是固定接口，不是按 key 查找。
- 组合根里的显式 `switch` 或 `if`。
- 构建期生成器生成的显式 `switch`。生成物签入、可 review，运行时没有表。
- 不是分派的 const 数据。引脚表、校准表、布局表、`product.toml`、`component.yaml`。

端口和表的区别。

- 端口是固定的语义方法集合。方法数少，签名固定，调用点能看到。
- 表是按 key 查 handler。key 增长时表增长，调用点看不到业务映射。

## 6. 生命周期

1. 组合根创建产品上下文，包括 arena、domain 聚合和 infra 驱动。
2. 组合根初始化端口结构。`ctx` 指向产品上下文，函数指针指向本文件的实现。
3. 组合根把 `const` 端口指针传给消费者的构造函数。
4. 消费者保存端口指针，收到输入后调用 `port->method(port->ctx, ...)`。
5. 组合根把请求翻译成 domain 或 infra 调用，填应答。
6. 协议引擎的输入是 target 喂进来的字节或帧，输出是 target 提供的应答缓冲。引擎不调用 UART、PLC 或 IR 的收发函数。

端口先于第一次使用注入。没有绑定函数，没有全局 `bound`。

## 7. 边界和门禁

- 消费者只 include 自己的端口头和 foundation。协议 include domain 必须失败。
- 组合根 include 端口头和实现。它是唯一同时认识两边的地方。
- `check:components` 和 `check:layers` 的方向检查覆盖消费者到实现的反向 include，按组件的 layer 判定。
- 消费者组件的公开函数由 `check:product-callers` 覆盖。端口方法在组合根的实现由组合根单测和验收覆盖。建议新增端口覆盖测试。
- 建议新增 `check:dispatch-tables`。扫描协议和 target，拒绝按 OID 或 DI 索引的函数指针数组。当前是评审项，尚未实现。
- 建议新增端口覆盖测试。枚举消费者支持的 OID 或 DI，和组合根 switch 的 case 集合比对，缺 case 失败。当前是评审项，尚未实现。

## 8. 测试

- 消费者单测传假端口，断言请求构造和应答处理。消费者不链接 target。
- 组合根单测传假 domain 和 infra，断言每个 case 调到正确函数。
- 验收用真端口，语料字节一致。
- 端口覆盖测试枚举支持的 key，缺 case 直接失败。

## 9. 迁移

1. 在消费者组件里定义端口头和请求、响应类型。
2. 组合根实现端口。先转发到旧 handler，行为不变。
3. 按类或按能力把 handler 体改成直接调用 domain 或 infra。每一类都有字节一致语料。
4. 删旧 handler 和旧表。
5. 中间态不允许新增数据表。旧表只能减少，不能增长。
6. 终态没有 `nd_get`、`nd_set`、`nd_action`、`resource_map_698`、`CommTab` 或通用 OAD 查询 API。最后用零残留扫描证明。

## 10. 例子

### 10.1 协议

698 端口按对象类收敛到 8 个方法。`energy`、`demand`、`event`、`freeze`、`parameter`、`control`、`monitor`、`other`。组合根在每个类方法里显式 switch OID，直接调用 domain 或 infra。`resource_map_698` 的数据分派退役。协议不定义 UART 端口。target 的 UART、PLC、IR 代码负责收发，协议只处理内存中的帧和应答缓冲。

645 端口按命令类收敛到 8 个方法。`read_di`、`write_di`、`control`、`freeze`、`clear`、`upgrade`、`security`、`other`。每个方法带语义动作，适配器把线控制码翻成动作，组合根每个动作一个 case，default 拒绝；端口不传原始命令字节。映射：`read_di` 的 `DI`（0x11）和 `CALIBRATION`（0x60）；`write_di` 的 `DI`（0x14）和 `CALIBRATION`（0x61）；`control` 的 `REMOTE`（0x1C）和 `MULTIPORT`（0x1D）；`freeze` 的 `RECORD`（0x16）；`clear` 的 `METER`（0x1A）和 `EVENTS`（0x1B）；`upgrade` 的 `IMAGE_READ`（0x01）、`IMAGE_WRITE`（0x04）和 `FILE`（0xFA）；`security` 的 `AUTHENTICATE`（0x03）；`other` 的 `TIME_ADJUST`（0x08）、`WRITE_ADDRESS`（0x15）、`SET_BAUD`（0x17）和 `VENDOR`（0x1F）。`CommTab` 退役，组合根用显式 switch 处理 DI。0x13 读地址由适配器用帧过滤同一地址值应答，不进端口。

### 10.2 服务

`components/services/mbus` 需要发送、接收和通道状态。它在自己的公开头里新增 `nd_mbus_port_t`。组合根把端口绑到具体 UART 或 PLC 通道。服务不 include target 或 infra。服务可以定义通道端口。协议不行。两者的边界不同，不要照搬。

### 10.3 驱动

`infra/drivers/metering/rn8209` 需要一条总线。驱动定义 bus 端口，只有 write、read、delay 三个方法。`targets/<t>/board/board_rn8209.c` 实现端口，直接调用具体 UART。没有 driver ops，没有驱动注册表。

### 10.4 domain

domain 聚合需要存储、分配器和时钟。聚合在自己的头文件里定义端口，例如 `domains/common/store.h`、`domains/common/parameter_store.h`。组合根把端口绑到 target 或 infra 的具体实现。domain 不 include infra 或 target。

## 11. 与现有文档的关系

- 端口头的生成模板和 target 适配文件见 `docs/guides/port-binding.md`。
- 组件目录、清单和接口形状见 `docs/guides/component-standard.md`。
- 语义端口和放置设计见 `docs/design/placement-seam.md`。
- 门禁清单见 `AGENTS.md`。本文不复制门禁表。

## 12. 未决问题

1. 端口方法是否还能再收敛。当前按对象类或命令类分组，不能变成通用 lookup。
2. 组合根 switch 手写还是生成。手写可读，生成适合大量 DI。两者都符合无表规则。
3. 端口版本。加方法会破坏 ABI。当前静态链接可以接受；以后动态加载需要版本字段。
4. 安全、发送和时间能力是否也走端口。建议各自定义小端口，仍由消费者定义，组合根实现。
5. `check:dispatch-tables` 和端口覆盖测试的扫描规则。需要先定误报边界。
6. 协议引擎的应答缓冲由 target 提供还是引擎内嵌。建议 target 提供，按最大帧和通道配额。
