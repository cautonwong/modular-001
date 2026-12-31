# 器件驱动规范

本文规范 `infra/drivers/<class>/<chip>` 目录下的板外器件驱动。总线控制器（UART、IIC、SPI）属于 SoC 外设，放在 `infra/soc/<vendor>/<soc>`，不放在这里。

当前已有类别包括 `metering`、`storage`、`security` 和 `npu`。后续新增显示、通用 IO 或通信器件时，分别使用 `display`、`io` 或 `comm`。

## 1. 驱动边界

驱动只做三件事。

- 把总线上的寄存器读写或存储操作翻译成 C 函数。
- 检查调用参数与地址范围。
- 返回 `0` 表示成功，返回负数表示失败。

驱动禁止做以下事情。

- 不得包含 `targets/`、`domains/`、`components/` 或 `kernel/` 路径下的头文件。
- 不得包含 `type_def.h`、`target.h`、`cpu_surport.h`、`FreeRTOS.h`、`zephyr.h`、`cmsis_os2.h`、`lib_uart.h` 或 `lib_gpio.h`。
- 不得出现 `struct dev_info_t`、`struct bus_ops_t`、`driver_ops_t`、`dev_driver_ops` 或 `dev_bus_ops`。
- 不得保存产品校准参数，也不得读取 board 全局变量。

门禁 `tools/checks/check_drivers.py`（CI 标签 `check:drivers`）在每次构建时强制检查这些边界。

## 2. 审定红线（驱动接口与并发行为）

以下四条是驱动评审的硬红线，新增或改造驱动必须全部满足。

1. **热路径 O(1) 纯寄存器**：`*_start`、`*_step` 与寄存器/缓冲访问在热路径内不得循环等待设备状态，不得延迟睡眠；一步只推进一步确定的 SPI/IIC/ADC 字节或状态转换，复杂度为 O(1)。
2. **返回码步进禁加完成回调指针**：异步驱动只用 `start`/`step` 返回码表达进行中、完成与失败（`0`/`1`/负数），不得为步进接口增加完成回调函数指针字段或调用点，保持 `unresolved_indirect_calls` 零新增。
3. **单笔 active_op 返 BUSY 不建通用 RAM 镜像队列**：每个设备实例同一时刻只接受一笔活动操作，正在执行时新的 `start` 返回 `NULL`/`-1`（调用方重试），不得在驱动内建立通用 RAM 操作镜像队列或软件环形缓冲。
4. **冷路径有界等待 + `_isr` 命名防呆**：初始化、掉电、上电配置等冷路径允许短暂等待设备就绪，但每个自旋/轮询必须有确定性上界与超时退出；直接在中断上下文调用的入口必须带 `_isr` 后缀，普通阻塞接口不得在 ISR 中调用。

门禁 `tools/checks/check_drivers.py` 检查 `*_start`/`*_step` 内不得出现 `delay_us`/`delay_ms` 等待调用，并拒绝无界循环；`tools/checks/check_soc_bounded_waits.py` 对 `infra/soc/` 的非第三方 C 源做同样的有界等待扫描。

## 3. 目录与模块声明

按器件芯片建独立目录，并配套主机单元测试。

```text
infra/drivers/storage/eeprom/
  eeprom.h
  eeprom.c
tests/unit/test_eeprom.c
```

在所属模块的 `module.cmake` 中声明 `platform` 层 unit，逐文件列出 `.c` 与 `.h` 源文件。例如 `modules/nd-core/module.cmake` 中的 EEPROM 驱动声明如下。

```cmake
hfp_module_unit(driver.storage_eeprom platform)
hfp_module_source(driver.storage_eeprom infra/drivers/storage/eeprom/eeprom.c)
hfp_module_source(driver.storage_eeprom infra/drivers/storage/eeprom/eeprom.h)
```

驱动不依赖任何 SoC 组件。总线访问通过函数指针表由 board 注入。

## 4. 公开头文件

公开头文件只包含标准基础头（`stdint.h`、`stddef.h`、`stdbool.h`）。句柄采用不透明前向声明，结构体布局隐藏在 `.c` 文件中。调用方持有静态对齐存储块，驱动内部不得定义文件级可变实例，也不得调用堆分配。

下面节选自仓库内真实头文件 `infra/drivers/storage/eeprom/eeprom.h`。

```c
#ifndef ND_INFRA_DRIVERS_STORAGE_EEPROM_EEPROM_H
#define ND_INFRA_DRIVERS_STORAGE_EEPROM_EEPROM_H

#include <stdint.h>

typedef struct nd_eeprom_bus {
    void *ctx;
    int (*write)(void *ctx, uint8_t device, uint16_t addr,
                 const uint8_t *buf, uint16_t len);
    int (*read)(void *ctx, uint8_t device, uint16_t addr,
                uint8_t *buf, uint16_t len);
    void (*delay_us)(void *ctx, uint32_t us);
} nd_eeprom_bus_t;

typedef struct {
    nd_eeprom_bus_t bus;
    uint8_t device_address;
    uint16_t page_size;
    uint32_t size;
    uint8_t page_write_ms;
} nd_eeprom_config_t;

#define ND_EEPROM_STORAGE_SIZE 64
#define ND_EEPROM_ASYNC_STORAGE_SIZE 96

typedef union {
    uint64_t align;
    uint8_t bytes[ND_EEPROM_STORAGE_SIZE];
} nd_eeprom_storage_t;

typedef struct nd_eeprom nd_eeprom_t;
typedef struct nd_eeprom_async nd_eeprom_async_t;

nd_eeprom_t *nd_eeprom_init(nd_eeprom_storage_t *storage,
                            const nd_eeprom_config_t *config);
int nd_eeprom_read(nd_eeprom_t *dev, uint32_t addr, uint8_t *buf, uint16_t len);
int nd_eeprom_write(nd_eeprom_t *dev, uint32_t addr, const uint8_t *buf,
                    uint16_t len);

#endif
```

对于耗时较长的写操作，驱动应同时提供非阻塞步进接口（例如 `nd_eeprom_write_start` 与 `nd_eeprom_write_step`），由调用方传入毫秒时基推进状态机。

## 5. 驱动实现

在 `.c` 中定义私有结构体，并用 `_Static_assert` 锁定存储块尺寸。

```c
#include "infra/drivers/storage/eeprom/eeprom.h"

#include <stddef.h>

struct nd_eeprom {
    nd_eeprom_config_t config;
};

_Static_assert(sizeof(struct nd_eeprom) <= sizeof(nd_eeprom_storage_t),
               "eeprom storage too small");

nd_eeprom_t *nd_eeprom_init(nd_eeprom_storage_t *storage,
                            const nd_eeprom_config_t *config)
{
    struct nd_eeprom *dev = (struct nd_eeprom *)storage;

    if (dev == NULL || config == NULL || config->bus.read == NULL
        || config->bus.write == NULL) {
        return NULL;
    }
    dev->config = *config;
    return dev;
}
```

页写切分、ACK 轮询、写后校验与重试逻辑属于驱动。校准参数、费率计算与业务判断属于调用方。

## 6. Board 侧实例化

每个产品的 `targets/<line>/<product>/board/` 负责引脚配置、总线回调与驱动实例化。

不要在 `board_*.c` 中新增文件级可变全局存储。请将 `nd_eeprom_storage_t` 与 `nd_eeprom_t *` 句柄放进产品组合根传入的 `board_state` 结构体中，以通过 `tools/checks/check_mutable_globals.py` 检查。下面节选自 `targets/metering/idis_single/board/idis_board_eeprom.c` 的实际做法。

```c
static const nd_eeprom_config_t eeprom_config = {
    .bus = {
        .ctx = NULL,
        .write = bus_write,
        .read = bus_read,
        .delay_us = bus_delay,
    },
    .device_address = 0xA0,
    .page_size = 0x80,
    .size = BOARD_EEPROM_SIZE,
    .page_write_ms = BOARD_EEPROM_PAGE_WRITE_MS,
};

nd_eeprom_t *board_eeprom(struct nd_idis_board_state *state)
{
    if (state == NULL) {
        return NULL;
    }
    if (state->eeprom == NULL) {
        nd_eeprom_config_t config = eeprom_config;

        nd_board_iic_init();
        config.bus.ctx = state;
        state->eeprom = nd_eeprom_init(&state->eeprom_storage, &config);
    }
    return state->eeprom;
}
```

引脚编号、上电时序与看门狗喂狗策略归 board 管。驱动不认识引脚。

## 7. Target 侧端口适配

target 组合根把驱动句柄封装成消费者定义的端口（见 [port-binding.md](port-binding.md)）。适配函数只转换参数与错误码。

```c
static int store_read(void *ctx, uint32_t offset, uint8_t *buffer,
                      size_t length)
{
    return nd_eeprom_read(ctx, offset, buffer, (uint16_t)length) == 0 ? 0 : -1;
}
```

## 8. 主机单元测试

在 `tests/unit/test_<chip>.c` 中使用 Unity 与假总线测试驱动。

- 验证总线收到的设备地址、寄存器偏移、命令字与写入字节序列。
- 验证空指针、地址越界、长度为 0 与总线失败重试路径。
- 只断言公开接口行为，不依赖驱动内部结构体布局。

将新驱动源文件加入 `tests/CMakeLists.txt` 的 `blade_infra` 目标，并在相关产品的 `product.toml` 的 `[selection] components` 中显式选中。

## 9. 历史目录归位对照

仓库早期 `infra/boards/` 已拆除并按归属迁移完毕。下表供查阅历史代码去向。

| 原路径 | 当前归属 |
| --- | --- |
| `infra/boards/stategrid_single_phase/eeprom.c` | `infra/drivers/storage/eeprom` |
| `infra/boards/stategrid_single_phase/ndv_Norflash.c` | `infra/drivers/storage/mx25l3206e` |
| `infra/boards/stategrid_single_phase/ndv_RN8209.c` | `infra/drivers/metering/rn8209` |
| `infra/boards/stategrid_single_phase/esam698_v2.c` | `infra/drivers/security/esam` |
| `infra/boards/stategrid_single_phase/relay.c` | `targets/<line>/<product>/board`（现为 `sg_board_relay.c`） |
| `infra/boards/stategrid_single_phase/{uart,iic,spi}_driver.c` | `infra/soc/v85xxp/v8500` 与各 target `board/` |
| `*_pins.c/h`、`board_io.c/h` | `targets/<line>/<product>/board`（现合并为 `board_pins.h`/`board_resources.h` 与 `<target>_board_pins.c`） |
