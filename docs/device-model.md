# SoC、board 与 RTOS 设备模型

状态：2026-11-10 设计约束。本文说明换 SoC、换 board、换到 Zephyr 这类带设备驱动模型的 RTOS 时，现有代码怎么分层，哪些接缝必须保留。

## 1. 核心判断

不要把 Zephyr 的设备模型复制到 domain 和 application。Zephyr 的 `struct device`、devicetree、`gpio_dt_spec`、`k_timer` 都留在 infra 和 target 里。上层只看到消费者定义的端口和不透明句柄。

需要三个接缝。

1. board services：应用和 target 需要的语义操作，例如背光、继电器、表盖、按键、PLC 事件。
2. board backend：某个具体 board 的实现，可以用寄存器、Zephyr GPIO 设备或主机假实现。
3. RTOS adapter：任务、定时器、互斥、消息队列、工作队列。裸机和 Zephyr 各一份。

SoC HAL 不是第四套驱动模型。非 Zephyr 平台上，board backend 直接使用 SoC 寄存器或厂商库。Zephyr 平台上，board backend 直接使用 Zephyr 的 GPIO、UART、I2C、SPI、ADC 设备 API。两条路实现同一个 board services 接口。

## 2. board services

应用层和 target 只依赖语义接口，不依赖具体引脚。

```c
typedef struct nd_board_ops {
    void *ctx;
    void (*backlight_set)(void *ctx, int on);
    void (*plc_event_set)(void *ctx, int on);
    void (*relay_led_set)(void *ctx, int on);
    int  (*relay_is_off)(void *ctx);
    void (*cover_input_enable)(void *ctx);
    int  (*cover_closed)(void *ctx);
    void (*key_input_enable)(void *ctx);
    int  (*key_pressed)(void *ctx);
    void (*rs485_receiver_enable)(void *ctx);
} nd_board_ops_t;

void nd_board_bind(const nd_board_ops_t *ops);
```

约束。

- `ctx` 由调用方提供，通常是 target 里的静态对象，不用 malloc。
- board services 只暴露语义，不暴露 GPIO 编号、寄存器地址、Zephyr 设备指针。
- 同一个产品只绑定一个 board 实现。host 测试绑定假实现。
- 当前 `infra/board/stategrid_meter/board_io.{h,c}` 是 stategrid 的 backend，不是通用接口。下一步把它拆成 `board_services` 接口和 stategrid 实现。

IIC、SPI、UART 的线级操作不属于 board services。它们属于 board 驱动内部，或者由 Zephyr 的外设设备直接提供。应用层不应该看到 `nd_board_iic_sda_set` 这类函数。

## 3. Zephyr 映射

Zephyr 板上，board backend 用 devicetree 和 Zephyr 驱动实现同一组语义。

| board service | Zephyr 实现 |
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

board backend 只 include `<zephyr/drivers/gpio.h>` 和 devicetree 生成头。domain、application 和协议适配器不 include Zephyr 头，也不出现 `CONFIG_*` 平台宏。

自定义器件也走同一规则。RN8209 计量前端可以用 Zephyr 驱动模型注册成设备，ESAM 也可以作为 SPI 或 I2C 客户端设备。上层只依赖 `meter_frontend` 和 `security` 端口，不直接拿 `struct device *`。如果器件只是板级粘连逻辑，也可以留在 board backend 里，不强行做成 Zephyr 驱动。

## 4. RTOS adapter

现有 `nd_bus`、`nd_channel` 和领域代码不依赖具体调度器。RTOS 差异收在 `infra/rtos/<rtos>/`。

建议的抽象面。

- `nd_thread_create`、`nd_thread_sleep`。
- `nd_timer_start/stop`，回调在系统节拍上下文。
- `nd_mutex_lock/unlock`。
- `nd_msgq_send/recv`，容量由调用方提供。
- `nd_work_submit`，用于把中断上下文的工作推到线程上下文。

实现。

- `infra/rtos/baremetal`：包住当前 `nidavellir` 的 tasklet、定时器和主循环。
- `infra/rtos/zephyr`：映射到 `k_thread`、`k_timer`、`k_mutex`、`k_msgq`、`k_work_delayable`。
- `infra/rtos/freertos`：后续按同样接口补。

中断里只做投递，不在中断里跑领域逻辑。现有 `send_mesg` 的路径也要按这个规则收口。

## 5. 构建与产品选择

`products/<product>/product.yaml` 增加平台选择，只做描述，不写实现。

```yaml
name: meter_electricity_single_phase_cn
components: [...]
soc: v85xxp
board: stategrid_meter
rtos: baremetal
```

Zephyr 产品另建组合根。

```
targets/<product>/zephyr/
  CMakeLists.txt
  prj.conf
  boards/<board>.overlay
  src/main.c
```

规则。

- Zephyr 工程用 `find_package(Zephyr)` 和 `zephyr_library()` 组织组件。
- 一份产品可以同时保留 IAR 和 Zephyr 构建，业务源码共用。
- host 测试只编译 domain、application 和纯 infra，绑定假 board 和假 RTOS。
- Zephyr 侧关闭堆，或把堆留给外部模块；核心路径只用调用方提供的静态内存。

## 6. 迁移顺序

1. 把 `board_io.h` 拆成 `board_services` 接口和 stategrid backend。应用和 target 只 include 接口。
2. 把 IIC、SPI、UART 的线级操作移出 board services，放进 board 驱动私有头。
3. 定义 RTOS adapter，先做 baremetal 实现，包住现有 `nidavellir`。
4. 为 STM32 或 nRF 这类 Zephyr 支持的板子做最小 Zephyr 骨架，只点亮背光和跑秒节拍，先证明组合根和 board backend 能替换。
5. 把 UART、I2C、SPI、ADC 驱动逐个换成 Zephyr 设备实现。
6. 增加 host 假 board 和假 RTOS，给 board services 和 RTOS adapter 补主机测试。
7. 最后迁移协议组件和存储，保持持久化字节布局不变。

## 7. 验收标准

- 新增一个 board 只新增 `infra/board/<board>`、devicetree overlay 和 target 绑定，不改 domain、application 和 board services 接口。
- 新增一个 SoC 只新增 `infra/soc/<soc>` 和该 SoC 的 board backend，不改上层。
- 新增一个 RTOS 只新增 `infra/rtos/<rtos>`，不改 domain、application 和协议适配器。
- domain 和 application 的 include 图里没有 Zephyr、devicetree、`infra/soc`、`infra/board`、`infra/rtos` 或 `targets`。
- host 测试可以在没有板子和 RTOS 的情况下运行全部业务规则。
- 旧持久化切片、事件记录和冻结记录的字节回归测试持续通过。

## 8. 当前差距

- `board_io` 还是 stategrid 专用实现，直接操作寄存器，没有 `nd_board_ops` 绑定。
- IIC、SPI、UART 的线级函数和语义服务混在同一个头文件里。
- `nidavellir` 仍是实际调度器，`infra/rtos/baremetal` 还不存在。
- 还没有 Zephyr 组合根、devicetree overlay 或 Zephyr board backend。
- 还没有 board services 和 RTOS adapter 的主机假实现。

这些差距不会阻塞当前固件，但下一次换板或接 Zephyr 前必须先完成第 1 到第 4 步。
