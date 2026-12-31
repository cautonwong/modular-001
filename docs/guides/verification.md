# 验证与约束

目标：把能机器检查的约束写进代码和 CI，让后续功能工作只剩“各就各位、填空”。
每一层都给出可重跑的证据，不依赖人的记性。

## 0. 规格与独立预期

先写规格，再写代码和测试。规格放单元 brief 或 `docs/plans/<unit>-spec.md`，
最少五栏：

1. 业务规则：输入到输出的判断。
2. 不变量：任何时刻必须成立的状态。
3. 可观测输出：用户或协议能看到的值，例如 DAR、GET 回读、relay.log、ELF section。
4. 验收判据：每条输出对应的期望值。
5. 非目标：本单元明确不做的部分。

测试的期望值从这五栏来，不从实现读。实现方写的断言不能单独作为独立证据；
verifier 至少独立推导一个期望值，并把推导写在 VERDICT 里。baseline/treatment
对照只证明差异存在，不证明期望值正确。规格有歧义时停在规格，不带歧义实现。

## 1. 编译期约束

- `tools/checks/check-arm.sh` 对 `domains/`、`components/` 用
  `-Wall -Wextra -Werror -Wmissing-prototypes -Wshadow -Wundef
  -Wstrict-prototypes` 按 Cortex-M0 交叉编译。
- `host:strict` 对共享主机代码再加 `-Wshadow -Wundef -Wstrict-prototypes
  -Wvla -Wformat=2 -Wnull-dereference -Wduplicated-cond -Wlogical-op
  -Wjump-misses-init`，测试夹具额外关闭只会误报的
  `-Wmissing-prototypes`、`-Wmissing-braces`、
  `-Wmissing-field-initializers`。
- `tools/checks/check-legacy.sh` 保留 `-w` 压厂商噪声，但用
  `-Werror=implicit-function-declaration` 把隐式声明变成错误，并编译
  `stategrid_meter_entry.c` 等旧源文件。
- 数据形状用 `_Static_assert` 钉死，放在类型定义旁边：
  - `components/profiles/idis_pack3/cosem/nd_idis_registry.h`：注册表条目、RAM 镜像、
    EEPROM 地址空间。
  - `components/profiles/idis_pack3/cosem/nd_idis_profile_table.h`：表项数不超过聚合容量。
  - `domains/common/allocator.h`：`ND_ALLOC_ALIGNMENT`；每个通过分配器获得的
    聚合在自己的 `.c` 里断言 `_Alignof` 不超过该值。
  - `components/profiles/stategrid_single/persistence/legacy_energy_layout.h`：掉电保存区
    偏移不变。
- 固件 ROM 预算由 `build/idis.ld` 的链接断言和
  `tools/checks/check_idis_firmware.py` 的 ROM load span 共同守住。`rom=` 是
  `.isr_vector`、`.text`、`.ARM.exidx` 和 `.data` 的 LMA 跨度，含 section
  间的对齐填充，等于链接产物的 `.bin` 大小，不是 section 大小之和。CI 矩阵的
  `[target:irq-rom] rom=` 仍按 section 大小之和打印，比 load span 小 1–2 B；
  以 checker 的 load span 为准。

### 加一条新约束

1. 能编译期判断的，写成 `_Static_assert`，消息写清“为什么”。
2. 只能运行期判断的，在最早的可信边界检查并返回错误码；不要静默截断。
3. 约束涉及硬件布局时，同时更新对应检查脚本和验收用例。

## 2. 静态分析

`host:analyzer` 用 GCC `-fanalyzer` 对生产库做路径敏感、单编译单元内的跨函数分析：

```sh
cmake -S tests -B build/ci-analyzer -G Ninja -DBLADE_BUILD_SIM=OFF \
  "-DCMAKE_C_FLAGS=-Wall -Wextra -Werror -fanalyzer"
cmake --build build/ci-analyzer --target \
  blade_domain blade_components blade_idis_skeleton blade_infra \
  blade_target_stategrid blade_services blade_target_host blade_ai blade_npu
```

测试夹具不参与这一层：fake 端口的空指针/未初始化告警是噪声。生产库当前零告警，
所以它是硬门禁。

`tools/checks/check_param_tables.py` 用编译后的 `firmware_sim` 符号大小校验
`mapper_698.c` 的 `parameter_item[]`。直写行要求 `len` 不超过数组大小；长度前缀行
要求首字节不超过数组大小减一。CI 的 `check:param-tables` 在 host build 之后运行，
自检用 `--self-test`。

`host:conversion` 用 `-Wconversion -Wsign-conversion -Wcast-qual
-Wdouble-promotion -Wfloat-conversion` 构建生产库，不启用 `-Werror`。
`tools/checks/check_conversion.py` 按文件和告警类别计数，对比
`tools/conversion_baseline.txt`。新增类别或计数上升会失败；修掉告警后用
`--update` 下调基线。

`tools/checks/check_dead_code.py` 按文件统计 `#if 0` 块，对比
`tools/dead_code_baseline.txt`。新增块或计数上升会失败；删掉死代码后用
`--update` 下调基线。

## 3. 运行时验证

`host:strict` 用 AddressSanitizer 和 UndefinedBehaviorSanitizer 重跑全部单元测试，
`-fno-sanitize-recover=all`，任何越界、未定义行为都会让 CI 失败。它已经抓到过：

- `nd_demand_t` 要求 8 字节对齐，而测试用的 fake 分配器只对齐到 4 字节；
- `nd_arena_init` 现在把基址对齐到 `ND_ALLOC_ALIGNMENT`，并覆盖错位基址耗尽
  容量的边界；
- `nd_ic_mbus_client_set` 的内层 `channel` 遮蔽外层变量；
- `nd_ic_association` 的 `generate_certificate_request` 把未初始化的栈缓冲当公钥；
- `components/core/fifo/fifo.c` 的 `fifoBuf_getByteCount` 从未写输出参数，且无人调用。

`host:sim-san` 用 ASan 和 UBSan 重跑 `firmware_sim`、stategrid 验收矩阵，以及两个
IDIS 验收套件（用同一个 sanitizer 版 `idis_host_runner`）。它关闭 alignment 检查：
host 指针是 8 字节，legacy 布局按 4 字节假设，对齐告警描述的是仿真器而不是目标。
它已经抓到：

- `mapper_698.c` 把 `131 << 24` 当有符号 `int` 移位；
- `nd_calendar_total_day` 和 `GetTotalDay` 用未校验的月份索引 13 项表；
- `resource_tool.c` 按 160 字节请求读 128 字节栈缓冲；
- 事件 OAD 列表、分钟冻结深度、备用时区表的初始数组短于参数块字段，
  `para_init` 越界读相邻 rodata；
- `GET_f_Other` 解引用空的 698 上下文；
- `nd_idis_single_action_load` 接受持久化记录里超过 8 个时段的 `time_count`；
- `ctl_11_read.c` 用 `unsigned long` 接收 4 字节 DI，LP64 host 上高 4 字节未初始化。

执行性能、功耗与唤醒、掉电安全三项预算的目标、测量方法和当前值见
[运行预算](../design/timing-budget.md)。`check:budgets` 在 CI 里重跑 sim 测量并
记录当前值；没有 HIL 证据的项保持 pending。

## 4. 有界穷举与性质测试

对状态空间小、输入长度有界的纯函数，用穷举代替抽样。当前覆盖：

- `tests/unit/test_axdr.c`
  - 所有 65536 个两字节输入：`nd_axdr_skip_value` 和 `nd_axdr_get_length`
    不越界，`pos <= len`。
  - 恰好 16 层嵌套通过，超过 16 层被拒绝（防栈递归）。
  - 0x83 三字节长度超过 `UINT16_MAX` 时拒绝，不静默截断。
- `tests/unit/test_calendar.c`
  - 2000-2099 的每一天：`total_day` 单调递增且 `from_total_day` 往返一致。
  - 记录两位年份公式在 2100 年回绕的既有约束。
- `targets/metering/idis_single/tests/unit/test_idis_registry.c`
  - 有效 blob 的每个字节位置取遍 0..255，除原值外全部被校验和/格式检查拒绝。
- `targets/metering/idis_single/tests/unit/test_idis_single_action.c`
  - 持久化记录的 `time_count` 取遍 0..8 通过，9..255 全部拒绝。
- `tests/unit/test_bitarithm.c`
  - 全部 16 位输入与参考实现逐位比较 `msb`、`lsb` 和置位数。
- `tests/unit/test_pulse_store_properties.c`
  - unary lane 的两个字节位置取遍 0..255：重启恢复的计数等于连续清零位，
    第一个置位之后不再计数（TLA+ 前缀不变量的实现侧）。
  - 三个 marker 的 16 字节各取一个 bit 翻转（384 个样本）：CRC 失败的 slot
    被跳过，replay 总数保持 6 且不重复计数。
- `targets/metering/idis_single/tests/unit/test_profile_store.c`
  - 元数据前 32 字节逐字节取遍 0..255，初始化、条目数和索引读取在任意损坏下不越界。
- `targets/metering/idis_single/tests/unit/test_idis_profile_window.c`
  - 128 条记录的整表 GET 在窗口关闭和开启下返回逐字节相同的响应；后备读从
    128 次整槽读降到 4 次扇区填充，即触达的扇区数。
- `targets/metering/stategrid_single/tests/unit/test_mbase_search_counts.c`
  - 64 slot 的 mbase 环按序号（mode 1）和时间（mode 2）各查一次。计数趟只付
    mark 搜索，实测 15 / 19 次 4 字节 mark 读，上界 30（2 次 smoke 加每趟最多
    7 个窗口、每窗口一次 mid 加一次边界读）；每条记录再付一次整槽读。
- `tools/generators/fuzz_idis_eeprom.py`
  - 用 sanitizer 版 host runner 播种 EEPROM，按 512 字节步长翻转一个字节，
    128 个样本必须退出 0。这是确定性采样，不是随机 fuzz。
- `tests/fuzz/` 和 `tools/checks/check_fuzz.sh`
  - 十三个 libFuzzer target（dl698、dl645、dlms、ESAM、Modbus、OTA header、模块 header、
    EEPROM/Flash recovery、AI 模型 header、DLMS security、boot bspatch/file_handler、
    645 ctl_03 安全认证、698 set_action 与 capture 辅助）在 ASan+UBSan 下各跑 seed corpus 加
    10000 次变异；任何 crash、leak 或 UB 失败。seed 以文本 hex 提交，raw corpus
    和二进制只落在 `<scratch>`。缺 clang 时打印
    `SKIP (tool missing: clang with libFuzzer)`，`--strict` 失败。首个 W2-04 运行
    发现并修复了 698 截断长度 form 的越界读（见 `tests/fuzz/README.md`）。
### 加一个有界穷举测试

- 输入空间要能算清上界，写进测试名或注释。
- 循环里只断言不变量，不要依赖随机数。
- 在 `host:strict` 下跑，让 sanitizer 兜住越界。

## 4.1 形式化检查

`tools/check_formal.sh` 跑两组检查：CBMC（C 源码有界验证）和 TLA+（协议模型
检验加 trace conformance replay）。`tools/check_formal_negatives.sh` 对每个
CBMC harness 注入一个具体故障，要求 CBMC 报出失败属性。两个脚本都支持
`--strict`，本地缺工具时跳过，GitHub workflow 安装后按 `--strict` 运行。
TLA+ 的 jar 从 `TLA2TOOLS`、`formal/tla/tla2tools.jar`、`<scratch>/tla2tools.jar`
或 `/opt/formal/tla2tools.jar` 依次查找，不提交 jar。每个 CBMC stage 钉住
property 数，CI 用 CBMC 5.12（jammy 包，下载时校验 sha256），版本不符即失败。

Frama-C/Eva 和 Lean 算术模型已按形式化收敛决定
退役：Eva 的
store harness 与 CBMC 的 store 证明重叠，Lean 的算术模型没有细化到 C 实现。
退役后 CBMC 是唯一的 C 源码级有界验证器；变异负例保证 proof 不会静默缩小。

| 工具 | 方法 | 当前覆盖 |
| --- | --- | --- |
| CBMC | 有界模型检验，按 harness 声明的路径和展开深度枚举 | A-XDR、脉冲 header、profile slot、两个 store、SPSC 环、双核 AMP 邮箱/环、掉电 delta、OTA 头、模型头与 arena 切片、模块 ABI 指针区间与元数据门禁、GET block transfer 状态机 |
| CBMC 变异负例 | 对生产源注入一个具体故障，control 必过、mutant 必失败 | 每个 CBMC harness 至少一条（23 条，见 `formal/cbmc/negative/cases.txt`） |
| TLA+ | 显式状态模型检验 | block transfer、脉冲 journal、profile GET、power sleep、双 slot 快照、双核 AMP 邮箱 |
| Trace replay | TLC 导出边界 trace，逐步驱动真实生产 C 并比较投影状态 | 六个模型全部回放（power sleep、双 slot 快照、能量脉冲 journal、双核 AMP 邮箱、block transfer、profile GET）；每模型注入一个 C bug 必失败 |

- `formal/cbmc/axdr_length.c`：四个符号字节输入，CBMC 证明长度解码不越界，
  0x81/0x82/0x83 的消耗字节数正确，保留形式被拒绝；0x83 的 24-bit 值在
  `UINT16_MAX` 以内时返回该值，超出时置 `err` 并返回 0。
- `formal/cbmc/axdr_skip.c`：符号化的定长标签和缓冲区长度，CBMC 证明完整值
  消耗固定字节数，截断值返回错误，位置始终在缓冲区内。
- `formal/cbmc/axdr_698_len.c`：直接编译 698 legacy 长度解码器
  （`nd698_axdr_codec.c`），剩余字节数符号化。CBMC 证明字符串、bit string 和
  定长标量的返回值不超过剩余字节，帧长不足时返回 0 且不越界读取；递归的
  array/structure 由 `tests/unit/test_nd698_axdr_codec.c` 覆盖，CBMC 5.12 无法
  在可用规模内编码该递归。
- `formal/cbmc/ota_header.c`：OTA 签名头（112 字节）和 16 字节上限的 payload
  缓冲区符号化，payload 长度在界内符号化。CBMC 证明 `nd_ota_verify_image` 在
  magic、版本、回滚计数、长度、SHA-256 和注入 Ed25519 端口各分支上的读取都
  不越界，返回值属于契约错误码；注入端口收到的消息恒为 48 字节签名前缀，回滚
  计数小于当前计数时返回 `ND_OTA_VERIFY_ROLLBACK`。删除 magic 检查、删除回滚
  检查、把端口消息长度改成 0 三个变异各有一行 CBMC 负例。
- `formal/cbmc/mod_abi_bounds.c`：直接编译 `nd_mod_abi` 的元数据门禁。CBMC
  证明 magic、ABI major/minor、flash/RAM 槽容量和 Capability ACL 各拒绝分支返回
  对应错误码，兼容元数据返回 OK；生成的 `nd_mod_ptr_in_slot` 拒绝下溢、超长和
  越界区间，接受区间的偏移加法不溢出；`nd_mod_verify_image` 的空端口和短镜像在
  进入 SHA-256 之前被拒绝（整镜像哈希由 `ota_header.c` 覆盖）。删除 metadata
  magic 检查的变异会被 negative 断言报出。
- `formal/cbmc/drive_foc.c`：直接编译 `bldc_foc.c`，配置、角度、目标占空比与
  物理采样全部符号化，证明电流/温度/堵转硬保护、单步清零、未清除期间锁存、
  不安全清除被拒绝，以及安全清除后恢复。
- `formal/cbmc/ota_slots.c`：直接编译 `nd_ota_slots.c`，证明 A/B OTA 槽状态机
  对较低 security_counter 的候选拒绝且不改状态，合法最大启动次数后未确认测试槽
  回退为 REVERTED。
- `formal/cbmc/rt_sched.c`：证明任务 id 始终落在有效区间或 NONE、预算准入拒绝
  超限任务、低优先级到期任务先于饥饿被选中、完成代际不匹配被拒绝并推进
  stale_count，以及进度看门狗在必需域位缺失时拒绝。
- `formal/cbmc/sample_block.c`：直接编译 `nd_rt_timing.c` 与
  `nd_sample_block.c`。CBMC 证明环形缓冲索引不越界、当前值与高水位不超过容量、
  满环时 dropped 与 deadline_miss_count 可见递增，且 32 位周期回绕减法无溢出。
- `formal/cbmc/mpu_slot_isolation.c`：直接包含
  `targets/edge_ai/arc_diag_node/core0/module_slots.c`（product.toml
  `[modules]` 值）并编译 `nd_mod_slot.c`。CBMC 证明四个槽的 RBAR/RLAR 对
  32 字节对齐、启用、恰好覆盖预留区，代码槽 AP=0b11 只读可执行、数据槽
  AP=0b01 可写不可执行（非特权模块可 fetch 和写自己的槽），槽外地址不被任何
  区域覆盖；`FAULT` 只清故障槽的 active 位、只置它的 fault
  位并保持其他槽与 resident mask 不变，`FAULTED` 只能经 `RESTARTING` 回到
  `ACTIVE`；槽外指针、未激活槽和缺失 capability 全部 fail closed。把故障
  路径的 active 位清除改成置位的变异会被 negative 报出。
- `formal/cbmc/pulse_headers.c`：符号化的存储后端和代际号（`--nondet-static`），
  CBMC 证明 base 记录和 journal header 的解析不越界，magic、version、长度或
  代际不匹配时不接受，接受时字段与 CRC 一致。
- `formal/cbmc/profile_slot.c`：直接编译 `nd_profile_store.c`，`--nondet-static`
  让每个 slot 的 magic、version、length 和存储 CRC 九个决策字节符号化。CBMC
  证明 `read_slot` 和 `nd_profile_store_read` 拒绝错误版本、`1..slot_size-20`
  之外的长度、未知 magic 和 CRC 不匹配；接受记录的 payload 不超过
  `slot_size - 20` 和调用者 capacity，payload 拷贝与存储字节一致，store 读取
  不越界，窗口外索引在触碰 store 之前被拒绝。
- `formal/cbmc/byte_store.c`：直接编译 `byte_store.c`，8 字节后端和请求符号化。
  CBMC 证明越界读写在触碰目标或后端之前返回 -1，in-range 读只写 length 字节
  且返回存储字节，in-range 写只改目标范围。
- `formal/cbmc/store_queue.c`：直接编译 `nd_store_queue.c`，深度 4 的描述符环
  与同键合并请求符号化。CBMC 证明环形 `head`/`count` 始终在配置深度内、
  `high_watermark <= depth`、满队 S0 返回 `ND_ERR_BUSY` 且不静默丢弃、
  同键合并计数单调递增，完成通知只交付最新 `generation`；移除 S0 背压守卫的
  变异会被 negative 报出。
- `formal/cbmc/sector_store.c`：直接编译 `sector_store.c`，8 字节设备、2 个
  4 字节扇区，后端和请求符号化。设备按 NOR 语义建模：擦除置 0xFF，program 只清位
  （`memory &= buffer`），所以删除空白检查或读改写分支后，重写非空扇区会被证明
  失败。CBMC 证明越界的读、写和越界或未对齐的擦除返回 -1 且不改后端；窗口读
  （填窗和第二次命中）与直接读一致；写保留范围外字节，含跨扇区和重写扇区；擦除
  只把请求的扇区置 0xFF；写和擦除都使窗口失效。设备读、擦、写各有一个始终失败的
  回调；窗口填充和直接读、擦除、写各分支的错误返回都被断言为 -1，擦除失败还
  断言后端不变。
- `formal/cbmc/spsc_ring.c`：直接编译 `spsc_ring.c`，容量符号化为 1/2/4/8/16。
  CBMC 证明满环拒绝额外 push、未读槽不被覆盖、pop 只返回已 push 的项且保持
  FIFO 顺序、清空后为空、环回绕后仍保持这些性质。host 单测覆盖原子实现；
  CBMC 用 `-DND_SPSC_NO_ATOMICS` 的单核模型证明边界。删除满检查的变异会
  被 `check_formal.sh` 的 negative 断言报出。
- `formal/cbmc/amp_ipc_spsc.c`：直接编译 `components/ipc/amp/dualcore.c`，
  每个入口一次证明以避免 64 字节 slot 拷贝撑大 SAT。`check_full_empty` 证明
  空环拒绝 pop、满环拒绝额外 push、count 精确、FIFO 顺序和消息体保持；
  `check_wrap` 证明索引越过 mask 回绕后仍保持这些性质。`--bounds-check` 和
  `--pointer-check` 覆盖 slot 索引不越界。删除满检查的变异会被 negative 报出。
- `formal/cbmc/amp_ipc_mailbox.c`：证明 release 前 Core 1 不能 ready、Core 0
  不能 gate；ready+idle+双环空才允许 gate；非空邮箱或 busy 的 Core 1 阻止
  gate。把 ready 的 release 前置条件删掉的变异会被 negative 报出。
- `formal/cbmc/brownout_delta.c`：直接编译 `brownout_delta.c`。CBMC 证明
  seal 后的 128 字节记录有效、decode 只接受精确长度且保留字段、覆盖前缀
  124 个字节的任意单 bit 改动都被 CRC 拒绝、null 输入被拒绝、newest 在
  两槽有效时选较高代、单槽 torn 时选有效槽、双无效返回 NULL，且代际比较
  在 0xFFFFFFFF→1 回绕时仍选新槽；删除 CRC 检查的变异会被 negative 断言报出。
- `formal/cbmc/ai_model_header.c`：直接编译 `components/ai/runner/model.c`，
  128 字节模型 payload 和调用方 arena 大小符号化（`--nondet-static`）。CBMC 证明
  解析成功时输入/输出张量不超过 4096 字节、权重跨度落在 payload 内，arena 规划
  成功时切片不重叠、总长不超过调用方 arena 且无整数溢出；删除权重边界检查的
  变异会读到 payload 之外并被 negative 断言报出。
- `formal/cbmc/block_transfer.c`：直接编译
  `components/services/block_transfer/block_transfer.c`，块总数符号化为 1..4，
  随后六次符号化块号请求。CBMC 证明 init 为空闲、start 拒绝 0 并保存总数、
  只有活动传输的期望块被接受、接受后游标只前进一次、最后一块关闭传输且
  `is_last` 一致，拒绝时视图三个字段完全不变，游标始终在
  `1..total_blocks+1`；最后一块不关闭传输的变异会被 negative 报出。
- `formal/tla/BlockTransfer.tla`：block transfer 状态机，TLC 检查已服务块是
  `1..next-1`、不重复、完成后关闭、新 NORMAL GET 从块 1 重新开始。生产 C
  状态机由 `formal/tla/replay/BlockTransferTrace.tla` 回放。
- `formal/tla/EnergyPulse.tla`：能量脉冲 journal 的崩溃协议。覆盖
  NO_BASE/INVALID/ACTIVE/FAULT、每方向 unary lane、marker 时间线、base 双 slot
  与 generation、journal header 代际。TLC 在 2 方向、Capacity=2（每方向 2 bit）、
  Markers=2、Granularity=2、MaxGen=2（2 代 base）、MaxPulses=3（每方向 3 个
  脉冲）的界内穷举，检查恢复不重复计数、
  每次 commit 窗口内已接受丢失不超过 granularity、journal 只在代际匹配时计入、
  base generation 单调、marker 时间线有序、恢复的 bit 是连续前缀。lane
  program 的在线错误（设备报错但引擎继续运行）也在模型内：RAM 回滚到
  append 前，脉冲不计入 accepted。
- `formal/tla/Snapshot.tla`：stategrid 双 slot 能量快照，MaxGen=3，每个写步可
  撕裂；恢复选最高代且 header/blob/CRC 完整的 slot，检查恢复代/值不混合、
  无有效 slot 才恢复 0；设备读错误不在模型内，由
  `tests/unit/test_energy_snapshot_adoption.c` 覆盖。
- `formal/tla/PowerSleep.tla`：power FSM 的休眠门禁与掉电抢占。状态为
  RUN_FULL/RUN_LOW_POWER/BROWNOUT_SAVING/DEEP_SLEEP，`Jobs` 为 storage/esam
  两个投票位。TLC 检查 `active_mask != 0 => state != DEEP_SLEEP`、
  DEEP_SLEEP 时 mask 全零且事件环空且无待提交 delta、以及 brownout 一旦置
  deltaPending 就必在 BROWNOUT_SAVING；delta 提交在 AC 恢复已到达时回
  RUN_FULL、在 LVD 已清除时回 RUN_LOW_POWER，`BrownoutDrain` 保证无待提交
  delta 的 BROWNOUT_SAVING 总有出口。事件投递、job 启停、休眠请求、掉电、
  LVD 清除、delta 提交和 AC 恢复交错穷举，0 错误。
- `formal/tla/DualCoreIpc.tla`：双核 AMP 邮箱与电源门禁。状态覆盖
  INITED/RELEASED/READY 引导、两核 SPSC 环、Core 1 idle/busy 与 gate ack、
  RUN/DEEP_SLEEP/BROWNOUT 电源态。`Messages={1,2,3}`、`Capacity=2`、
  `MaxMessages=3` 的界内穷举检查 `received \o ring = sent`（不丢、不重、不乱序）、
  gated 时 Core 1 必须 ready+idle+环空且已 ack 请求、brownout 必清 gated、
  release 前不可 gate。断电/上电过程中的旧消息、非原子 64 字节拷贝和 D-Cache
  一致性不在模型内，由 CBMC 的 slot 边界和 HIL 覆盖。
- `formal/tla/ProfileGet.tla`：profile GET 的 `SnapshotSpec`。在 4 slot（2 槽
  ring 加一个备用扇区、每扇区 2 槽）的界内实例上，append、reset 和两趟扫描
  交错；GET 先取 head/entries/next_sequence 快照，两趟都从快照推导物理槽并
  校验记录头 sequence 等于 `snapshot.next_sequence - snapshot.entries +
  index`。TLC 检查 `TypeOK` 和 `CountEqualsEmitted`（header 是已发行行数的
  上界，GET 完成时相等）。append 与 reset 在 head 扇区对齐时先擦除整个扇区；
  快照窗口内被擦空的槽让读失败，GET 返回 operation-not-possible。旧的两趟
  协议（`LegacySpec`）和 pass 之间并发 append 的反例（`LegacyConcurrentSpec`：
  count 后 append 一条匹配记录，emit 发行两行）保留为文档，不被 cfg 检查。
  生产 GET 通过 `nd_ic_profile_generic.h` 的 `nd_profile_get_start/
  count_step/emit_start/emit_step` cursor 接缝执行；`ProfileGetTrace.tla`
  把 LegacyConcurrentSpec 的反例逐步回放，旧实现的 live-entries 行为作为
  注入 mutant 必须失败。
  sequence 抽象为无界 Natural，16 位回绕别名不在证明范围。
- `formal/tla/replay/PowerSleepTrace.tla`：power FSM 的确定性边界 trace
  （事件投递、job 启停、两次被拒/一次允许的休眠请求、深睡唤醒、brownout、
  delta 待提交时的 AC 恢复与 LVD 清除、delta 提交、AC 恢复）。TLC 导出 17 步
  trace，`formal/tla/replay/replay.py` 逐步驱动 `domains/common/power_fsm.c`，
  比较状态、active mask、ring 标志、effects 和 wakeup reasons；把深睡转换
  改坏的 C mutant 必须失败。
- `formal/tla/replay/SnapshotTrace.tla`：双 slot 快照的边界 trace（gen1 完整
  提交、gen2 blob 撕裂、重启、重试 gen2）。每一步的 TLA 写阶段映射为
  `nd_pulse_snapshot` 的 program-limited commit，比较重启后消费者扫描到的
  status/generation/value；关闭 CRC 校验的 C mutant 必须失败。
- `formal/tla/replay/EnergyPulseTrace.tla`：能量脉冲 journal 的边界 trace
  （首次 commit、跨 tariff 的 buffered append、programmed append、一次
  program 报错的 append 与重试、掉电、恢复、第二次 commit、再次掉电）。
  `nd_pulse_store_commit` 在一次调用内完成
  base 写、journal 擦除和两个 header，所以 wrapper 用一个 `ApiCommit` 表达
  公开 API 边界；append/crash/attach 保持基模型的细粒度。比较 base blob 的
  generation/counts 和 journal replay 计数；把 buffered shadow 丢掉的 C mutant
  必须失败。
- `formal/tla/replay/DualCoreIpcTrace.tla`：双核邮箱的确定性边界 trace
  （init、release、ready、两次 send、两次 recv、gate 请求、idle、ack、gate）。
  TLC 导出 10 步 trace，`formal/tla/replay/replay.py` 逐步驱动
  `components/ipc/amp/dualcore.c`，比较 sent/received/ring 计数、idle、release、
  ready 和 gate 结果；把 head 前进量从 1 改成 2 的 C mutant 必须失败。
- `formal/tla/replay/BlockTransferTrace.tla`：block transfer 的确定性边界
  trace（完整传输、重复块、越序块、完成后的块、新 NORMAL GET 重新开始）。
  TLC 导出 14 步 trace，`replay.py` 逐步驱动
  `components/services/block_transfer/block_transfer.c`，比较 active、总块数、
  下一块、接受/拒绝和 last 标志；最后一块不关闭传输的 C mutant 必须失败。
- `formal/tla/replay/ProfileGetTrace.tla`：profile GET 两趟接缝的确定性边界
  trace（append 一条记录、count 一趟、count 完成后并发 append 一条记录、
  emit 一趟）。TLC 导出 8 步 trace，`replay.py` 逐步驱动真实
  `nd_profile_store.c` 和 `nd_ic_profile_generic.c` 的 cursor，比较 mode、
  cursor、count 和 emitted；emit 边界改用 live entries 的 C mutant 必须失败。

边界：CBMC 只证明 harness 声明的输入长度和展开深度；TLA+ 是协议模型，不是 C
实现，且 `EnergyPulse` 的 base cfg 用 Capacity=2（每方向 2 bit）的抽象 lane，
replay cfg 用 Capacity=8 对齐 C 的 byte lane，C 的 byte-end flush 不在模型内；
granularity ≤ 容量时两边的 flush 规则都是 pending ≥ granularity。脉冲模型
已建模设备报错后引擎继续运行的路径；只有端口状态码 ERROR 与 IO_ERROR 的映射
不在模型内，由 `tests/unit/test_pulse_store_faults.c` 覆盖。`ProfileGet` 的
`SnapshotSpec` 覆盖已实现的快照协议，旧两趟实现的反例保留在
`LegacyConcurrentSpec`（pass 之间没有快照，header 与已发行行数不等），不是
当前实现的缺口；append 与 reset 在 head 扇区对齐时的整扇区擦除已建模，但
擦除和记录写是原子一步，擦除进行中的并发读和擦除/写窗口内掉电不在证明范围。
`profile_slot.c` 的 payload 内容取固定模式，越界只由长度和 capacity 决定，
符号化 108 字节 payload 会让 CRC 公式不可解。`byte_store.c` 和
`sector_store.c` 的 CBMC proof 用 8 字节后端；sector harness 固定 2 个 4 字节
扇区，`nd_sector_store_init` 在运行期检查扇区大小非零且为 2 的幂、capacity
为整扇区倍数、扇区缓冲非空，非法几何会把设备半边清零并让端口调用返回 -1；
host 用例覆盖接受和四种拒绝。变异负例的覆盖边界：每条负例只注入一个故障，
要求 control 通过、mutant 以 `VERIFICATION FAILED` 失败；注入点必须仍能编译，
语法错误不算负例。Trace replay 的覆盖边界：PowerSleep 和 Snapshot 逐步比较
公开 API 之后的消费者可见状态；EnergyPulse 的 commit 是公开 API 的原子边界，
模型内部的 base/erase/header 子步骤不单独回放；BlockTransfer 逐步比较状态机
投影；ProfileGet 每步调用一次 cursor 接缝，count/emit 两趟之间的并发 append
由 trace 的 `counted` 状态插入，模型中的 append/reset 原子性不在回放范围。

### 已知盲区

- `formal/cbmc/profile_slot.c` 的 `mock_read` 只在越界时返回 -1，store 读错误
  路径未证明。
- `formal/tla/ProfileGet.tla` 只建模 GET，profile ring 的 SET/ACTION 方法 3/4
  未建模；ProfileGetTrace 只回放 LegacyConcurrentSpec 的一个边界场景，
  `targets/metering/idis_single/tests/unit/test_idis_profile_path.c` 继续覆盖
  其它 race 和读次数。
- `formal/tla/BlockTransfer.tla` 的 trace 只覆盖一个 association、一个对象；
  多 association 隔离和 DLMS 分块响应编码不在模型内。
- `test_mbase_search_counts` 在 `nd_storage_read` 边界计数，不穿过
  `GET_5_Frozen`/`GET_3_Event` 的 legacy 编码路径，那条路径没有干净接缝。

## 5. 当前边界

- 当前自动验证是 host GCC、Cortex-M0/Cortex-M33 与 RISC-V RV32 交叉编译、
  链接和静态检查；没有真机、HIL 或现场抓包。
  硬件在环的六项测量以 `status.json` 的 G5 与 `hil` 列表为准；测量结果补进
  对应产品的记录，不能从仿真推导。
- `host:analyzer` 只覆盖生产库；`host:strict` 覆盖单元测试，不含
  `firmware_sim`；整机仿真和 IDIS host runner 由 `host:sim-san` 用 ASan 和
  UBSan 覆盖。
- 穷举只证明声明的界内行为；界外的规格问题仍需要产品确认，例如厂商 double
  精度、IDIS EEPROM 实际容量。
