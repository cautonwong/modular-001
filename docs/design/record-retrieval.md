# 记录型数据的检索（策略、实现与门禁）

状态：P-a/P-b/P-c 已实现；P-e 形式化在跑。本文是决定记录，三种策略各自
单页见 `docs/design/record-strategies/`。

## 1. 问题与基线

IDIS 的 COSEM profile GET 在 1152 行 PQ 上要扫整环。修改前的成本（`nd_store_t`
的 read 调用数，一次调用是一次 MX25 片选窗口）：

| 查询 | 修改前 | 今天（P-a+P-c） | 窗口开启（P-b） |
| --- | --- | --- | --- |
| 全量 GET | 2304 | 1152 | 36 次扇区填充 |
| value-range GET，M=N | 6912 | 2304 | 72 次扇区填充 |
| value-range GET，M=1 | 4610 | 2304 | 72 次扇区填充 |
| entry-range GET，k 行 | 2k | k | 触达的扇区数 |

- P-a：每条记录一次 128 B 整槽读，替代 20 B 头加 payload 的两次读。
- P-c：count 趟读过的记录在 write 趟复用，value-range GET 从 3N 降到 2N。
- P-b：`nd_sector_store` 的读透窗口，复用它已有的 4 KiB 扇区缓冲；一次对齐
  填充服务 32 条记录。

## 2. 选择

- **IDIS 默认：cache-first（P-b），加 P-a/P-c 两个前置。** 理由：成本由块事务数
  主导；窗口把一次全扫变成扇区数的操作，+8 B RAM、无新缓冲、不改持久化字节、
  不改 append 路径。
- **stategrid 默认：mbase 直接源（现有的 log manager + mark search），同步单帧。**
  698 的成本是 CPU 和 A-XDR，不是 SPI；现有路径已经只读一次窗口。多帧续传等
  `GET-NEXT` 实现后再上 budgeted cursor。
- **fallback：线性扫描。** 它保留为真实实现，不是注释。

## 3. 门禁与未决

- **窗口在固件里默认关闭。** 开启条件：板上实测 `t(4 KiB) < 8 * t(148 B)`。
  若总线按字节计费，窗口与整槽读字节数相同，收益消失；此时整槽读仍然是默认。
  绑定点在 `board_flash_init`（`nd_sector_store_init` 的 `enable_window`）。
  IDIS host runner 的组合根（`targets/host/idis_host_main.c`）开启窗口，供端到端
  测试使用，固件组合根不变。
- **FreeRTOS 开启前必须有 store 级串行化。** save worker（APP+1）与查询路径
  共用 `flash_sector` 缓冲和 SPI 总线；现在没有锁。锁端口由 target 组合根提供，
  infra 不依赖 RTOS。当前窗口关闭，所以风险未生效。
- **整槽读把短记录多读最多 108 B**（固定读 `slot_size`），用字节换事务；同样受
  总线测量约束。
- **ROM**：P-a −112 B、P-c +48 B、P-b +176..192 B（含关闭时的分支）。本机
  FreeRTOS IRQ 102,344 B，103 KiB 余 3,128 B；pinned 余量推算约 396 B。
- **并发两趟的计数一致性**：count 趟和 write 趟是两次独立扫描，若两趟之间发生
  append，数组头计数可能与行数不一致；两趟之间发生 reset 则相反。TLA+
  `formal/tla/ProfileGet.tla` 的并发 spec 给出明确反例（header 0、append 一条
  匹配记录、emit 1 行）。今天两趟都在同一任务上，不触发；在第二个 actor
  （save worker、查询 worker 或 block session）可能与 GET 重叠之前，必须加
  snapshot（count 时固定 head/entries）或 epoch 检查。本条不修，只由模型记录。

## 4. 698 的映射与取舍

- 选择器：记录索引、时间区间、数据项、collection/report 组合、多帧。
- 后端：`mbase_control_block_t` 内存映射，`log_manager_t` + `search_mid_way`
  负责 mark 查找，行从 `(read_ptr + i) % span` 直接读；成本在 CPU 和编码。
- **本次不改 698 的代码。** 没有测到的 IO 症状；`get_3_Event.c` 1416 行等
  legacy 路径没有干净接缝；为单一实现加端口是投机抽象。策略文档记录了将来的
  cursor 接法，等 `GET-NEXT` 续传落地再实现。stategrid 验收 92 条继续覆盖
  现有行为。运行期上界在 log manager 的 `nd_storage_read` 边界计数，形式化在
  `BladeFormal/MbaseSearch.lean`；两者都绕开 GET 的 legacy 编码层。

## 5. 可替换性落在哪

- `nd_store_t`（block 端口）是扇区窗口与其后备读的接缝，组合根在
  `board_flash_init` 选择开关。
- `nd_profile_store_read` 是记录级访问器，窗口开或关都不改调用方。
- COSEM 与 698 的消费者各自持有所需的选择语义；没有把线协议类型跨过端口。
- 查询游标（cursor-first）的端口**暂不实现**：只有一个实现时的抽象是债务，等
  延迟响应传输和第二实现出现再引入。

## 6. 验证

- 运行期：`test_profile_store_read_count`（1 次整槽读、CRC 失败关闭）、
  `test_idis_profile_path` 的计数断言（value-range 2N、全量 N、entry k）、
  `test_sector_store_window`（1152 槽 36 次填充、写失效、跨扇区旁路）、
  `test_idis_profile_window`（128 槽整表 GET 在窗口开关下响应逐字节相同，后备读
  128 → 4 次扇区填充）、`test_mbase_search_counts`（64 槽 mbase 环按序号和时间
  选择：计数趟 15 / 19 次 mark 读，每条记录一次整槽读）。
- 验收：IDIS 两个 target 各 12 条 `verdict=clean`；stategrid 92/92。验收不新增
  GET 用例：host runner 的验收语言不含 COSEM 请求，行集与编码由
  `test_idis_profile_path` 逐字节覆盖；验收继续覆盖采集与持久化。
- 形式化（P-e）：`formal/lean/BladeFormal/ProfileRing.lean`（槽映射单射、备用
  扇区不相交、连续扫描填充界、两趟读预算）、`formal/lean/BladeFormal/MbaseSearch.lean`
  （698 mark 搜索的 `ceil(log2 n) + 1` 探测界、窗口单调收缩、记录索引
  `(read_ptr + i) % span` 单射）、`formal/cbmc/profile_slot.c`
  （编译真实的 `nd_profile_store.c`，证明槽头校验与 payload 拷贝边界）、
  `formal/tla/ProfileGet.tla`（顺序 spec 证明 `CountEqualsEmitted` 和
  `GridStable`，并发 spec 给出上述反例）；都接进 `tools/check_formal.sh`
  （Lean 由 lake 的模块 glob 枚举）。
