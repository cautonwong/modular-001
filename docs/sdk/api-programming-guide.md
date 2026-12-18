# SDK 编程指南

本文给出使用 `modular-001` 公开 API 的六条编程契约。所有契约都来自仓库内已实现的公开头与样板组合根；完整函数原型见 [API 页面索引](README.md#sdk-文档地图)，验证边界见 [样板工程测试报告](sample-projects-test-report.md)。

## 1. 静态不透明句柄与 `*_STORAGE_*` 零堆分配

可复用聚合不在公开头暴露成员，也不在运行期分配内存。调用方声明定长存储对象，把地址交给 `*_init()`，之后只通过不透明句柄访问。

```c
typedef struct nd_power_fsm nd_power_fsm_t;

#define ND_POWER_FSM_STORAGE_SIZE 32u
typedef union {
    uint64_t align;
    uint8_t bytes[ND_POWER_FSM_STORAGE_SIZE];
} nd_power_fsm_storage_t;

nd_power_fsm_t *nd_power_fsm_init(nd_power_fsm_storage_t *storage);
```

实现文件在 `domains/common/power_fsm.c` 内用 `_Static_assert(sizeof(struct nd_power_fsm) <= sizeof(nd_power_fsm_storage_t))` 与对齐断言固定尺寸与对齐。调用方只需要满足三个条件：

- **存储生命周期由调用方持有。** 固件中放在组合根的静态状态（`.bss` 或指定 SRAM 段），Host 测试放在栈或静态变量。对象不拥有堆内存，也没有 `destroy()`。
- **先初始化再使用。** `*_init()` 返回非空句柄才可继续。部分对象提供 `*_of()` 仅做类型转换，不代替初始化。
- **按宏分配容量。** 不要猜结构体大小；分配宏命名可能是 `*_STORAGE_BYTES` 或 `*_STORAGE_SIZE`，每个公开头给出该对象自己的定长字节数。常见的静态存储宏包括：

| API 家族 | 句柄 / 存储 | 容量 |
| --- | --- | --- |
| 电源状态机 | `nd_power_fsm_t` / `nd_power_fsm_storage_t` | 32 B |
| 能量账本 | `nd_energy_book_t` / `nd_energy_book_storage_t` | 228 B |
| 单调时基 | `nd_timebase_t` / `nd_timebase_storage_t` | 32 B |
| RTC 事件调度 | `nd_rtc_events_t` / `nd_rtc_events_storage_t` | 368 B |
| 系统事件总线 | `nd_bus_t` / `nd_bus_storage_t` | 目标 32 位为 388 B，LP64 host 为 776 B |
| 脉冲 journal | `nd_pulse_store_storage_t` | 96 B |
| 双槽脉冲快照 | `nd_pulse_snapshot_storage_t` | 48 B |
| AI 推理壳 | `nd_ai_runner_storage_t` | 256 B |

零堆约束由构建与门禁共同保证：共享层不使用 `malloc`，组合根通过静态存储或启动期 arena（例如 State Grid 的 RAM arena）放置状态。Host 测试用真实实现和假端口，不靠隐藏分配。

## 2. 错误码、协议结果与 DAR

公共 API 用一套简单约定，协议层再把内部结果映射到线上错误值：

| 场景 | 返回约定 | 示例 |
| --- | --- | --- |
| 普通端口与领域操作 | `0` 成功，负数失败；调用方不得把 `-1` 当成功 | `nd_store_write()`、`nd_record_storage_*()`、`metering_energy_clear()` |
| 带具体失败原因的操作 | 返回枚举值或位掩码 | `nd_cosem_result_t`、`nd_power_effects_t` |
| 查询或转换 | 返回有效字节数、元素数或状态值 | `nd698_engine_take_response()`、`nd698_engine_feed()` |
| 解析或构造失败 | 置位 reader/writer 的 `err` 字段，或用 `_ok()` 查询 | `nd_axdr_writer_ok()`、`nd_axdr_reader_ok()` |
| `ND_MUST_USE` API | 必须检查结果；不可用时用 `ND_RECORD_STORAGE_DISCARD()` 显式丢弃并保留基线 | `nd_record_storage_save_index()`、`nd_record_storage_change_format()` |
| 事件投递 | `0` 已入队，`-1` 环满，`-2` 未知事件类型 | `nd_rtc_post()` |
| 事件消费 | `0` 环空，`1` 处理一条，`-1` handler 失败 | `nd_rtc_poll_once()` |
| 时基更新 | 返回 `1` 表示源切换后的首个样本，调用方投递 `EVT_CLOCK_FAULT` | `nd_timebase_update()` |
| 睡眠投票 | `0` 表示状态变化，`-1` 表示未知 active 位 | `nd_power_fsm_hold()`、`nd_power_fsm_release()` |

### 2.1 DLMS/COSEM 结果

`components/protocol/dlms/include/nd_cosem_port.h` 定义 `nd_cosem_result_t`：

| 值 | 名称 | 含义 |
| ---: | --- | --- |
| 0 | `ND_OK` | 成功 |
| 2 | `ND_ERR_OBJECT_UNDEFINED` | 对象未定义 |
| 3 | `ND_ERR_ACCESS_DENIED` | 关联、权限或安全策略拒绝 |
| 6 | `ND_ERR_ATTRIBUTE_UNDEFINED` | 属性未定义 |
| 8 | `ND_ERR_TYPE_MISMATCH` | 类型不匹配 |
| 9 | `ND_ERR_OPERATION_NOT_POSSIBLE` | 当前状态不允许或端口为空 |

关键约束：对任何非 `ND_OK` 结果，`nd_axdr_writer_t` 的内容未定义，可能包含部分响应。writer 没有 reset 操作，调用方必须丢弃当前 writer 并重新 `nd_axdr_writer_init()` 后再处理下一个请求。`nd_cosem_port_get()`、`nd_cosem_port_set()`、`nd_cosem_port_action()` 直接返回该结果；`nd_dlms_server_*()` 只是把 `server->port` 转交给同一组消费者端口函数。

### 2.2 DL/T 698 DAR

`components/protocol/dl698/nd698_types.h` 的 DAR 值是线上码，协议引擎只在响应边界转换一次。目标适配层在失败时把正的 DAR 写入 `nd_dl698_object_rsp_t.dar`。完整枚举如下：

```text
0   DAR_SUCCESS
1   DAR_HARDWARE_INVALID       2   DAR_TEMP_INVALID
3   DAR_RW_REJECT               4   DAR_OBJECT_UNDEF
5   DAR_IC_ERROR                6   DAR_OBJECT_NOT_EXIST
7   DAR_TYPE_NOT_MATCH          8   DAR_BUFFER_OVERFLOW
9   DAR_BLOCK_DATA_UNUSED       10  DAR_BLOCK_TRANSFER_CANCEL
11  DAR_NOT_IN_BLOCK_TRANSFER_STATE
12  DAR_BLOCK_WRITE_CANCEL      13  DAR_BLOCK_WRITE_STATE_NOT_EXIST
14  DAR_BLOCK_NUM_INVALID       15  DAR_UNAUTHORIZED
16  DAR_COMM_SPEED_CANNOT_CHANGE
17  DAR_TIME_ZONE_EXCEED        18  DAR_DAY_INTERVAL_EXCEED
19  DAR_TARIFF_NUM_EXCEED       20  DAR_SECURITY_AUTH_NOT_MATCH
21  DAR_REPEAT_TOPUP            22  DAR_ESAM_CHECK_FAILED
23  DAR_SECURITY_AUTH_FAILED    24  DAR_CUSTOMER_NUM_NOT_MATCH
25  DAR_TOPUP_TIMES_ERROR       26  DAR_TOPUP_EXCEED_MAX_VALUE
27  DAR_ADDRESS_ABNORMAL        28  DAR_SYMMETRIC_DESCRYPT_ERROR
29  DAR_ASYMMETRIC_DESCRYPT_ERROR
30  DAR_SIGNATURE_ERROR         31  DAR_METER_SUSPEND
32  DAR_TIME_TAG_INVALID        33  DAR_REQUEST_TIMEOUT
34  DAR_ESAM_P1P2_ERROR         35  DAR_ESAM_LC_ERROR
251 DAR_EX_TAG_ERROR            252 DAR_EX_OI_INVALID
253 DAR_EX_STORAGE_DEPTH_ERROR  254 DAR_EX_READ_WRITE_ERROR
255 DAR_OTHERS_ERROR
```

常见映射关系：权限失败用 `DAR_UNAUTHORIZED` 或 `DAR_SECURITY_AUTH_FAILED`，对象不存在用 `DAR_OBJECT_UNDEF` / `DAR_OBJECT_NOT_EXIST`，类型错误用 `DAR_TYPE_NOT_MATCH`，输出缓冲不足用 `DAR_BUFFER_OVERFLOW`，分块传输状态错误用 `9..14`，安全与 ESAM 失败用 `20..23` / `28..30` / `34..35`。不要把负的 C 返回码直接写进 DAR；先把内部错误映射到线上 DAR。

### 2.3 DL/T 645 线上错误与结果字

DL/T 645 使用线上字节和结果字，常量在 `components/protocol/dl645/nd645_types.h`：

- 应答错误字节：`RS_SUCCESS=0x00`、`RS_ERR_LEN=0x01` / `RS_ERR_OTHERS=0x01`、`RS_ERR_ID=0x02`、`RS_ERR_PASS=0x04` / `RS_ERR_WR=0x04`、`RS_ERR_BAUT=0x08`、`RS_ERR_SEAOV=0x10`、`RS_ERR_TOUOV=0x20`、`RS_ERR_FEEOV=0x40`。
- 远程控制结果字：`ERR_HALT=0x0001`、`ERR_ERRMAC=0x0002`、`ERR_OTHERR=0x0004`、`ERR_AUTHENTM_OVER=0x0008`、`ERR_CMDTM_INVALID=0x0010`，以及继电器分合闸拒绝位 `0x0020..0x0100`。

### 2.4 引擎状态机返回约定

- `nd698_engine_feed()` 返回 `ND698_RX_NEED_MORE` 或 `ND698_RX_FRAME_READY`。`nd698_engine_take_response()` 返回响应长度、`0` 静默、`<0` 错误；`nd698_engine_take_effects()` 返回取出的 effect 数，溢出计数由 `nd698_engine_effects_dropped()` 读取。
- `nd645_engine_feed()` 返回 `ND645_RX_NEED_MORE` 或 `ND645_RX_FRAME_READY`；`nd645_engine_take_response()` 返回帧长度、`0` 静默、`<0` 缓冲不足。扫描放弃半帧时调用 `nd645_engine_rx_reset()`。
- `nd_ai_*` 的启动、步进与掉电抢占返回状态枚举；模型校验失败会锁存 `AI_FAULT` 并把 `valid` 置 0，调用方必须在后续操作前重新加载。

## 3. 消费者定义端口与基数分流

端口属于消费者，依赖方向向内。实现数量决定接口形态：

### 基数等于 1

单一实现的能力用链接期静态 C 原型，首参为不透明上下文 `void *ctx`，host 单测直接链接 `tests/support/fake_*.c`。没有运行时函数指针表，不增加间接调用。当前采用该形态的典型头：

- `components/core/ports/platform.h`：看门狗喂狗、事件输出开关、设备错误状态与上报确认
- `components/core/ports/record_storage.h`：记录存储、格式转换、清除与触发
- `components/core/ports/resource_access.h`：资源索引、日志与 EEPROM/Flash 偏移访问
- `components/core/ports/meter_base_queries.h`：表基运行参数读写
- `components/protocol/dlms/include/nd_cosem_port.h`：每镜像唯一的 COSEM 分发器
- `domains/metering/metering_energy_port.h`：以不透明 `nd_energy_ledger_t *` 暴露能量账操作

示例原型：

```c
void nd_platform_watchdog_kick(void *ctx);
bool nd_platform_device_error(void *ctx);
void nd_platform_device_error_reported(void *ctx);
```

目标在 `targets/<line>/<product>/app/` 或 `board/` 的 `.c` 中提供同名符号，组合根在启动早期传入产品上下文。

### 基数大于等于 2

多种介质、多个链路或多个调用者共存时，用 `static const` 回调表加 `void *ctx`。表只保留少量语义动作，不出现 `dev_ops`、`ioctl` 或几十项字段的巨型虚表。`domains/common/store.h` 的存储端口是最小形态：

```c
typedef struct nd_store {
    void *ctx;
    int (*read)(void *ctx, uint32_t offset, uint8_t *buffer, size_t length);
    int (*write)(void *ctx, uint32_t offset, const uint8_t *buffer, size_t length);
    int (*erase)(void *ctx, uint32_t offset, size_t length);
} nd_store_t;

int nd_store_read(const nd_store_t *store, uint32_t offset,
                  uint8_t *buffer, size_t length);
int nd_store_write(const nd_store_t *store, uint32_t offset,
                   const uint8_t *buffer, size_t length);
int nd_store_erase(const nd_store_t *store, uint32_t offset, size_t length);
```

存储端口的候选实现包括 `components/storage/memory/byte_store.c`（EEPROM）、`sector_store.c`（NOR）与 `file_store.c`（host）；调用方传 `nd_store_read/write/erase`，不直接访问 `read/write/erase` 函数指针。协议侧如 `nd_dl698_object_port_t` 按对象类别提供多方法回调表，`nd_ai_npu_port_t` / `nd_ai_power_port_t` 用最少方法暴露非阻塞 NPU 与功耗投票。

### 接线规则

- 端口实例由组合根在首次业务调用前注入，常见形式是初始化参数 `const T_port *` 或只读访问器。
- 不保留文件级 `bound` 可变全局，不生成运行期注册表或设备工厂；`tools/checks/check_port_bindings.py` 扫描 ELF，拒绝遗留 `*_bind` 符号。
- 新增回调表端口可先用 `python3 tools/generators/new_port.py --capability <name> --action "<action>"` 生成消费者头骨架，再由 target 提供 `static const` 表。
- 适配函数只做参数转换与错误映射，不夹带业务规则；消费者单元测试用假端口验证返回值与状态转移。

## 4. 裸机/RTOS 并发、掉电与看门狗约定

### 4.1 零 OS 核心与事件循环

`app_core.c` 不包含任何 OS 头或 OS 符号，裸机、FreeRTOS、ThreadX、RT-Thread 与平台矩阵入口共享同一业务核心。事件调度器有三档严格优先级（P0/P1/P2），`app_poll_once()` 每次只取出并处理一个最高优先级事件，不在内部做死循环或休眠；单步 WCET 目标为不超过 2 ms。

- **ISR 只做投递。** 节拍中断调用 `app_core_tick_from_isr()`，外设中断调用 `app_core_post_from_isr()` 或 `nd_rtc_post()`。禁止在 ISR 中执行业务处理、阻塞等待、写 EEPROM/Flash 或调用可能长时间占用总线的端口。
- **单写者。** 领域对象只由业务主循环或 `app_task` 修改；持久化 worker 只消费已提交的快照或保存请求。
- **睡眠投票。** 异步存储、ESAM、通信、NPU、IPC 等按职责持有 `ND_ACTIVE_*` 位；`nd_power_fsm_hold()` / `nd_power_fsm_release()` 更新 active mask。只有 `app_core_can_sleep()` 返回 1 时，入口才可 `WFI` 或进入 Tickless Idle。
- **状态由 FSM 拥有。** `nd_power_fsm_dispatch()` 接收 `nd_power_event_t` 并返回 `nd_power_effects_t`；硬件门控、提交 delta、进入深睡等动作由组合根根据 effects 执行，领域层不碰硬件或 OS。

### 4.2 裸机入口

IDIS 裸机入口展示最小模式：`SysTick_Handler` 更新节拍和时基并调用 `app_core_tick_from_isr()`，主循环依次执行 `idis_app_poll()`、检查 `app_core_can_sleep()` 后 `wfi`、再执行秒级步骤：

```c
void SysTick_Handler(void)
{
    idis_power()->systick_ticks++;
    ndv_timer_tick(nd_idis_board_time_link(&idis_storage()->board));
    app_core_tick_from_isr(idis_app_core());
}

int main(void)
{
    mcu_init(NULL);
    cm0_systick_init(1);
    ndv_timer_init(nd_idis_board_time_link(&idis_storage()->board));
    if (idis_app_init() != 0) {
        return -1;
    }
    __asm volatile("cpsie i" ::: "memory");
    for (;;) {
        idis_app_poll();
        if (app_core_can_sleep(idis_app_core())) {
            __asm volatile("wfi" ::: "memory");
        }
        idis_app_second_step();
    }
}
```

### 4.3 FreeRTOS 入口与静态并发模型

FreeRTOS 入口不为内核对象使用动态堆。以 `targets/metering/idis_single/app/entry_freertos.c` 为例：

- 任务栈与 TCB、队列缓冲、二值信号量都由调用方静态声明，通过 `xTaskCreateStatic()`、`xQueueCreateStatic()`、`xSemaphoreCreateBinaryStatic()` 创建；idle 任务存储由 `vApplicationGetIdleTaskMemory()` 提供。
- 单一节拍来源是 `vApplicationTickHook()` 调用 `app_core_tick_from_isr()`；业务任务不推进 `app_core` 时基，避免双生产者。
- `app_task` 以 10 ms 周期调用 `vTaskDelayUntil()`，执行 `ndv_timer_tick()`、`idis_app_poll()`、`idis_app_second_step()`；栈为 832 words，优先级 3。
- `worker_task` 负责慢速持久化，栈 512 words，与 `app_task` 同优先级且 `configUSE_TIME_SLICING = 0`，因此 worker 只能在业务任务阻塞时运行，保存不会被对象修改抢占，也不延迟 10 ms 节拍。
- 保存请求经深度为 1 的静态队列合并：重复周期请求合并为一个 item，关键保存置 `freertos_critical_pending` 并在 `xSemaphoreTake()` 上等待至多 2000 ms。超时时间必须严格落在 PMU 保持时间约束内，真实值待 HIL 测量。
- 栈溢出走 `vApplicationStackOverflowHook()` 停机自陷；最坏栈由 `tools/check_elf_budgets.py` 的 `.ci` 调用图加任务上下文帧校核。

其他 RTOS 入口遵守同一组约束：`entry_threadx.c`（RN8615/RNC406 的 ThreadX 6.4.3 镜像）直接调用 ThreadX 原生静态对象 API，trap/timer 胶水留在 target；`entry_rtthread.c` / `main_rtthread.c` 直接使用 RT-Thread 入口与配置；`tests/platform/rtos/{threadx,ucos3,rtthread,zephyr,rtems}/entry_*.c` 提供契约入口，其中 Zephyr/uC/OS-III/RT-Thread 的内核实构建由平台矩阵环境变量提供，RTEMS 只做契约编译。所有入口都把 OS 头与 OS 符号限制在 target 或测试平台目录，`app_core.c` 保持零 OS；`tools/checks/check_rtos_targets.py` 与 `tools/checks/check_rtos_model.py` 检查入口完备性、静态分配与无共享 OS 抽象。ISR 只投递事件、同一时刻只有单一时基生产者、慢速持久化离开 ISR 与高优先级业务路径，是跨 RTOS 不变的规则。

### 4.4 掉电安全与两层持久化

- **掉电窗口只写固定 delta。** `nd_brownout_delta_t` 固定 128 B，位于 `domains/common/brownout_delta.h`，字段偏移与总大小由 `_Static_assert` 冻结。`nd_brownout_delta_init()`、`nd_brownout_delta_seal()`、`nd_brownout_delta_valid()`、`nd_brownout_delta_decode()` 与 `nd_brownout_delta_newest()` 负责生成、校验与选择较新的有效槽。
- **保持窗约束在编译期。** 板级配置写 `BOARD_HOLDUP_MS`、`BOARD_EEPROM_PAGE_BYTES` 与页写时间，并用 `ND_BROWNOUT_MAX_WRITE_MS(...) <= BOARD_HOLDUP_MS / 2` 静态断言约束 delta 页写加一次校验读。该断言覆盖 128 B delta，不覆盖完整同步保存路径。
- **FSM 驱动保存。** `EVT_BROWNOUT` 使 `app_core` 通过 `nd_power_fsm_dispatch()` 得到 `ND_POWER_EFFECT_COMMIT_DELTA`；组合根执行 `app_core_set_brownout_capture()` 注册的捕获钩子，并在异步提交期间持有 `ND_ACTIVE_STORAGE`。`app_core_can_sleep()` 在有未提交 delta 或事件环非空时返回 0。
- **完整快照离开掉电路径。** 双槽快照、journal 追加与周期保存放在正常供电窗口的保存钩子中。IDIS 使用 128 B delta、EEPROM 双槽能量基址与 Flash journal；State Grid 使用 188 B 双 slot 快照（12 B header + 172 B blob + 4 B CRC）与 172 B legacy record 镜像，由 `ec_save_success == 0x5AA5` 规则做一次性迁移。
- **启动 fail closed。** 损坏或撕裂记录不得被静默当成有效状态。IDIS 在 release marker/legacy 镜像未释放时 hold 全部 store；State Grid 的 `energy_region_free` 在 `eeprom_used >= 0xC000` 时拒绝启动，保护 snapshot 区。具体契约见 [安全演进持久化布局与掉电恢复](../guides/how-to-change-persistence-safely.md)。

### 4.5 看门狗

- 启动路径完成时钟、存储与 board 初始化后必须喂一次狗；裸机主循环每个 pass 调 `mcu_clear_watchdog()`，RTOS 任务在长耗时操作前后以及等待周期中喂狗。v85xxp 产品的 WDT 周期为 2 s（`WDT_2_SECS`）。
- EEPROM 异步页写等待包装器在 `bus_delay` 中喂狗；但完整掉电保存路径的未喂狗间隔与真实保持窗仍依赖 EEPROM 页写、I2C 传输与重试时间，属于 HIL 待测项，不能按 sim pass 数宣称已验证。
- 设备错误（如 EEPROM 故障）通过 `nd_platform_device_error()` 锁存，由 `nd_platform_device_error_reported()` 确认后才清除；不要在错误上报前自动恢复并抹掉故障状态。

## 5. 组合根 8 步初始化：`idis_single`

组合根按固定顺序装配，便于排错和跨产品对照。下面是 `targets/metering/idis_single/app/wiring_power.c` 中真实的 `idis_app_init()`：

```c
int idis_app_init(void)
{
    idis_power()->relay_connected = -1;
    app_core_init(&idis_power()->core);
    board_bind(&idis_storage()->board);
    mcu_clear_watchdog();

    nd_board_relay_led_set(1);
    board_gpio_init(&idis_storage()->board);
    nd_board_relay_feedback_input_enable();
    nd_board_cover_input_enable();
    nd_board_key_input_enable();
    board_store_init(&idis_storage()->board);
    board_flash_init(&idis_storage()->board);
    app_core_set_brownout_capture(&idis_power()->core, brownout_capture);
    nd_idis_calibration_status_t calibration =
        board_measurement_init(&idis_storage()->board, &idis_metering()->measurement_calibration);
    board_uart_init(&idis_storage()->board);
    rtc_init();
    if (init_objects(calibration) != 0) {
        return -1;
    }
    if (brownout_seed() != 0) {
        return -1;
    }
    mcu_clear_watchdog();
    app_core_set_save_hooks(&idis_power()->core, default_critical_save,
                            default_periodic_save);
    return 0;
}
```

按契约拆成 8 步：

| 步骤 | 真实动作 | 约束 |
| ---: | --- | --- |
| 1 | `app_core_init()` 初始化事件环、`power_fsm` 与 LPTIM 时基，复位产品根状态 | 在任何中断使能或调度器启动前完成 |
| 2 | `board_bind()` 绑 board 状态，`mcu_clear_watchdog()` 建立初始喂狗 | board 端口不依赖全局绑定表 |
| 3 | 设置继电器 LED，初始化 GPIO、继电器反馈、表盖与按键输入 | 输入/输出默认电平先于业务使能 |
| 4 | `board_store_init()` 与 `board_flash_init()` 初始化 EEPROM 与 Flash | 存储未就绪前不得派发持久化事件 |
| 5 | `app_core_set_brownout_capture()` 注入掉电增量捕获钩子 | 钩子必须满足 128 B 与保持窗静态断言 |
| 6 | `board_measurement_init()` 初始化计量，`board_uart_init()` 初始化通道，`rtc_init()` 初始化时钟 | 校准状态传给后续对象初始化 |
| 7 | `init_objects(calibration)` 创建对象模型，`brownout_seed()` 做掉电恢复种子 | 失败返回 `-1`，fail closed；旧镜像 hold 时不得覆盖 |
| 8 | 再次喂狗，`app_core_set_save_hooks()` 安装 critical/periodic 保存动作 | 裸机装直接写入器；FreeRTOS 在调度器启动前替换为队列请求钩子 |

初始化失败时入口返回 `-1`，不启动调度器或主循环。FreeRTOS 入口在 `idis_app_init()` 成功后创建静态队列/信号量，并通过 `app_core_set_save_hooks()` 把保存动作改成 worker 队列请求；裸机入口随后使能中断并进入 `idis_app_poll()` 循环。

## 6. 常用 Domain 与协议调用模式

### 6.1 Domain 聚合：能量账本

```c
/* 实际固件中放在组合根静态状态里，这里用静态存储示意。 */
static nd_energy_book_storage_t energy_storage;
static nd_energy_book_t *energy_book;

void energy_init_once(void)
{
    energy_book = nd_energy_book_init(&energy_storage, 2000u, 0u, 200u);
}

void count_pulse(uint32_t pulses)
{
    nd_energy_update_t update = nd_energy_add_pulses(
        energy_book, ND_ENERGY_FORWARD, 1u, pulses);
    if (update.energy_save_due) {
        /* 提交快照或标记待保存；不要在 ISR 中执行 */
    }
    int64_t raw = nd_energy_read(
        energy_book, ND_ENERGY_FORWARD, ND_TARIFF_TOTAL,
        ND_ENERGY_RES_0_0001_KWH);
    (void)raw;
}
```

要点：`nd_energy_book_init()` 返回不透明句柄；更新函数返回值对象 `nd_energy_update_t` 表示是否需要保存；读取函数返回值类型 `int64_t`，不通过指针修改聚合。

### 6.2 Domain 状态机：电源与事件

```c
static nd_power_fsm_storage_t power_storage;
static nd_power_fsm_t *power;

static void power_start(void)
{
    power = nd_power_fsm_init(&power_storage);
    (void)nd_power_fsm_hold(power, ND_ACTIVE_STORAGE);
}

static nd_power_effects_t on_sleep_request(int rings_empty)
{
    nd_power_event_t request = {
        .kind = ND_POWER_EVENT_SLEEP_REQUEST,
        .value = 0u,
    };
    nd_power_effects_t effects = nd_power_fsm_dispatch(power, &request, rings_empty);
    if ((effects & ND_POWER_EFFECT_REJECT_SLEEP) != 0u) {
        return effects;
    }
    return effects;
}
```

事件源由 `nd_rtc_post()` 投递（`0` 入队，`-1` 满，`-2` 未知类型），消费端使用 `nd_rtc_poll_once()` 每次处理一条。时基通过 `nd_timebase_init()`、`nd_timebase_update()`、`nd_timebase_ms()` 访问；`nd_timebase_update()` 返回 1 时由调用方投递 `EVT_CLOCK_FAULT`，时基自身永不回退。

### 6.3 DLMS/COSEM 调用

```c
uint8_t response[256];
nd_axdr_writer_t out;
nd_obis_t ln = { 0, 0, 1, 0, 0, 255 }; /* Clock (class 8), attr 2 = time */
nd_axdr_writer_init(&out, response, sizeof(response));

int rc = nd_dlms_server_get(&server, ND_IDIS_SAP_PUBLIC,
                            8u, &ln, 2u, NULL, &out);
if (rc != ND_OK || !nd_axdr_writer_ok(&out)) {
    /* writer 内容未定义：丢弃，不得在原 writer 上继续追加 */
    nd_axdr_writer_init(&out, response, sizeof(response));
}
```

`nd_dlms_server_t` 的 `port` 在组合根创建时指向唯一 COSEM 分发器（IDIS 通过 `nd_idis_dlms_init(dlms, cosem_port)` 绑定）。`nd_axdr_writer_init()` 之后用 `nd_axdr_put_*` 系列编码；reader 用 `nd_axdr_reader_init()`、`nd_axdr_get_*` 与 `nd_axdr_reader_ok()`；跨层数据通过 `nd_span_t` / `nd_mut_span_t` 传递，写入方每次写前检查容量。

### 6.4 DL/T 698 引擎调用

```c
uint8_t engine_storage[ND698_ENGINE_STORAGE_MAX];
uint8_t apdu[ND698_MAX_APDU];
uint8_t response[ND698_MAX_APDU_RX];
uint8_t rx_ring[256];
uint8_t scratch[512];
nd698_apdu_work_t work = {
    .apdu = apdu,
    .apdu_cap = sizeof(apdu),
    .response = response,
    .response_cap = sizeof(response),
    .owner = NULL,
};
nd698_engine_bind_t bind = {
    .scratch = { scratch, sizeof(scratch), 0 },
    .work = &work,
    .rx = { rx_ring, sizeof(rx_ring), 0 },
    .object_port = &product_object_port,
    .object_ctx = product_ctx,
    .tsa = meter_address,
    .channel = ND698_CHL_RS485_1,
};

nd698_engine_init(engine_storage, sizeof(engine_storage), &bind);
/* 每个字节调用 feed；FRAME_READY 后取出响应 */
nd698_engine_rx_t rx = nd698_engine_feed(engine_storage, byte);
if (rx == ND698_RX_FRAME_READY) {
    int len = nd698_engine_take_response(
        engine_storage, (nd_mut_span_t){ response, sizeof(response), 0 });
    (void)len;
}
nd698_engine_tick(engine_storage, now_seconds);
/* 到期主动上报可再调用 nd698_engine_report_poll(..., out_span)。 */
```

要点：引擎存储、scratch、work、rx、响应缓冲均由调用方拥有；`nd698_engine_size()` 不超过调用方 `sizeof(engine_storage)`。`object_port`、`security_port`、`report_port` 等按消费者端口注入，`object_ctx` 等上下文随每次绑定传入。`nd698_engine_take_effects()` 取出的 effect 由组合根应用到 `meter_base`，不要反向让协议层直接修改状态。

### 6.5 DL/T 645 引擎调用

```c
uint8_t engine_storage[ND645_ENGINE_STORAGE_MAX];
uint8_t response[ND645_TX_FRAME_MAX];
uint8_t scratch[1200];
nd645_effect_t effects[4];
nd645_engine_bind_t bind = {
    .scratch = { scratch, sizeof(scratch), 0 },
    .object_port = &product_645_port,
    .object_ctx = product_ctx,
    .meter = product_ctx,
    .tsa = meter_address,
    .channel = ND645_CHL_RS485_1,
};

nd645_engine_init(engine_storage, sizeof(engine_storage), &bind);
nd645_engine_rx_t rx = nd645_engine_feed(engine_storage, byte);
if (rx == ND645_RX_FRAME_READY) {
    int len = nd645_engine_take_response(
        engine_storage, (nd_mut_span_t){ response, sizeof(response), 0 });
    (void)len;
}
(void)nd645_engine_take_effects(engine_storage, effects, 4u);
```

扫描或过滤失败需要放弃半帧时调用 `nd645_engine_rx_reset()`；`scratch` 至少 1200 字节，作为响应/端口临时区由调用方提供。645 的 `object_port` 同样在 `components/protocol/dl645/nd_dl645_object_port.h` 中由消费者定义。

### 6.6 存储端口调用

```c
static nd_byte_store_t eeprom_store;

void storage_start(void *eeprom_ram, size_t eeprom_size)
{
    nd_byte_store_init(&eeprom_store, eeprom_ram, eeprom_size);
    nd_store_t *store = nd_byte_store_port(&eeprom_store);
    uint8_t value[4];
    if (nd_store_read(store, 0u, value, sizeof(value)) != 0) {
        return;
    }
    (void)nd_store_write(store, 4u, value, sizeof(value));
    (void)nd_store_erase(store, 8u, 4u);
}
```

EEPROM、NOR 与主机文件分别用 `byte_store`、`sector_store`、`file_store` 构造 `nd_store_t`；存储引擎与 Profile 只依赖 `domains/common/store.h` 中的端口，不包含任何介质驱动头。
