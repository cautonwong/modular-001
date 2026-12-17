# IDIS FreeRTOS 线程模型（记录与评审）

状态：2026-12-04，W2-01a 单目标基线。适用于 `targets/metering/idis_single`；裸机和
FreeRTOS 共用同一个 `app/`，stategrid 是裸机，不在本文范围。依据是《RTOS
编程中的线程使用模型》工程实践指南 v2.2 的 §1、§5、§6.5、§7、§9、§13；
本文只记录本项目怎么选、为什么、哪些没做。FreeRTOS 内核来自外部 checkout
（`FREERTOS_KERNEL_DIR`），入口和 `FreeRTOSConfig.h` 属于 product target 的
`app/`；`infra/rtos/` 只保留 README 与可选的 `overrides/`，不放入口或配置。

`tools/checks/check_rtos_model.py` 把下面表格里的配置和任务常量冻结成门禁；任何
漂移都会让 `check:rtos-model` 失败，必须先改本文和 checker。

## 1. 执行上下文

| 上下文 | 做什么 | 约束 |
| --- | --- | --- |
| IR UART ISR | 读字节、写 rx FIFO、清标志、给出完成信号量 | 不阻塞、不调用非 ISR-safe API；不碰 flash/EEPROM |
| 计量/秒中断 | 秒计数、脉冲累计；`vApplicationTickHook` 更新 `app_core` 时基与事件环 | 只置状态；持久化在任务里做；`app_core_tick_from_isr` 在 SysTick 中是唯一 timebase 生产者 |
| app task（优先级 3） | 10 ms tick：`app_poll_once`、`idis_app_second_step`、对象读写、维护帧 | 唯一的对象修改者；调度的主循环 |
| worker task（优先级 3，同 app） | `idis_app_save_critical_now` / `idis_app_save_periodic_now`：EEPROM/flash 持久化 | 只在 app 阻塞时运行；长阻塞（擦除 45–400 ms） |
| idle | FreeRTOS 空闲 | 不喂狗、不做业务；Tickless Idle 门禁见 §4 |

FreeRTOS 数值越大优先级越高；`configUSE_TIME_SLICING = 0`，同优先级不轮转。
worker 与 app 同优先级：worker 只在 app 调用 `vTaskDelayUntil` 或等待临界
保存信号量而阻塞时运行，既不能抢占对象修改，也不会拉长 10 ms tick。

### 1.1 配置冻结

| 宏 | 值 | 理由 |
| --- | --- | --- |
| `configTICK_RATE_HZ` | 100u | 10 ms tick；功耗与响应折中 |
| `configUSE_PREEMPTION` | 1 | 优先级抢占模型 |
| `configUSE_TIME_SLICING` | 0 | 不依赖未配置的轮转 |
| `configMAX_PRIORITIES` | 5 | 三级任务加 idle，留余量 |
| `configUSE_TASK_NOTIFICATIONS` | 0 | ROM 实测 1,088 B，先留给功能 |
| `configUSE_MUTEXES` | 0 | 今天无共享可变资源 |
| `configUSE_TIMERS` | 0 | 不用软件定时器 |
| `configSUPPORT_DYNAMIC_ALLOCATION` | 0 | 任务、队列和信号量全部静态；不编译内核 heap |
| `configSUPPORT_STATIC_ALLOCATION` | 1 | `xTaskCreateStatic` + `xSemaphoreCreateBinaryStatic` |
| `configUSE_TICKLESS_IDLE` | 1 | `active_mask` 全零且环空时进入 Tickless Idle |
| `configUSE_TICK_HOOK` | 1 | SysTick 钩子调用 `app_core_tick_from_isr`，作为 `app_core` 时基的唯一生产者 |
| `configCHECK_FOR_STACK_OVERFLOW` | 2 | 上下文切换时查 canary；两 lane +72 B |
| `configMAX_SYSCALL_INTERRUPT_PRIORITY` | 0xC0u | Cortex-M0 内核临界区上限 |

任务常量同样冻结：`APP_TASK_PRIORITY 3u`、`WORKER_TASK_PRIORITY
APP_TASK_PRIORITY`、`APP_TASK_STACK_WORDS 832u`、`WORKER_TASK_STACK_WORDS
512u`（worker 栈 512 words = 2 KiB）、`SAVE_QUEUE_DEPTH 1u`。任务、队列和
信号量的存储全部是 `entry_freertos.c` 的文件私有 `static`：零 FreeRTOS
动态堆，零 `nd_os_port_t`。

## 2. 任务、栈与时间属性

| 任务 | 优先级 | 栈 | 触发/周期 | 阻塞点 | WCET |
| --- | --- | --- | --- | --- | --- |
| app | 3 | 832 words = 3.25 KiB | `vTaskDelayUntil` 10 ms | 队列发送（非阻塞）、临界保存信号量（≤2000 ms） | 未实测 |
| worker | 3（`APP_TASK_PRIORITY`） | 512 words = 2 KiB | 保存队列 | 队列接收（无限期） | 未实测；单次保存含多个持久化块 |
| idle | 0 | `configMINIMAL_STACK_SIZE` 128 words | 调度器 | 无 | 无 |

worker 与 app 同优先级是有意的：保存必须相对对象修改原子。`configUSE_TIME_SLICING = 0`
下同优先级任务不轮转，worker 只能在 app 阻塞后运行；app 在 `vTaskDelayUntil`
或临界保存等待中阻塞，因此保存期间不会有对象修改，同时 10 ms tick 不再被
高优先级 worker 推迟。旧模型让 worker 高一级换原子性，已被当前模型取代。栈
大小来自链接期预算，**没有** `uxTaskGetStackHighWaterMark` 实测；溢出检测
已开（`configCHECK_FOR_STACK_OVERFLOW = 2`，canary，两 lane +72 B），只覆盖
任务栈，ISR/MSP 栈不在检测范围；high-water 仍是已知缺口（§9.4/§13）。

## 3. 通信与背压

- 保存队列深度 1（`SAVE_QUEUE_DEPTH = 1`）。保存是幂等的“写当前状态”，
  重复请求合并成一次，丢了请求不会丢信息。这是 §6.5 的“合并/只保留最新值”
  背压，不是无策略丢弃。
- `save_done` 二值信号量只做完成通知；`critical_pending` 标记只由 app 任务
  置位、由 worker 在保存完成后清。app 只在等待前/等待中读它，同一时刻只有
  一个写者，因此“标志 + 信号量”没有 §12.17 的检查/等待窗口。
- 临界保存等待上限 `2000 ms`；超时返回 -1，调用方继续走电源故障路径，但
  保存可能没完成。这个上限与 2 s 看门狗同量级，HIL 要确认最坏擦除下不会先
  复位。
- 没有 mutex（`configUSE_MUTEXES = 0`），因为今天没有两个任务同时改同一
  对象集：app 是对象唯一所有者，worker 只在 app 发送后运行。没有 workqueue；
  长阻塞的持久化用独立线程（§5.4）。

## 4. Tickless Idle 与休眠投票

- `configUSE_TICKLESS_IDLE = 1`；`FreeRTOSConfig.h` 把
  `configPRE_SLEEP_PROCESSING` 指向 `app_core_pre_sleep`。
- `app_core_can_sleep()` 只在 `active_mask == 0`、无待提交 brownout delta
  且三个 SPSC 事件环全空时返回 1；否则 pre-sleep 钩子把期望空闲 tick 置 0，
  不进入 WFI。存储、ESAM、UART TX、NPU/IPC 和 UI 通过
  `nd_power_fsm_hold/release` 投票。
- 唤醒后仍由 32.768 kHz LSE/LPTIM 单调时基记账；Tickless 不应答校时跳变。
- 第 1 步起 `configUSE_TICK_HOOK=1`，`vApplicationTickHook` 在 SysTick 中调用
  `app_core_tick_from_isr(idis_app_core())`；这是 `app_core` 时基与
  `EVT_LPTIM_TICK` 的唯一生产者。`app_task` 仍调用 `ndv_timer_tick` 维护旧
  定时器链表，但不再推进 `app_core` 时基。

### 4.1 IDIS 运行时与存储闭环（第 1 步）

- 时基：FreeRTOS `vApplicationTickHook` 在 SysTick 上下文走与裸机相同的
  `app_core_tick_from_isr`；`brownout_capture/step` 使用的 `app_core_now_ms`
  因此随 10 ms tick 单调更新，`app_task` 不再是第二个生产者。
- `EVT_BROWNOUT` 生产者：IDIS 板上真实可触发源是 ANA `VDCINDROP` 状态，由
  `ac_power_off_monitor()` 在 `on_second` 每秒采样一次；当前没有接 LVD/AC-loss
  硬件中断。只有 power FSM 处于 `RUN_FULL` 且没有 `brownout_op`/
  `brownout_event_pending`/`critical_save_deferred` 时，`on_second` 才在 AC
  采样前执行 `accumulate_energy()` / `accumulate_demand()`；检测到 AC 丢失沿
  时向 `app_core` 投递 `EVT_BROWNOUT` 后立即返回，不再执行 profile/calendar/
  scheduler 等 flash 尾部工作；之后 AC 仍丢失的每秒只做 AC 轮询并直接返回
  （不 drain、不跑尾部），AC 恢复后才恢复尾部。`app_core` 的零 OS power FSM
  进入 `BROWNOUT_SAVING` 并调用 `brownout_capture()`：把当前 128 B delta 快照
  到 `brownout_commit`（同时写入当时 pulse-store base generation），从 A/B 槽
  发起异步 EEPROM 写并持有 `ND_ACTIVE_STORAGE`。检测是每秒轮询，不是瞬时
  LVD 中断；正常秒的投递延迟调度界 = ≤1 s 轮询周期 + 本秒汇总（≤36 个脉冲/秒
  的 journal 追加，逐脉冲喂狗；位时序 HIL pending）+ 下一个 app tick
  （≤10 ms）；本秒汇总仍可能遇到 FULL 自动 commit，见下条边界；HIL 仍需验证
  20 ms hold-up 内的实际行为。
- 提交顺序：AC 丢失触发的关键保存置 `critical_save_deferred` 并绑定
  `brownout_event_pending`：在 `EVT_BROWNOUT` 真正被 app 事件循环消费并由
  `brownout_capture()` 清除 pending 之前，`brownout_step()` 不会提前执行关键
  保存（即使 P0 环前面还有 `EVT_CLOCK_FAULT` 等事件，也只在事件处理后顺序
  推进）。异步 delta 写完成（成功或失败）后 `brownout_step()` 释放 hold、在
  失败时也投递 `DELTA_COMMITTED` 解锁 FSM，然后 flush 延后的关键保存；周期
  保存和 pending 能量 commit 在 pending/异步 delta 未完成时让路，避免共用
  EEPROM 总线并发写。异步 EEPROM 页写时间使用
  `BOARD_EEPROM_PAGE_WRITE_MS = 5 ms`，由 `meter_config.h` 的静态断言约束。
- 恢复/去重：live delta 记录“自上次能量 base commit 以来接受的脉冲数”；
  boot 在 `load_persisted()` 之后由 `brownout_seed()` 读取最新有效 A/B delta，
  与 pulse-store 当前 base generation 对账：只有 generation 仍相等（之后没有
  关键保存或其他 commit 把脉冲折进 base）才对每 lane 计算
  `max(delta - journal_replay, 0)` 的缺失尾部，补入能量账并立即 commit 新
  base（若缺失尾部为 0，不写新 base，保留 generation 并用 journal replay
  计数重置 live baseline）；generation 已前进的旧 delta 只保留 generation，
  不重复计入。没有 delta
  时 live delta 用当前 journal replay 计数初始化，作为下一次快照的基线；任何
  成功的能量 base commit 后清空 live delta。不同方向/费率逐 lane 对账，重启
  后缺失的 buffered 尾脉冲进入能量账且不会重复计数。
- 存储窗口/锁：见 §5，第 1 步明确保持 sector read-through window 关闭，保留
  单 actor 的发送点纪律，不新增锁代码，也不开启窗口。
- FULL 自动 commit 边界（AC 丢失同秒仍可能发生）：AC 丢失沿的那个 `on_second`
  在采样 AC 前仍处于 `RUN_FULL`，`accumulate_energy()` 里的
  `nd_idis_energy_pulse` 若遇 `ND_PULSE_FULL`（容量或 marker 槽耗尽），会同步
  调用 `nd_idis_energy_commit`：`write_base` 把 836 B 能量账 blob（12 B header
  + 836 B + 4 B CRC = 852 B）写入 EEPROM base 槽（0xE800/0xEC00，5 ms 页写下
  9 次页写，正常页等待 45 ms；每段最多 8 次重试，页等待理论上界
  9×8×5 ms = 360 ms；EEPROM 的 1 ms `bus_delay` 每次喂狗，但 I2C 事务本身不
  喂）；随后 `journal_commit` 擦除并重写 16 KiB flash journal（4×4 KiB 扇区，
  flash driver 每扇区擦除超时 2000 ms、WREN 等待 1 ms，另写 2 个 16 B header
  各受 100 ms 页超时约束；`board_flash` 的 `bus_delay` 不喂狗，且同步循环不可
  抢占）。每次 `accumulate_energy()` 最多触发 1 次该 commit（commit 后 journal
  容量约 63k bit/方向，远大于 ≤36 脉冲/秒；该次调用方向和费率不变，marker 也
  只会重写一次），然后重试当前脉冲；因此 AC 丢失同秒的 pre-poll drain 最坏
  调度界 = ≤36 次 journal 追加 + 最多 1 次 FULL 自动 commit（EEPROM 页等待
  45 ms 正常 / 360 ms 含重试，加 16 KiB flash 擦写与 2 个 header 程序/校验，
  驱动理论超时上界 4×2000 ms + 2×100 ms；位模拟 I2C/SPI 实际耗时、擦除耗时和
  WDT 2 s 风险均 HIL pending）。这个路径可以在 AC 丢失投递之前把最坏耗时推高
  到远超 ≤1 s+10 ms，当前不能声称落在 20 ms hold-up 内；一旦 FSM 离开
  `RUN_FULL` 或 brownout 保存 pending/active，上面的 guard 会阻止后续 drain
  和重复 FULL commit。
- 最坏耗时/超时边界（第 1 步口径）：AC 检测是 `on_second` 每秒一次；检测到
  AC 丢失后投递 `EVT_BROWNOUT` 到下一次事件循环由 app tick 驱动（裸机立即，
  FreeRTOS ≤10 ms），投递前的正常秒汇总以 ≤36 个脉冲/秒 journal 追加计，且
  AC 丢失同秒还需按上一条叠加最多 1 次 FULL 自动 commit 的 45 ms EEPROM 页
  等待、16 KiB flash 擦写与驱动超时上界（HIL pending，不能声称 ≤1 s+10 ms
  或 20 ms hold-up）。异步 delta 为 128 B = 4×32 B MATCH + 1 页 WRITE（等待
  `page_write_ms=5 ms`，按 10 ms tick 取整）+ 4×32 B VERIFY，EEPROM 最多
  `ND_EEPROM_WRITE_ATTEMPTS=8` 次重试，按 app tick 估算最坏约 54 个 poll
  ≈540 ms（位模拟 I2C 的实际总线耗时与看门狗最坏间隔仍需 HIL 验证；WDT
  周期 2 s）；FreeRTOS 临界保存等待上限仍为 2000 ms（超时返回 -1），未完成
  保存不能声称已验证。上述是调度/重试上界，不是硬件 hold-up 证明；HIL/IAR
  继续 pending。

## 5. 共享资源与所有权

- 对象集（COSEM 对象、能量账、事件）归 app 任务；worker 读取它做持久化。
- EEPROM 和 MX25 flash 总线由 app 的查询路径和 worker 的保存路径共用。
  当前没有锁：worker 只在 app 主动 `xQueueSend` 之后才被唤醒，app 不会在
  一次存储事务中间发送，因此两者不会真正并行。这是“发送点纪律”，不是
  锁保证。
- 一旦出现第二个存储 actor（查询 worker、block session、开启扇区窗口），
  这个纪律失效；必须先有 store 级锁，再开窗口。见
  `docs/design/record-retrieval.md` §3。
- **第 1 步决策：保持 sector window 关闭，保留单 actor（app/worker 同优先级
  阻塞点）纪律，不在本轮开启读写窗口。** 理由：板级总线测量仍属 HIL，且开窗
  必须同时落地覆盖 EEPROM/flash 读、写、擦除的 store 级锁；本轮没有第二个
  查询 actor。代码在 `board_flash_init` 显式传 `enable_window=0`，并由
  `test_idis_board_flash_state` 锁定；未来开窗前先实现锁并更新本决策。

## 6. 看门狗

- app 在 `on_second` 入口喂一次；worker 在 `save_persisted` 的持久化块组之间
  喂（时钟/能量/需量/日历…，然后单动作/监视/限幅/镜像/设置，最后事件）；
  `save_energy_book` 在 commit 前后各喂一次；启动扫描每个 store read 后喂。
- 这是按任务的“活着就喂”，不是指南 §9.1 的集中监控。两个任务都喂，任一
  卡死仍会停喂；但 worker 卡在擦除中间时，app 被高优先级抢占，喂狗只靠
  worker 的块间喂。最坏擦除 45–400 ms（datasheet），块间间隔是否小于 2 s
  要 HIL 实测；`docs/design/energy-pulse-store.md` §10 与 HIL 手册已记录。

## 7. 对指南 §13 清单的状态

| 清单项 | 状态 | 说明 |
| --- | --- | --- |
| ISR 短小、只做立即的事 | 是 | IR ISR 只写 FIFO；持久化在任务 |
| ISR 只用 ISR-safe API | 是 | `board_ir_read` 的 ISR 只写 FIFO |
| 硬实时路径在硬件/ISR | 是 | 计量脉冲在中断累计，线程只消费 |
| 每个线程有拆分理由 | 是 | app=对象所有者；worker=长阻塞持久化 |
| 优先级有依据、方向正确 | 是 | FreeRTOS 大数优先；worker 同优先级，靠不轮转换原子性 |
| 栈实测 + 溢出检测 | 部分 | canary 只覆盖任务栈，ISR/MSP 不在内；high-water 未测 |
| 无忙等高优先级线程 | 是 | worker 阻塞在队列；app 用 `vTaskDelayUntil` |
| 无 workqueue/阻塞 handler | 是 | 不用 workqueue；长阻塞用独立线程 |
| 通信所有权清晰 | 是 | 对象 app 所有；保存请求合并 |
| 队列满策略与计数 | 部分 | 深度 1 合并；没有丢弃计数（保存幂等，不需要） |
| 互斥用 mutex、锁顺序 | 不适用 | 今天无 mutex；未来 store 锁要按 §7.2 选型 |
| 阻塞等待带超时 | 是 | 临界保存 2000 ms；队列接收无限期（worker 的常驻等待） |
| 无轮询式同步 | 是 | 队列/信号量；10 ms 是周期任务不是忙等 |
| 无“标志+原语”窗口 | 是 | 见 §3，单写者论证 |
| 单一所有者/仲裁 | 是（今天） | 存储总线靠发送点纪律；未来加锁 |
| 管理线程优先级不低于客户端 | 是 | worker 与 app 同优先级，靠阻塞点串行 |
| 异步链路容量/背压/计数 | 部分 | 容量 1 + 合并；无计数，因为幂等 |
| 硬件隐性阻塞源已审查 | 是 | flash 擦除、SPI 事务在文档与 HIL 清单 |
| 看门狗集中监控 | 部分 | 两任务各自喂；HIL 测最坏间隔 |
| 运行统计（CPU/栈/队列） | **缺口** | `configGENERATE_RUN_TIME_STATS=0`，无水位 |
| trace/测量验证 deadline | **缺口** | 只有 host 仿真；无目标 trace |

## 8. 决策与后续

- **不做**：任务通知（ROM 实测 1,088 B，当前余量 3,604 B，先留给功能）、
  workqueue（FreeRTOS 无原生实现；长阻塞用独立线程更合适）、mutex（无共享
  可变资源）。
- **已完成（W2-01a）**：静态分配（`xTaskCreateStatic` + 静态队列/信号量，
  去掉 12 KiB heap 与创建失败路径）；Tickless Idle 与 `active_mask` 门禁；
  裸机与 FreeRTOS 共用一个零 OS `app_core` 和三份 `wiring_*.c`。
- **后续（需要设计/ROM/HIL）**：
  1. 栈：加 high-water 采样（调试构建或启动日志），先量再定；溢出检测已开。
  2. tickless 唤醒延迟与深睡电流：功耗指标，需 HIL 量测。
  3. 运行统计：CPU 占用、栈水位、队列水位、丢弃计数；先设计再进固件。
  4. store 级锁：第二个存储 actor 或扇区窗口开启前必须落地。
  5. worker 调度重审：若 HIL 证明同优先级下 app 的临界保存等待超出预算，
     改用快照加低优先级 worker，或把保存搬回 app 任务并分段。
- 门禁：`tools/checks/check_rtos_model.py` 冻结配置与任务常量；`check:rtos` 继续管
  目标入口和 include 边界，并拒绝 `app_core.c` 的 OS 头文件和符号。

## 9. RN8615 core 0 (dual-core AMP product)

状态：2026-12-09。适用于 `targets/energy_control/rn8615_dualcore/core0`。Core 0
运行 FreeRTOS 11.3.3 的 RISC-V 端口；Core 1 是裸机保护核，不运行 RTOS。FreeRTOS
入口是 target 自带的 `core0/entry_freertos.c`，只创建一个静态 app task；
`infra/rtos` 不依赖 target 的 app 契约。

### 9.1 配置冻结

| 宏 | 值 | 理由 |
| --- | --- | --- |
| `configTICK_RATE_HZ` | 100u | SysTimer 32.768 kHz 下 327 tick 一周期 |
| `configUSE_PREEMPTION` | 1 | 与 IDIS 相同的抢占模型 |
| `configUSE_TIME_SLICING` | 0 | 单 app task，不依赖轮转 |
| `configMAX_PRIORITIES` | 5 | 与 IDIS 相同，留余量 |
| `configUSE_TASK_NOTIFICATIONS` | 0 | 不编译任务通知 |
| `configUSE_MUTEXES` | 0 | 没有共享可变资源 |
| `configUSE_TIMERS` | 0 | 不用软件定时器 |
| `configSUPPORT_DYNAMIC_ALLOCATION` | 0 | 两镜像无 FreeRTOS heap |
| `configSUPPORT_STATIC_ALLOCATION` | 1 | `xTaskCreateStatic` + 静态 idle |
| `configUSE_TICKLESS_IDLE` | 0 | 本产品未实现 tickless pre/post sleep 钩子 |
| `configCHECK_FOR_STACK_OVERFLOW` | 2 | 上下文切换 canary |
| `configCPU_CLOCK_HZ` | 32768u | SysTimer 的 tick 增量分母，不是核心时钟 |
| `configMTIME_BASE_ADDRESS` | 0 | 由产品 `vPortSetupTimerInterrupt` 编程 SysTimer |
| `configMTIMECMP_BASE_ADDRESS` | 0 | 同上；SoC 不暴露标准 CLINT 窗口 |

### 9.2 任务与栈

只有一个静态 app task：`APP_TASK_STACK_WORDS 256u`，priority 3u，入口
`core0/entry_freertos.c`。idle task 使用
`configMINIMAL_STACK_SIZE 128` words 的静态存储；没有 worker task，控制台和
AMP 收包都在 app task 的 10 ms tick 里轮询。ISR 栈复用主栈顶
（`__freertos_irq_stack_top = _sp`），链接脚本断言 8 KiB 栈余量。SysTimer
中断通过产品 `vPortSetupTimerInterrupt` 编程非向量 ECLIC ID7；FreeRTOS trap
入口由 `nd_rn8615_freertos_init` 装入 mtvec。

## 10. RN8615 core 0 ThreadX image

状态：2026-12-09。`core0_threadx` 链接真实 ThreadX 6.4.3：内核
`ports/risc-v64/gnu` 端口按 `__riscv_xlen` 选择 RV32 的 `sw/lw`，端口的
`tx_initialize_low_level.S` 是 RV64 且不参与编译，由
`core0/threadx_trap.S` 提供 RV32 版本（系统栈锚点、`__tx_free_memory_start`、
mtvec 与 trap 帧）。`core0/threadx_port.c` 在 `_tx_initialize_low_level` 中把
SysTimer compare 设为当前值加 327 tick，并把 ECLIC ID7 写成非向量
（`INTATTR.SHV=0`）、高电平触发。tick 处理在 ISR 内完成
（`TX_TIMER_PROCESS_IN_ISR`），`_tx_timer_interrupt` 由端口提供。

任务模型：`core0/entry_threadx.c` 是 target 自带入口，在
`tx_application_define` 里用静态 `s_app_task`（栈 256 words，priority 3）
创建 app task 后由 `tx_kernel_enter` 启动；没有 wake semaphore，循环用
`tx_thread_sleep(10)` 对齐 10 ms tick。入口不放共享
`infra/rtos/threadx` 组件，因为该组件还带 `module_loader.c`，而 6.4.3 没有
RV32 GNU 的 ThreadX Modules 端口（`txm_module_port.h` 缺位）。
`tx_user.h` 关闭可选表与动态分配路径。预算门禁把 `app_task` 的最坏栈
256 B 加 128 B trap 帧记到 1,200 B 的 `s_app_task` 上。无 HIL/Renode 运行
证据，任务执行与 tick 时序仍为 pending；327 tick 在 32,768 Hz 下约
9.98 ms，漂移按 HIL 项记录。
## 11. RNC406 双核 target 的 FreeRTOS 模型（记录，不冻结上表）

`targets/edge_ai/rnc406_ref/core0` 使用上游 FreeRTOS 11.3.3 的 RISC-V 端口，
是本文的第二个产品模型。它与 IDIS 的冻结表分属不同 target；`check_rtos_model`
只冻结 `targets/*/*/app/entry_freertos.c` 的 IDIS 入口，本节只记录取值和
理由，不参与该门禁。

| 配置 | 值 | 理由 |
| --- | --- | --- |
| `configTICK_RATE_HZ` | 100 | 10 ms tick，与 mtime 增量 327 对齐 |
| `configUSE_PREEMPTION` | 1 | 单 app task，保留抢占语义 |
| `configUSE_TIME_SLICING` | 1 | 只有 app 与 idle 同级时才轮转 |
| `configMAX_PRIORITIES` | 5 | idle 以上的应用优先级 |
| `configSUPPORT_STATIC_ALLOCATION` | 1 | 无内核 heap |
| `configSUPPORT_DYNAMIC_ALLOCATION` | 0 | 无 `pvPortMalloc` 路径 |
| `configCHECK_FOR_STACK_OVERFLOW` | 2 | 触发即停在 `vApplicationStackOverflowHook` |
| `configISR_STACK_SIZE_WORDS` | 256 | RISC-V trap 帧转入 `xISRStackTop` |
| `configMTIME_BASE_ADDRESS` | `0xE0030000` | 手工册 ch08 CLINT 兼容窗口 |
| `configMTIMECMP_BASE_ADDRESS` | `0xE0030008` | hart0 的 mtimecmp |

任务模型：一个 app task（优先级 3，栈 512 words，静态 `s_app_stack`），一个
idle task（静态 `s_idle_stack`，`vApplicationGetIdleTaskMemory` 提供）。app
task 每 10 ms 调一次 `app_tick()`/`app_poll_once()`；跨核交互只走
`components/ipc/amp` 的 SPSC 环和 GIC doorbell，Core1 不链接任何 RTOS。
RISC-V 端口在中断入口把 32 个寄存器（128 B）压到任务栈后切到 ISR 栈，
`tools/elf_budgets.toml` 用 `task_context_frame = 128` 记账。mtime 频率是
板级设计值 32768 Hz，尚无硅片或 Renode 测量，按 HIL pending 记录。
