# 端口绑定模板

端口只表达业务需要的一个动作，不是通用设备驱动模型。仓库里没有 `device_ops`、`board_ops`、驱动注册表或运行期设备工厂，也不为“一份固件服务多款板子”制造抽象。一块 board 服务一个产品，产品在构建期选定，组合根直接注入具体实现。

依赖方向与模块边界见 [ARCHITECTURE.md](../../ARCHITECTURE.md) 与 [product-platform-extension.md](product-platform-extension.md)。端口头文件由消费者拥有，按消费者所在层放置。

- 协议端口放 `components/protocol/<protocol>/`。
- 服务端口放 `components/services/<name>/`。
- 共享核心端口放 `components/core/ports/`。
- 领域端口放 `domains/common/` 或对应领域目录。

## 1. 何时需要端口，以及选择哪种形态

当 `domains/` 或 `components/` 需要一项平台能力且不能包含具体实现头文件时，定义端口。例如背光控制、继电器状态读取、存储读写或通道发送。如果一项能力只在一个 target 内部使用，直接调用本 target 实现，不要造端口。

选择端口形态时，按单个固件镜像内的实现数量（基数）分流。

1. **基数等于 1（单一实现）**：采用链接期静态直接原型。消费者头文件只声明 C11 函数原型（首参 `void *ctx` 为不透明产品上下文），target 的 `.c` 文件直接实现这些符号，host 单测链接 `tests/support/fake_*.c`。这种形态零间接调用，最坏栈分析完全闭合。当前 `components/core/ports/` 中的 `platform.h`、`record_storage.h`、`resource_access.h`、`meter_base_queries.h` 均遵循此形态。
2. **基数大于等于 2（多实例或异构接缝）**：采用 `static const` 回调表加不透明 `void *ctx`，例如 EEPROM 与 NOR Flash 共用的存储端口、多路通信传输、多总线或协议适配端口。在表定义处注释说明基数与全部候选被调者，便于审查 `-fcallgraph-info=su` 最坏栈与 `unresolved_indirect_calls`。

## 2. 生成回调表端口头文件

需要基数大于等于 2 的回调表端口时，先创建消费者目录，再运行生成器。

```sh
python3 tools/generators/new_port.py --capability backlight \
  --action "set(bool enable)" --action "read(uint8_t *buffer, uint16_t length)"
```

默认输出路径为 `components/services/<capability>/<capability>.h`，可用 `--dir <repo-relative-dir>` 指定其他消费者目录。生成器只输出能力结构体与动作函数指针，动作返回值固定为 `int`，不生成 `.c` 文件、绑定函数或文件级 `bound` 变量。

## 3. 端口头文件写法

下面以 `components/services/example/example.h` 为例展示回调表端口的最小形式。

```c
#ifndef ND_COMPONENTS_SERVICES_EXAMPLE_EXAMPLE_H
#define ND_COMPONENTS_SERVICES_EXAMPLE_EXAMPLE_H

#include <stdbool.h>
#include <stdint.h>

/* 业务动作声明，不出现器件型号、寄存器名或厂商头文件。 */
typedef struct nd_example_port {
    void *ctx;
    int (*read)(void *ctx, uint8_t *buffer, uint16_t length);
    int (*write)(void *ctx, const uint8_t *buffer, uint16_t length);
} nd_example_port_t;

#endif
```

消费者在初始化函数中接收 `const nd_example_port_t *` 并存入自己的不透明实例结构体，调用时执行 `port->read(port->ctx, ...)`。遵守以下规则。

- `ctx` 保持不透明，头文件不解释其指向的类型。
- 函数按业务动作命名，禁止 `dev_ops`、`ioctl`、`board_ops`。
- 返回 `int`，`0` 表示成功，负数表示失败。
- 头文件不得包含 `targets/` 或 `infra/soc/`。
- 端口按业务能力演进，不按板子数量膨胀。

## 4. Target 侧适配

在 `targets/<line>/<product>/app/<能力>_adapter.c` 中实现适配函数，并暴露只读端口表或填表函数。

```c
#include "components/services/example/example.h"
#include "targets/<line>/<product>/board/board_io.h"

static int example_read(void *ctx, uint8_t *buffer, uint16_t length)
{
    (void)ctx;
    return board_example_read(buffer, length) == 0 ? 0 : -1;
}

static int example_write(void *ctx, const uint8_t *buffer, uint16_t length)
{
    (void)ctx;
    return board_example_write(buffer, length) == 0 ? 0 : -1;
}

const nd_example_port_t *target_example_port(void)
{
    static const nd_example_port_t port = {
        .ctx = NULL,
        .read = example_read,
        .write = example_write,
    };
    return &port;
}
```

适配函数只负责参数转换与错误码映射，不夹带业务规则。

## 5. 组合根注入

组合根在初始化阶段把端口指针传给消费者，确保早于第一次业务调用。

```c
consumer_t *consumer = consumer_create(storage, target_example_port());
```

主机测试直接向同一初始化函数传入假端口，不需要运行期依赖注入框架。

## 6. 测试

- 消费者单元测试放 `tests/unit/test_<模块>.c`，通过假端口验证返回值与状态转移。
- 目标适配层由 target 单元与验收测试覆盖，见 [verification.md](verification.md) 与 [tests/acceptance/README.md](../../tests/acceptance/README.md)。
- 断言可观测输出与返回码，不绑定内部调用次序。

## 7. 检查清单

- 端口只表达业务动作，不含设备型号或厂商头。
- `ctx` 不透明，头文件可独立编译。
- 基数等于 1 的能力使用静态原型，基数大于等于 2 的回调表使用 `static const` 并注明候选实现。
- 组合根在首次使用前完成注入，无文件级 `bound` 可变全局，无 `*_bind` 函数。
- 适配函数不含业务判断，消费者配有假端口单元测试。

## 8. 现状与自动门禁

旧版全局 `*_bind` 绑定机制已在仓库内全部清除。当前所有产品均通过静态原型或组合根实例注入接线，不保留任何文件级绑定指针。

### 8.1 no-legacy-bind 检查

门禁脚本 `tools/checks/check_port_bindings.py` 直接检查链接后的 ELF，而不是扫描源码文本。

1. 读取 `tools/port_bindings.txt`。当前该表为空表（0 行），代表全仓不允许任何遗留全局绑定。
2. 当某产品在表中无行时，使用 `objdump -t` 扫描 ELF 中定义的函数符号。只要出现匹配 `^(?:(?:nd_|stategrid_|dl698_).+_bind|resource_tool.*_bind)$` 的符号，门禁立即失败。
3. 脚本内置 `--self-check`，对 0 次调用、多次调用、非法调用者、仅间接调用与四类前缀的合成 `*_bind` 符号全部做负例自检。

CI 中由 `check:port-bindings-sim`（检查 host `firmware_sim`）与 `meter_electricity_single_phase_cn:port-bindings`（检查国网 ARM ELF）执行此门禁。

### 8.2 目标根状态与间接调用监控

- **目标可变状态收敛**：计量产品将运行时状态收口在组合根实例中。截至 D4 收口，计量树可变全局已收敛为 `targets/metering/idis_single` 9 条 / 2 文件（`entry_freertos.c` 8 个静态任务/队列缓冲 + `wiring_state.c` 1 个 `g_idis_storage_state`）、`targets/metering/stategrid_single` 2 条 / 1 文件（`stategrid_meter_entry.c` 的 `nd_memory` 与 `stategrid_board`）、两棵 `components/profiles/*` 树均为 0 条。门禁由 `tools/checks/check_mutable_globals.py` 与 `tools/checks/check_domain_target_drift.py` 强制执行。
- **间接调用度量**：`tools/check_elf_budgets.py` 统计每个目标 ELF 的 `unresolved_indirect_calls`。新增回调表端口时不得无故推高该指标，并必须确保最坏栈与 RAM+stack 预算不越界。
