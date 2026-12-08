# ADR-0005: 非阻塞 RTC 运行时与休眠投票

日期：2026-12-04

## Status

Accepted。适用于 `targets/metering/idis_single` 与 `targets/metering/stategrid_single` 的运行时
模型；W2-01a 之后 IDIS 的裸机和 FreeRTOS 入口共用同一个零 OS `app_core`。
取代 [ADR-0004](0004-rtos-thread-model.md) 的 worker 高一级原子性做法。由
`check:rtos-model`、`check-arm.sh`、host 单测和 formal 门禁守护。

## Context

W1-03 把运行时收敛到一条零 OS 的 RTC 事件链：三个优先级的 SPSC 环、单个
`app_poll_once()` 步进、四态 `power_fsm`、32 位 `active_mask`、LSE/LPTIM
单调时基，以及 EEPROM/NOR/ESAM 显式步进状态机。ADR-0004 选择让持久化
worker 比 app 高一级，用抢占换保存相对对象修改的原子性；代价是长保存期间
10 ms tick 和通信被推迟，且看门狗喂食依赖 worker 的块间喂。这个优先级是
为原子性打的补丁，不是任务本身的需要。

同优先级任务是可行的：`configUSE_TIME_SLICING = 0` 时同优先级任务不轮转，
worker 只有在 app 调用 `vTaskDelayUntil` 或等待临界保存信号量而阻塞后才
获得 CPU。app 阻塞时已完成本 tick 的对象修改，worker 运行期间 app 不会
修改对象；worker 也不能抢占 app 的 tick。原子性由此来自调度点，而不是
优先级差。裸机侧则由 `active_mask` 和事件环空作为 `__WFI`/深睡的门禁。

## Options

1. 保留 worker 高一级。否决：这是 ADR-0004 要移除的原子性 hack，长保存
   仍会推迟计量和通信。
2. worker 与 app 同优先级，保持 `configUSE_TIME_SLICING = 0`。选中：原子性
   由阻塞点保证，tick 不再被高优先级 worker 推迟，无新锁、无 ROM 增量。
3. worker 低于 app，加 mutex 让 app 在保存期间阻塞。暂不选：需要
   `configUSE_MUTEXES = 1`、锁顺序和 ROM 账；当前收益不抵复杂度。
4. 把持久化搬进 `app_poll_once()` 的异步步进。方向正确，但需要先把
   `nd_store` 全链路改成快照式异步引擎；本单元只落地驱动步进机和掉电
   delta 路径，剩余调用点保留兼容 wrapper。后续单元继续迁移。

## Decision

- IDIS FreeRTOS target 的 worker 与 app 同为 `APP_TASK_PRIORITY = 3u`；
  `WORKER_TASK_PRIORITY` 定义为 `APP_TASK_PRIORITY`。保存队列深度 1 和
  临界保存信号量不变。
- 裸机 target 的运行时是 `app_poll_once()`：每次取一个最高优先级事件，
  P0 先于 P1 先于 P2；无阻塞循环、无 OS 头文件。
- `active_mask` 由异步存储、ESAM、UART TX、NPU/IPC 和 UI 任务持有。只有
  `active_mask == 0` 且三个事件环为空且没有待提交的 brownout delta 时，
  才允许 `__WFI`/Deep Sleep/Tickless。
- 存储与 ESAM 的忙等改为显式步进状态机，由 LPTIM tick 或完成事件驱动；
  超时/错误 abort 并 fail closed。同步入口只作为未迁移调用者的兼容 wrapper，
  内部驱动同一状态机。
- 时基以 32.768 kHz LSE/LPTIM 计数为准，跨深睡、DFS 和校时跳变单调；
  LSE 失振切内部 RC 并上报 `EVT_CLOCK_FAULT`。
- `EVT_BROWNOUT` 进入 `BROWNOUT_SAVING`，关断非必要域并只提交固定 128 字节
  `brownout_delta_t`。

## Consequences

- 保存不再抢占 10 ms app tick；周期性保存在 app 阻塞的窗口内运行。
- 临界保存仍同步等待 worker，上限 2000 ms；若 HIL 证明超时，按回退条件处理。
- 没有 mutex；同优先级模型依赖 `configUSE_TIME_SLICING = 0`，由
  `check:rtos-model` 冻结。
- 异步步进机已落地；FreeRTOS target 的 `nd_store` 调用链仍走兼容 wrapper，
  完整非阻塞持久化需要后续快照引擎，不在本 ADR 声称为已完成。
- 没有 HIL 或真机功耗测量；深睡电流、唤醒时延和掉电保持时间仍是 HIL 项。

## Evidence

- `tests/unit/test_spsc_rtc.c`、`tests/unit/test_power_timebase.c`、
  `tests/unit/test_async_storage.c`、`tests/unit/test_brownout_delta.c`。
- `formal/cbmc/spsc_ring.c`、`formal/cbmc/brownout_delta.c`；
  `formal/tla/PowerSleep.tla` 与 `tools/check_formal.sh` 的登记。
- `tools/checks/check_rtos_model.py` 的 `WORKER_TASK_PRIORITY APP_TASK_PRIORITY`
  冻结；`docs/design/freertos-thread-model.md` 同步。
- `tools/checks/check-arm.sh` 的 Cortex-M0 严格编译。

## Reversal conditions

- HIL 证明临界保存等待超过 2 s 看门狗或 app 的 10 ms deadline：先加
  store 级锁与快照，再考虑恢复有界的 worker 优先级。
- 出现第二个存储 actor、扇区窗口或 NPU/IPC 并发持有存储总线时，同优先级
  串行假设失效，必须先落锁和 `active_mask` 归属。
- `configUSE_TIME_SLICING` 被改为 1，或 FreeRTOS 调度器版本改变同优先级
  行为时，本决定作废并重新评审。
