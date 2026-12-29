# Proved / Not Proved（seL4 风格诚实声明）

状态：2026-12-28，基于当前 `main`（`58348d5e`）与 `P10-M4-2a` 工作分支的仓库实测证据整理。
原则：只写能由仓库脚本复现的事实；已实现不等于已证明，host 孪生不等于硬件实测。
本清单随每个里程碑更新，任何“已验证/已量产就绪”的宣称必须同时列出未证明项。

## 1. 已证明 / 已门禁（Proved & Enforced）

| 项目 | 当前实测证据 | 复现入口 |
| --- | --- | --- |
| 掉电能量账（M0-4） | 掉电预算静态门禁与能量账断言落地；`PowerOff_Save_data` 页写下界纳入门禁 | `tools/checks/check_brownout_budget.py` |
| CBMC 源码级有界证明 | `formal/cbmc/*.c` **21** 个 harness；新增 `rt_sched.c`、`sample_block.c`、`drive_foc.c` 与第 21 个 `ota_slots.c`（符号 nondet 抗回滚与自动回滚证明），覆盖调度/事件/看门狗、采样块环边界与丢弃计数、32-bit 周期回绕、BLDC FOC 保护及 OTA A/B 状态机；`tools/check_formal.sh` 共 **22** 个 CBMC 验证项 | `tools/check_formal.sh --strict` |
| CBMC 变异负例 | `formal/cbmc/negative/cases.txt` **19** 条可执行负例，control 必过、mutant 必失败 | `tools/check_formal_negatives.sh --strict` |
| TLA+ 模型与真实 C Trace 回放 | `formal/tla/*.tla` **6** 个模型；`formal/tla/replay/*Trace.tla` **6** 个 trace replay | `tools/check_formal.sh --strict`、`tools/checks/check_tla_replay.sh` |
| libFuzzer 模糊测试 | `tests/fuzz/fuzz_*` 目标（含 `fuzz_bspatch.cpp`），ASan+UBSan，每目标 seed corpus + 10,000 runs | `tools/checks/check_fuzz.sh --strict --runs 10000` |
| 单元测试资产 | `tests/unit/test_*.c` **146** 个（含新增 `test_target_bldc_pump.c`，覆盖 MCXN947 BLDC 泵 25 kHz 调度/DMA 采样块环/双向过流 trip_zero 锁存/Modbus 安全复位/诊断 dump）；全仓 `test_*.c` **204** 个 | `ctest`、`tools/ci_matrix.py`（`host:test`、`host:strict`、`host:sim-san`） |
| 国网验收矩阵子集 | 矩阵 **169** 行，其中 **143** 个 `@case` 已覆盖（A=139），`X=30` 为已登记缺口 | `tools/checks/check_acceptance_matrix.py`、`tools/checks/check_risk_register.py` |
| IDIS 验收 | 17/17 验收用例；`nd_idis_dlms_*` 只在 host 孪生/单测链路验证（见未证明栏） | `targets/metering/idis_single/tests/acceptance/`、`tools/checks/check_idis_audit.py` |
| 多架构与多 RTOS 构建 | 7 个产品 target，覆盖 ARM Cortex-M0、Cortex-M33、RISC-V RV32；裸机 + 5 种 RTOS 薄入口实构建 | `tools/checks/check_multi_soc_matrix.py`、`check-arm.sh`、`check:elf-budgets` |
| ROM/RAM/栈预算门禁 | 19 镜像 ELF 链接期预算与最坏调用图栈；IDIS 四镜像 `< 100 KiB`，国网 link-check `140,611 B` | `tools/check_elf_budgets.py`、`tools/checks/check_idis_firmware.py` |
| 四平面与静态约束 | 单向依赖、0 动态分配、共享层 0 可变全局、公开结构封装、调用深度、端口台账、上下文图、客户 overlay 边界、验证资产两档分层均已门禁 | `tools/checks/check_layers.py`、`check_units.py`、`check_modules.py`、`check_mutable_globals.py`、`check_public_structs.py`、`check_call_depth.py`、`check_port_registry.py`、`check_context_map.py`、`check_customer_overlay.py`、`check_verification_tiers.py` |
| M1 工具链五件套 | 受影响 CI 图闭包与分级、目录发现与新 target/board/driver 脚手架、配置求解器与 `product.toml` v2、目录文档与最小示例、治理门禁（客户 ifdef/例外/板级静态资源/分支策略/端口/上下文/overlay/验证分层） | `tools/checks/check_affected_ci.py`、`check_scaffold_kpi.py`、`check_product_toml_schema.py`、`gen_catalog.py --check`、`check_minimal_example.py`、`check_ci_registry.py`、`check_doc_evidence.py`、`nd release tag --ci` |
| M2-1 异步存储队列 | `components/storage/queue/nd_store_queue.{h,c}` 静态异步提交队列，S0–S4/满策略/合并/预擦池，5/3/200 ms 时序模型，CBMC 与单测门禁 | `tools/checks/check_store_queue.py`、`formal/cbmc/store_queue.c`、`tests/unit/test_store_queue.c` |
| M2-2 实时调度 / 事件可见性 / 阻塞门禁 | `nd_rt_task_desc_t` 纯索引描述符 0 函数指针；`nd_rt_sched` 准入双账/动态老化/衰减实测/overrun+slip/70% 线；`nd_rt_events` 事件五分类 + generation；`nd_rt_diag_dump` 全量队列/handler dump；`nd_progress_wdog_t` 进度证据看门狗；`check_rt_blocking.py` 24 行卡顿点自查表与冷路径白名单 | `tools/checks/check_rt_blocking.py`、`components/core/rt_sched/nd_rt_sched.c`、`components/core/rt_events/nd_rt_events.c`、`tests/unit/test_rt_sched_events.c`、`formal/cbmc/rt_sched.c` |
| M2-3 采样块 / DWT 周期 / 临界区审计 | `nd_cycle_counter.h` 按 ISA 选择 ARM DWT `CYCCNT`/RISC-V `mcycle`，host/M0 显式 `ND_CYCLE_COUNTER_HW_SUPPORTED=0` 且 `hw_backed` 诚实镜像；`nd_rt_timing` 32-bit 周期回绕安全减法、临界区 enter/exit/超预算/未配对统计；`nd_sample_block` 20 B 固定小端 POD、无锁 SPSC 块环、DROP_NEW/DROP_OLD 显式 `dropped` + `deadline_miss_count`、`nd_sample_block_port_t` 2 方法并登记端口台账；`check_sample_block.py` 与 `check_wcet_evidence.py` 门禁落地 | `components/core/rt_timing/nd_cycle_counter.h`、`components/core/rt_timing/nd_rt_timing.c`、`components/core/sample_block/nd_sample_block.c`、`tools/checks/check_sample_block.py`、`tools/checks/check_wcet_evidence.py`、`tests/unit/test_sample_block_dwt.c`、`formal/cbmc/sample_block.c` |
| 存量字节兼容 | 172 B EEPROM 能量 golden 逐字节锁定 | `tools/checks/check_legacy_compat.py` |
| M4-2a 通用板外驱动扩面（11/11） | 自动发现 `modules/nd-drivers-common/module.cmake` 新增 4 个 platform 驱动：`io_pca9555`（16-bit I2C GPIO 扩展）、`comm_can_transceiver`（模式/帧发/故障锁存与显式清除）、`display_ssd1306`（按页 <=16B 分片异步刷新）、`metering_ads1115`（单次转换 + 每步 1 次状态轮询 + 有界 max_polls 超时）；全部静态不透明存储、单 enum 状态机、单笔在途 BUSY、每步 <=1 总线事务，4 份假总线单测与 11/11 驱动名录生成通过 | `modules/nd-drivers-common/module.cmake`、`infra/drivers/io/pca9555/pca9555.c`、`infra/drivers/comm/can_transceiver/can_transceiver.c`、`infra/drivers/display/ssd1306/ssd1306.c`、`infra/drivers/metering/ads1115/ads1115.c`、`tests/unit/test_pca9555.c`、`tests/unit/test_can_transceiver.c`、`tests/unit/test_ssd1306.c`、`tests/unit/test_ads1115.c`、`docs/catalog/drivers.md` |
| M4-1 产品线升格（BLDC 泵/FOC） | `targets/drive/bldc_pump/` 以 MCXN947 Cortex-M33 裸机真实交叉编译为第 7 个产品、第 19 个 ELF 预算镜像（ROM 6,356 B，静态 RAM 2,080 B，最坏栈 512 B，3 个间接调用）；真实 `board_resources.h`/`bldc_board.c`、`app_core.c` 串联 M2 全原语与 FOC/Modbus/硬件 trip_zero 急停，`[realtime]`、`direct_bypass` 登记、L2 safety 全部实接门禁 | `targets/drive/bldc_pump/product.toml`、`targets/drive/bldc_pump/build/CMakeLists.txt`、`targets/drive/bldc_pump/app/app_core.c`、`tests/unit/test_target_bldc_pump.c`、`tools/elf_budgets.toml` |
| M4-1a 新行业示范（BLDC 泵/FOC） | 0 中心白名单新增 `modules/nd-domain-drive/module.cmake` 自动发现 3 单元；`domains/drive/bldc_foc` Q15 定点硬保护（过流/过温/失步单步归零并锁存，安全样本显式清除后才恢复）；第 7 个板外驱动 `pwm_adc_sync` 通过驱动契约/热路径门禁与 host 假总线单测；10 B `static const` Modbus 寄存器表 0 间接调用；`examples/bldc_pump_demo/` 串联 `nd_rt_sched`/`nd_rt_events`/`nd_rt_timing`/`nd_sample_block`/FOC/驱动/Modbus，真实 `board_resources.h` 通过静态冲突检查，宿主孪生测试 + CBMC 证明落地 | `modules/nd-domain-drive/module.cmake`、`domains/drive/bldc_foc.c`、`infra/drivers/drive/pwm_adc_sync/pwm_adc_sync.c`、`components/profiles/drive_pump/nd_drive_modbus_table.c`、`examples/bldc_pump_demo/app/app_core.c`、`tests/unit/test_pwm_adc_sync.c`、`tests/unit/test_bldc_pump_demo.c`、`formal/cbmc/drive_foc.c`、`tools/checks/check_driver_contracts.py`、`tools/checks/check_board_static_resources.py` |
| M3-2b 崩溃转储 / OTA 双槽 / C51+C66+C71 门禁 | `core.crash_dump` 64 B 小端 POD + IEEE CRC32 编码/解码与任一字节篡改拒绝；`storage.ota_slots` MCUboot 风格 A/B 状态机（单调抗回滚、禁覆盖 active、未确认 `max_boot_attempts` 耗尽自动 `REVERTED`、确认提升计数器、64 B 持久化 + CRC32 fail-closed）；`check_sync_wrapper.py` 校验唯一 step 状态机与有界同步壳；`docs/direct-bypass-registry.md` 与 `check_wcet_evidence.py` 双向 1:1 校验直连例外；`check_soup_license.py` 仅扫追踪文件，GPL/AGPL/LGPL fail-closed，SBOM/第三方目录逐项登记并诚实统计 `UNVERIFIED-LICENSE` | `components/core/crash_dump/nd_crash_dump.c`、`components/storage/ota_slots/nd_ota_slots.c`、`formal/cbmc/ota_slots.c`、`tools/checks/check_sync_wrapper.py`、`docs/direct-bypass-registry.md`、`tools/checks/check_wcet_evidence.py`、`tools/checks/check_soup_license.py` |
| 安全分级 / SBOM / 覆盖率 / 证据包（M3-2） | `[safety]` tier/market/WELMEC 校验、CycloneDX 1.5 SBOM/SOUP 清单（含许可未核实标注）、`gcc --coverage`+`gcov` 按目录覆盖率门禁、WELMEC L 单位校验、证据包生成与自校验、静态分析工作流 | `tools/checks/check_safety_tier.py`、`tools/generators/gen_sbom.py --check`、`tools/checks/check_coverage.py`、`tools/checks/check_welmec_ln.py`、`tools/generators/gen_evidence_pack.py --check`、`.github/workflows/static-analysis.yml` |
| CI 内存限流与治理一致性 | 低内存容器按可用内存自动单路/限并发；文档证据、CI 注册表、分支策略、发布 tag 工具自检 | `tools/checks/check_ci_registry.py`、`tools/checks/check_branch_policy.py`、`tools/check_doc_evidence.py`、`tools/nd.py release tag --ci` |

## 2. 未证明 / 未覆盖（Not Proved / Open）

| 项目 | 当前事实 | 影响与后续 |
| --- | --- | --- |
| IDIS 生产 DLMS 装配 | `targets/metering/idis_single/app/` 对 `nd_idis_dlms` **0 命中**；`nd_idis_dlms_*` 尚未接入生产收发主路径，仅在 host 孪生/单测中验证 | 生产路径不得宣称标准 DLMS Suite 0 已闭环；需后续接入 `wiring_comm` 并做一致性/篡改/重放验证 |
| 国网掉电窗口与保持电容 | 静态/仿真能量账门禁已落地，`PowerOff_Save_data` 完整同步保存窗口与 `BOARD_HOLDUP_MS=20 ms` 的真实保持电容仍未 HIL 实测闭环 | 掉电一致性与硬件保持电容未证明；需 HIL 实测 |
| 国网功能矩阵缺口 | 169 行中 `X=30`（P0/P1 缺口均登记于 `docs/risk-register.md`）；含月结/阶梯结算未实现、698 CONNECT 连接状态未实现、升级流程为桩等 | 不得宣称全业务量产覆盖；按风险登记逐项关闭或由产品批准接受 |
| DWT / 硬件实测 WCET（G5 HIL-PENDING） | 软件测量桩已落地：M33/M7 DWT `CYCCNT`、RV32 `mcycle`，host/M0 返回虚拟值或 0 且 `hw_backed=0`；host/CBMC 仅证明算法、回绕与预算统计，G5 真芯片 DWT 周期与关中断临界区实测仍 `pending_hil`，6 个存量 `targets/*/*/product.toml` 未声明 `[realtime]`；新增 `targets/drive/bldc_pump` 已声明 `[realtime]` 目标预算，真实 G5 DWT 周期仍待实测（`examples/bldc_pump_demo` 仅作宿主孪生示例） | 不得把 host 注入的虚拟周期或 CBMC 结论当作真实硅片 WCET；需 G5 台架实测并接入产品 `[realtime]` 正整数预算后闭环 |
| BLDC 泵真机 PWM/ADC 与功率级 HIL（HIL-PENDING） | `examples/bldc_pump_demo` 为宿主孪生与假总线；真实 25 kHz PWM 死区/ADC 同步采样/过流比较器链路与功率级台架实测尚未接入 | 不得把宿主孪生或 CBMC 保护证明当作真机功率级验证；需 G5 HIL 闭环 |
| G5 HIL 台架 | `status.json` G5 共 **6** 项全部 `pending_hil`（掉电保持、睡眠 µA、LSE/CSS、ESAM 时序、STM32U5/MCXN947 外设、计量台架校准） | 未接台架，不得宣称量产就绪或物理指标达标 |
| 全产品主环异步迁移与调度接入 | M2-1 存储队列只在共享组件/单测/host 试点，M2-2 调度/事件/阻塞核心为共享 C11 资产；各产品组合根尚未整体改为异步存储队列 + A 档预算准入主循环 | 全产品主环无阻塞与实时预算尚未逐产品证明；后续按产品组合根接入并补验收 |
| V8500 17 个同名 `board.c` 副本 | 存量 17 个副本 + `nxp/mcxn947` 1 个已由重复源基线锁定，禁止新增；存量上收未完成 | 重复漂移风险仍存在，需后续上收 |
| 第三方密码/TLS 隔离与许可闭环 | 标准密码库隔离区尚未引入（C70）；SBOM/SOUP 中 CMSIS/厂商文件存在 `UNVERIFIED-LICENSE` 标注，EU CRA 全量合规未证明 | 密码/TLS 复杂栈选型与逐仓许可核实待 M3 后续闭合 |
| 三档产品交付全流程计时 | 脚手架、受影响 CI、配置解释等 M1 工具已落地，但“3 天二开”尚无跨完整新成品（含硬件/验收）自动计时证据 | 3 天交付仍为口径承诺，需真实新成品试点记录 |
