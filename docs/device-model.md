# SoC、board 与 RTOS 设备模型

状态：2026-11-10 设计约束。本文说明换 SoC、换 board、换到 Zephyr 这类带设备驱动模型的 RTOS 时，现有代码怎么分层。

## 1. 核心判断

当前产品线按一个 board 服务一个产品来构建，board 在构建期选定。不引入运行期 board 抽象，也不做 `nd_board_ops_t` 这类函数表。这个假设不是永久约束。通信模块板、板卡修订和测试固件都可能打破它，所以 board 实现仍要保持边界，不做全局单例。

组合根本来就同时看见 domain、application、infra 和 board，直接调用具体 board 函数即可。运行期多态只会增加一层没有收益的间接。

当前没有通用设备驱动模型，也不做。没有 `device_ops` 函数表，没有驱动注册表，没有设备树投影。也不存在一个版本对应多个产品的情况，因此不设计版本到产品的映射或运行期设备选择。

但应用层和领域层不能因此直接 include 某个 board 的头。业务代码需要的能力仍由消费者定义的端口表达，target 在组合根里把端口绑到具体 board 函数。这不是 board 抽象，是业务代码和产品装配之间的依赖倒置。

应用端口不是运行期 board 工厂。它只表达业务需要的一个动作，例如背光开关、继电器反馈、表盖状态。端口按业务能力增长，不按板子数量增长。target 可以只写几行适配函数，直接调用 board 实现，不需要通用 `board_ops`。

Zephyr 的 `struct device`、devicetree、`gpio_dt_spec` 和 `k_*` 只留在 infra 和 target。domain、application 和协议适配器不出现 Zephyr 头，也不出现 `CONFIG_*` 平台宏。

### 1.1 为什么不做运行期 board 接口

- 当前 board 和产品基本一对一，不存在运行期换板需求。函数表只会增加间接和全局状态。
- Zephyr 本身已经提供设备模型。再包一层 `nd_board_ops` 等于重复实现，而且会把 Zephyr 设备指针泄漏到上层。
- 组合根同时看见所有层，直接调用具体 board 函数最清楚，编译期就能发现缺失实现。
- host 测试用链接期替换假 board 实现即可，不需要运行期注入。

### 1.2 这个假设什么时候失效

- 同一块通信板被多个表型复用。仓库里的 `products/comm_plc` 和 `products/comm_rf` 已经接近这种情况。
- 同一产品有多个板卡修订，需要按版本选择不同实现。
- 测试固件、bootloader 和生产工装复用同一块板，但产品逻辑不同。
- 将来需要运行时热切换板级配置，例如一台设备接不同背板。

出现前三种情况时，仍优先用编译期选择和不同 target 配置。只有最后一种才考虑运行期接口。应用端口仍然保留，因为它解决的是业务代码和产品装配的依赖方向，不是板子切换。

### 1.3 厂商 HAL 原样放 infra，RTOS 内核来自环境

厂商给的 SoC HAL 和 SDK 可以原封不动放在 `infra/soc/<soc>`；RTOS 内核来自环境 checkout（`FREERTOS_KERNEL_DIR` 等），源码补丁放 `infra/rtos/overrides/<rtos>/`。这些目录是平台实现，允许 include 自己的头，也允许保留厂商的文件结构和构建方式。RTOS 入口、`FreeRTOSConfig.h` 和任务接线属于 product target。

product/target 直接 include 这些厂商头，直接调用厂商 API，用来实现组件需要的端口。例如 target 的 `metering_input_adapter.c` 调用厂商 ADC，`backlight_adapter.c` 调用 board 的 GPIO。这层适配是产品装配，不是通用抽象。

规则只有一条，共享 application、domain 和 components 不 include 厂商头，也不调用具体 RTOS API。需要平台能力时，由 target 实现对应端口。

## 2. 构建期选择

每个产品一个 target 组合根。组合根选择 board 实现文件，直接调用 board 函数。

```c
/* targets/<product>/main.c */
#include "targets/metering/stategrid_single/board/board_io.h"
#include "application/ports/display.h"

static const nd_display_port_t display = {
    .ctx = NULL,
    .backlight_set = board_backlight_set_adapter,
};

void product_init(void)
{
    nd_display_bind(&display);
}
```

约束。

- board 头由 target、board 驱动和 board 实现使用。应用层和领域层不 include。
- 每个 target 只链接一份 board 实现。不同产品可以复用同一份 board 源文件，但每个产品仍通过自己的组合根显式选择，不共享运行期全局状态。
- `products/comm_plc` 和 `products/comm_rf` 已经说明同一类通信板可能被多个产品复用。即使今天是一对一，也不把 board 实现做成全局单例。
- host 测试链接假的 board 实现文件，不引入函数表。
- 如果将来真的出现同一 board 服务多个产品，优先编译期复用加不同 target 配置，而不是运行期切换。运行期接口只在确实需要热切换时再引入。

SoC 同理。product/target 显式选择 `infra/soc/<soc>`。SoC 实现文件可以直接 include 寄存器头、厂商库和启动代码。不抽通用 HAL，也不做运行期 SoC 探测。domain、application 和共享组件不 include SoC 头。

## 3. 应用端口与 board

应用层需要背光、继电器、表盖、按键这类能力时，声明自己的端口。

```c
typedef struct nd_display_port {
    void *ctx;
    void (*backlight_set)(void *ctx, int on);
} nd_display_port_t;

void nd_display_bind(const nd_display_port_t *port);
```

target 实现端口时可以只写一层很薄的适配，直接调用 `board_io` 的 board 函数。没有通用的 `board_ops`，也没有全局 board 绑定。

协议适配器只做编解码和对象映射，不直接读引脚。计量、显示、负荷控制等具体能力通过各自端口进入。

IIC、SPI、UART 的线级操作不属于应用端口。它们属于 board 驱动内部，或者由 Zephyr 的外设设备直接提供。应用层不应该看到 `nd_board_iic_sda_set` 这类函数。

## 4. Zephyr 映射

Zephyr 板上，board 实现文件用 devicetree 和 Zephyr 驱动实现同样的 board 函数。构建时用 Zephyr 的 board 实现替换 stategrid 的寄存器实现，不经过运行期分发。

| 能力 | Zephyr 实现 |
|---|---|
| 背光、继电器 LED、PLC 事件 | `gpio_dt_spec` + `gpio_pin_configure_dt` / `gpio_pin_set_dt` |
| 继电器反馈、表盖、按键 | `gpio_dt_spec` + `gpio_pin_get_dt` |
| RS485 方向 | `gpio_dt_spec` + `gpio_pin_set_dt` |
| EEPROM | `eeprom` 设备，或 `i2c_dt_spec` 加板级器件驱动 |
| SPI Flash | `flash` 设备，或 `spi_dt_spec` 加板级器件驱动 |
| UART 通道 | `uart` 设备 + `uart_rx_enable` / `uart_tx` |
| ADC | `adc_dt_spec` + `adc_read_dt` |
| 看门狗 | `wdt` 设备 |
| 秒节拍 | `k_timer` 或 `k_work_delayable` |
| 通道和消息 | `k_msgq`、`k_fifo`、`k_sem` |
| 互斥 | `k_mutex` |
| 非易失参数 | `flash` / `eeprom` 设备，布局仍由领域层定义 |

devicetree 只描述板级连接。

```dts
/ {
    board {
        backlight-gpios = <&gpioa 4 GPIO_ACTIVE_HIGH>;
        plc-event-gpios = <&gpioc 10 GPIO_ACTIVE_HIGH>;
        relay-led-gpios = <&gpioe 12 GPIO_ACTIVE_HIGH>;
        cover-gpios = <&gpioa 14 GPIO_ACTIVE_HIGH>;
        key-gpios = <&gpioa 2 GPIO_ACTIVE_LOW>;
    };
};
```

Zephyr board 实现只 include `<zephyr/drivers/gpio.h>` 和 devicetree 生成头。domain、application 和协议适配器不 include Zephyr 头。

自定义器件也走同一规则。RN8209 计量前端可以用 Zephyr 驱动模型注册成设备，ESAM 也可以作为 SPI 或 I2C 客户端设备。上层只依赖 `meter_frontend` 和 `security` 端口，不直接拿 `struct device *`。如果器件只是板级粘连逻辑，也可以留在 board 实现里，不强行做成 Zephyr 驱动。

## 5. RTOS 选择

这一层不做通用 RTOS adapter，也不做 `nd_rtos_*` 抽象。

具体 RTOS 的选择和绑定只在 product/target。一个 product 选定一个 RTOS 后就不换。product 的 target 文件可以直接 include 具体 RTOS 头，直接调用具体 API。这是有意的显式依赖。

当前只有一套实际运行的调度器：`targets/metering/stategrid_single/app/stategrid_meter_entry.c` 的裸机主循环。Zephyr 有自己的内核对象和设备模型。现在抽一层通用接口，等于先把未来 API 猜一遍，成本高，收益为零。

规则。

- 外部 RTOS 内核原样放 `infra/third_party/<rtos>/`；`FreeRTOSConfig.h`、`freertos.c` 和具体调用留在 product target。
- product/target 是唯一选择和绑定具体 RTOS 的地方。target 可以显式 include 具体 RTOS 头。
- `infra/rtos/` 只保留 README 和可选的 `overrides/<rtos>/`（RTOS 源码补丁）；入口、配置和胶水放 product target，它不是共享抽象层，也不暴露通用句柄。
- domain、application 和共享组件不 include 具体 RTOS 头。共享组件需要定时、互斥、队列时，由 target 传回调或绑定消费者端口。
- 当前 baremetal target 直接拥有主循环、context 和端口绑定。
- Zephyr target 如果真的落地，优先把现有主循环放进一个 Zephyr 线程，只替换节拍、休眠、中断投递这些入口。需要内核对象时，在 Zephyr target 或对应 infra 模块里直接调用 `k_*`。
- 某个 product 要换 RTOS 时，复制该 product 的 target 和构建配置，改具体依赖即可。不做 adapter。这个做法便宜的前提是共享 application/domain 里没有具体 RTOS 头；所以规则是先把 RTOS 依赖关在 target 里。
- 中断里只做投递，不在中断里跑领域逻辑。这条约束与 RTOS 无关，现在就要遵守。

当前遗留代码里，`application/apps` 还有不少 `ndv_timer`、`send_mesg` 这类调用。这是 staging 债。按新规则，它们离开 staging 前要改成 target 注入的回调或消费者端口。新代码不再引入这类依赖。

## 6. 构建与产品选择

`targets/<line>/<product>/product.toml` 增加平台选择，只做描述，不写实现。

```yaml
name: meter_electricity_single_phase_cn
components: [...]
soc: v85xxp
board: stategrid_meter
rtos: baremetal
```

产品要换 SoC、board 或 RTOS 时，复制 `targets/<product>` 和构建配置，改具体的 include、源文件列表和初始化代码。复制 product 是预期的分叉方式，不需要在共享代码里加适配层。

换平台时只需要改 target 里实现端口的那些适配函数。端口接口本身不变，共享 application、domain 和 components 也不变。厂商 SoC HAL 可以原样放在 `infra/soc`，RTOS 内核来自环境 checkout、补丁放 `infra/rtos/overrides`；target 直接 include 和调用它们来完成这些适配。

这个分叉便宜的前提是 domain、application 和共享组件不 include 具体平台头。只要它们保持干净，换平台只需要改 target 和对应 infra 实现。

Zephyr 产品另建组合根。

```
targets/<product>/zephyr/
  CMakeLists.txt
  prj.conf
  boards/<board>.overlay
  src/main.c
```

规则。

- `product.toml` 和 target 是唯一命名 `soc + board + rtos` 组合的地方。具体实现直接编译进该 product，不做运行期选择，也不做通用平台适配层。
- Zephyr 工程用 `find_package(Zephyr)` 和 `zephyr_library()` 组织组件。
- 一份产品可以同时保留 IAR 和 Zephyr 构建，业务源码共用。
- host 测试只编译 domain、application 和纯 infra，链接假 board 实现。不需要假 RTOS。
- Zephyr 侧关闭堆，或把堆留给外部模块。核心路径只用调用方提供的静态内存。

## 7. 迁移顺序

1. ~~保持 `board_io` 的 board 专用身份，不拆通用 board 接口。把 IIC、SPI、UART 的线级函数从公开头移到 board 驱动私有头。~~ 已完成，线级操作在 `*_pins` 私有模块。
2. 给应用和领域需要的共享能力补消费者端口，target 直接调用 board 函数实现这些端口。背光、继电器反馈和计量输入已经落地，继续按真实消费者补。
3. 不做通用 RTOS adapter。Zephyr 版本复制 product target，改构建和依赖，先把现有主循环放进一个 Zephyr 线程，只替换节拍、休眠和中断投递入口。
4. 为一块 Zephyr 支持的板做最小 board 实现和产品骨架，只跑背光和秒节拍，证明构建期替换可行。
5. 把 UART、I2C、SPI、ADC 驱动逐个换成 Zephyr 设备实现。
6. 增加主机假 board 实现，给应用端口补测试。RTOS 侧只测纯 domains/application，不需要假 RTOS。
7. 最后迁移协议组件和存储，保持持久化字节布局不变。

## 8. 验收标准

- 不存在运行期 board 函数表，也不存在全局 board 绑定。
- 当前每个 target 链接一份 board 实现。新增 board 只新增 `targets/<product>/board`、board 实现和 target 绑定，不改 domain 和 application。board 源文件可以在多个产品间复用，但每个产品显式选择自己的实现。
- 新增 SoC 只新增 `infra/soc/<soc>` 和该 SoC 的 board 实现，不改上层。
- 新增 RTOS 复制 product target 和构建配置，改具体依赖。共享 domain、application 和协议适配器不改。不做通用 RTOS adapter。
- domain 和 application 的 include 图里没有 Zephyr、devicetree、`infra/soc`、`targets/metering/stategrid_single/board`、`infra/rtos` 或 `targets`，也没有 `CONFIG_*` 平台宏。
- Zephyr 产品能和 IAR 产品共用 domain、application 和协议源码，只替换 board 实现、调度入口和构建文件。
- host 测试可以在没有板子和 RTOS 的情况下运行全部业务规则。
- 旧持久化切片、事件记录和冻结记录的字节回归测试持续通过。

## 9. 板级传输模式

每条总线在 board target 上按构建期选择传输模式，运行期不切换：

```c
#define ND_BOARD_UART_MODE ND_BOARD_MODE_POLL  /* 默认 */
#define ND_BOARD_SPI_MODE  ND_BOARD_MODE_POLL
#define ND_BOARD_IIC_MODE  ND_BOARD_MODE_POLL
```

模式值是 `ND_BOARD_MODE_POLL`、`ND_BOARD_MODE_IRQ`、`ND_BOARD_MODE_DMA`。每个产品 board 自带
`board_transport.h`、`idis_board_transport.c`/`sg_board_transport.c`（完成原语、UART 接收环、SPI DMA 状态机）和
`idis_board_transport_soc.c`/`sg_board_transport_soc.c`（SoC 粘合层）。产品构建用 `-D` 覆盖模式；默认全部是 POLL。

| 总线 | POLL | IRQ | DMA |
|---|---|---|---|
| UART (RN8209) | 现有轮询 | 接收环 + TX-empty 中断 | 未实现；驱动逐字节写，没有缓冲 API |
| SPI (ESAM 请求阶段) | 现有轮询 | 未实现 | TX/RX 两个 DMA 通道 + DMA 完成中断 |
| SPI (NOR flash) | 现有 bit-bang | 未实现 | 未实现；flash 接在 GPIO 上，先要板级改到硬件 SPI |
| IIC (EEPROM) | 现有 bit-bang | 只有失败桩 | 只有失败桩 |

裸机完成原语用 `volatile` 完成位、`__WFI` 和看门狗喂狗。V8500 的 SysTick 按
`cpu_clk / 100` 编程，一次唤醒是 10 ms，因此超时按唤醒次数计步，精确的墙钟时间在
HIL 之前是推断值。FreeRTOS 产品用 `ND_BOARD_USE_FREERTOS` 选择二值信号量版本，
`xSemaphoreGiveFromISR` 在 ISR 里唤醒等待者。

UART IRQ 为每个通道维护 128 字节接收环，RX 中断把字节填入，环满时保留最旧、丢弃
最新。`nd_board_uart_read` 在环上等待，超时用 board 常量；发送仍是逐字节，等待
TX-empty 中断完成位。stategrid 的中断在 `cpu_v85xxp_isr.c` 的 `DMA_IRQHandler` 和
UART 入口分发；IDIS 两个产品复用 `infra/soc/v85xxp/v8500/nd_v8500_irq.c` 的分发表，
不需要新的入口。

ESAM 请求帧一次最多 256 字节，DMA 的包长度字段只有 8 位，更长的帧由 board 侧分块。
请求阶段同时开 RX 通道，把从机在请求时钟里移出的字节排空，否则这些字节会留在 FIFO
里让后续响应错位。响应长度要读了头部才知道，因此接收保持逐字节轮询。flash 仍走
bit-bang，和 DMA 路径无关。

IIC 硬件控制器路径缺失是已知差距。厂商 `lib_i2c.c` 的 `I2C_Master*Bytes` 在状态轮询
里无限等待，且 I2C 中断入口为空；启用会把无超时挂死带进产品。选择 IRQ 或 DMA 模式
的构建可以编译，但 `nd_board_iic_*` 返回失败，不假装工作。

`tests/unit/test_board_transport.c` 直接调用 ISR 入口，覆盖接收环顺序、溢出丢新字节、
完成位、超时、SPI 两通道完成状态和 256 字节分块边界。`tools/checks/check-board-modes.sh`
用 `arm-none-eabi-gcc` 按模式编译每个产品 board，不存在的组合在输出里跳过并说明原因。
中断延迟、DMA 通道仲裁、I2C 总线恢复和 SPI 时序在 HIL 之前仍是推断值。

## 10. 当前差距

- `board_io` 是 stategrid 专用实现，这个定位保留，不再计划拆通用 board 接口。
- 线级操作已经移出 `board_io.h`，由各 target 的 `board_pins.h`/`board_resources.h` 静态声明，并在 `<target>_board_pins.c` 集中实现。
- 显示、运行状态和计量输入已经改走端口。application 和 domain 目录不再 include `board_io.h`，也不再直接调用 `nd_board_*`。
- `infra/board` 已合并到 `targets/metering/stategrid_single/board`，依赖 board 的 time_link、SoC ISR 和 ESAM 源文件也已归位。非 staging 的平台 include 和 RTOS 调用为 0。
- application/apps、domain legacy 和 dl645 adapter 的平台 include/RTOS 调度调用已经清零。`tools/checks/check_platform_boundary.py` 把它们记为 staging 债，新增的非 staging 违例会直接失败。
- 调度器已经是 target 主循环，`nidavellir` 已删除；不计划先抽通用 RTOS adapter。
- `application/apps` 已清空；事件和 tick 入口在 target 里直接调用。
- 还没有 Zephyr 组合根、devicetree overlay 或 Zephyr board 实现。
- 还没有主机假 board 实现。

## 11. 可执行条款（V16 无驱动模型治理四段）

状态：2026-12-28，基线 `a13f39d3`。本节把无驱动模型治理从原则落成可执行条款，
与 [docs/ARCHITECTURE-SPEC-v1.1.md](ARCHITECTURE-SPEC-v1.1.md) §5.1 同步。
「必须/禁止」由下方度量门禁强制或标注计划里程碑，未门禁的宣称视为缺陷。

### 11.1 禁止（不许加层）

- 禁止新增通用设备驱动模型：`device_ops`、`bus_ops`、`driver_ops_t`、vtable 总线、
  运行期驱动注册表、运行期板型/SoC 探测。
- 禁止新增通用 HAL 包装层或共享 `infra/boards/`；厂商 HAL/SDK 原样放
  `infra/soc/<vendor>/<soc>/`，板级数据放 `targets/<line>/<product>/board/`。
- 禁止共享层（`domains/`、`components/`）include 厂商/SoC/RTOS 头或直接调用 HAL/RTOS API。
- 禁止驱动源文件出现 `#ifdef 某SoC`、内部 `delay` 轮询等待或无界忙等。
- 禁止在 `domains/common/` 或共享组件新增可变全局/单例；驱动状态必须是调用方分配的
  定长不透明 storage，可多实例。
- 禁止同一 board 同名源文件在两个 target 间静默漂移；任何有意差异必须登记理由与不变量。
- 禁止推高 `unresolved_indirect_calls`（只降不升）；新增函数指针表/回调必须走评审例外。

### 11.2 允许（契约与数据）

- 允许且只允许：消费者定义端口（基数 1 链接期静态端口；基数 ≥2 极小 Flash `const`
  操作表加 `void *ctx`；跨分区走 `components/mod_abi` 版本化 POD ABI）。
- 允许 `board/` 收缩为引脚/总线/时钟/DMA/存储几何数据表，由组合根静态选择；中断与
  DMA 完成由 board 适配绑定到消费者端口。
- 允许 SoC 外设 LL 库上收 `infra/soc/<vendor>/<soc>/`，供两个计量 target 共用，
  消除同名 board 文件复制；厂商目录结构原样保留。
- 允许板外器件驱动自定总线端口（如 `nd_eeprom_bus_t`、`nd_rn8209_bus_t`）与非阻塞
  `start`/`step` 形态；同步接口仅是带时间截止期的薄壳。
- 允许 host 测试链接假 board/假总线实现，按合同回放寄存器级行为；不引入运行期函数表。
- 允许产品在 `product.toml` 选择 SoC/board/RTOS/驱动与模式；换 SoC 只重写 board 适配，
  驱动文件零改动。

### 11.3 例外情形（须评审登记）

例外必须登记：条款、理由、最小范围、失效条件与负责人；例外不扩散成惯例。

- 第三方中间件边界（如经 `infra/third_party/` 隔离的密码/文件系统栈）。
- 运行期硬件变体：仅编译期无法覆盖且确有热切换需求的板级差异，优先仍用不同 target 配置。
- 异构子系统（双核 AMP/Profile M 隔离模块）跨边界 ABI 与安全隔离例外。
- 驱动接口若确需受控完成回调，仅允许在登记例外处存在，且回调内禁止同步慢活，
  不得推高 `unresolved_indirect_calls` 基线；默认完成通知走静态 `done_event_id` /
  事件位 / 状态轮询并在组合根静态分发。
- board 同名文件的受控差异必须登记在 `tools/checks/board_contract_baseline.json`
  （当前 59 项共享事实、15 条 intentional diff），新增差异或改动共享事实即失败。

### 11.4 度量（进门禁）

| 度量 | 当前基线（`a13f39d3`） | 执行者 |
| --- | --- | --- |
| `unresolved_indirect_calls` 只降不升 | IDIS 四镜像各 `68`；国网 `stategrid_gnu_linkcheck` `94` | `tools/check_elf_budgets.py` 每次报告（只降不升自动棘轮 `PLANNED-M2`：`tools/checks/check_indirect_calls.py`） |
| board 同名文件漂移报警 | 2 计量 target 受控副本，59 共享事实 + 15 intentional diff | `tools/checks/check_board_contract_drift.py`（ENFORCED） |
| board 数据化与总线/DMA 冲突静态校验 | 目标态：board 只留数据表，构建期校验冲突 | `PLANNED-M1`：`tools/checks/check_board_static_resources.py` |
| SoC LL 上收消除同名 board 复制 | 目标态：`infra/soc/v85xxp/v8500/` 统一 LL，board 不再复制 | `PLANNED-M1`：`tools/checks/check_board_duplicate_sources.py` |
| 驱动名录 100% 契约测试覆盖 | 目标态：每个 `infra/drivers/<class>/<chip>` 过行为契约套件并进自动名录 | `PLANNED-M1`：`tools/checks/check_driver_contracts.py` + `tests/contract/driver/` |
| 驱动边界与步进形态 | 目录驱动均为声明 unit；`start/step` 禁 delay/无界循环 | `tools/checks/check_drivers.py`、`check_soc_bounded_waits.py`（ENFORCED） |
| 热路径 `<= 4` 跳抽查 | 目标态：关键端口调用链跳数抽查进门禁 | `PLANNED-M1`：`tools/checks/check_call_depth.py` |
| 驱动兼容矩阵 | 目标态：自动生成 `docs/catalog/` 兼容矩阵且字节一致 | `PLANNED-M1`：`tools/generators/gen_catalog.py` |
