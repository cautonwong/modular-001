# 产品线平台扩展指南

本文面向产品线和平台组，给出六条扩展轴的操作步骤与门禁清单。目录归属与依赖规则见 [ARCHITECTURE.md](../../ARCHITECTURE.md)，端口规范见 [port-binding.md](port-binding.md)，器件驱动规范见 [device-driver.md](device-driver.md)，验证分层见 [verification.md](verification.md)，验收写法见 [tests/acceptance/README.md](../../tests/acceptance/README.md)。

所有扩展遵守五条共同规则。

- 显式选择：新代码只进入 `product.toml` 声明的依赖闭包。
- 禁止孪生目录：不同运行模式与硬件变体留在同一个 target 目录内。
- 禁止共享层产品宏：不在 `domains/` 或 `components/` 中写产品 `#ifdef`。
- 不建共享板级层：不建 `infra/boards/`，每产品独立持有 `targets/<line>/<product>/board/`。
- 兼容既有产品：已有产品的持久化字节与协议行为作为回归基线。

## 0. 先在 `product.toml` 选择组合

每个产品在 `targets/<line>/<product>/product.toml` 中声明平台、组件闭包与预算。当前三个产品线目录分别是 `targets/metering/`、`targets/energy_control/` 与 `targets/edge_ai/`。

```toml
name = "meter_electricity_single_phase_idis"
version = "0.1.0"
line = "metering"
target = "idis_single"

[platform]
soc = "v85xxp/v8500"
runtimes = ["baremetal", "freertos"]
transports = ["poll", "irq"]
phases = 1

[selection]
domains = ["domain.common", "domain.metering"]
profiles = ["profiles.idis_pack3"]
components = ["core.types", "protocol.dlms", "soc.v85xxp_v8500", "driver.metering_rn8209"]

[budgets.idis_single_baremetal_poll]
rom_bytes = 88672
ram_bytes = 65536
stack_bytes = 13107
wcet_us = 2000
```

产品目录只保留组合根与板级装配。

```text
targets/<line>/<product>/
  app/          入口、对象创建、端口绑定、entry_<runtime>.c
  board/        产品 board 包，引脚、器件实例、初始化
  config/       产品参数默认值
  build/        CMake/IAR/链接脚本
  tests/        产品单元测试与验收测试
```

`runtimes` 与 `transports` 是构建开关，由单个 target 目录生成多个固件镜像。

## 1. 新增 SoC

适用场景：引入一颗新的 MCU 或双核芯片。

1. 创建目录 `infra/soc/<vendor>/<soc>/`（参考 `infra/soc/v85xxp/v8500`），将厂商头文件放在 `vendor/` 子目录。
2. 原样保留厂商 HAL、启动文件、链接脚本与 CMSIS 依赖，不修改上游文件。
3. 在 `modules/nd-hal-<vendor>/module.cmake` 中声明 `platform` 层 unit，逐文件列出源文件。不参与编译的厂商源文件登记在 `tools/module_excludes.txt`。

```cmake
hfp_module_unit(soc.<vendor>_<soc> platform)
hfp_module_source(soc.<vendor>_<soc> infra/soc/<vendor>/<soc>/<startup>.c)
hfp_module_source(soc.<vendor>_<soc> infra/soc/<vendor>/<soc>/<header>.h)
```

4. 实现最小启动路径：时钟、看门狗、系统节拍与 UART 控制台。
5. 在 `product.toml` 的 `[platform]` 写入 `soc = "<vendor>/<soc>"`，并在 `[selection] components` 中选中 `soc.<vendor>_<soc>`。
6. 在 `targets/<line>/<product>/app/` 与 `board/` 中完成时钟、存储、计量等端口接线。
7. 添加主机编译冒烟测试，无硬件外设部分用假端口替代。
8. 若引入 RISC-V SoC（参考 `targets/edge_ai/rnc406_ref` 与 `targets/energy_control/rn8615_dualcore`），按以下约束配置工具链与内核环境变量。
   - 在 `build/toolchain` marker 文件中填写 `riscv64-unknown-elf.cmake`（只写 `cmake/toolchains/` 下的文件名），并通过 `RISCV_TOOLCHAIN_DIR` 指向工具链目录。
   - SoC 包通过 `startup.S` 提供 `_start` 与 direct-mode trap entry；芯片相关的 ThreadX 底层胶水（`mtvec`、`mtime`、trap 包装与 RV32 `tx_thread_context_restore.S` 覆盖）放在产品 target 的 `core0/`，不整体复制上游 `ports/risc-v64/gnu`。
   - 外部 RTOS 内核通过环境变量指定：`FREERTOS_KERNEL_DIR`（11.3.3）、`THREADX_KERNEL_DIR`（6.4.3）、`RTTHREAD_KERNEL_DIR`（5.1.0）、`UCOS3_KERNEL_DIR` 与 `ZEPHYR_KERNEL_DIR`（4.3.0 workspace，含 `.west/config`，并配 `ZEPHYR_TOOLCHAIN_VARIANT=cross-compile` 与 `CROSS_COMPILE`）。
   - `product.toml` 的 `runtimes` 允许取值：`baremetal`、`freertos`、`threadx`、`zephyr`、`ucos3`、`rtthread`。

禁止把 SoC 头文件暴露给 `domains/` 或 `components/`，禁止在 `infra/soc/` 中写产品业务。

## 2. 新增或修改 board

适用场景：同一 SoC 换用新 PCB，引脚、器件或电源时序发生变化。

默认一块 board 对应一个产品，放在 `targets/<line>/<product>/board/`。

1. 在 `targets/<line>/<product>/board/` 中放入板级文件，只完成三件事：配置引脚、实例化 `infra/drivers/` 器件、按顺序初始化。
2. 不把 board 登记为 `product.toml` 组件；board 随 target 构建，并将运行期状态放入组合根持有的 `board_state`，不新增文件级可变全局。
3. 多产品共用同一块硬件时，采用受控复制到各自的 `targets/<line>/<product>/board/`，不建 `infra/boards/`，也不抽共享驱动框架。计量双 target 的板级契约由 `tools/checks/check_board_contract_drift.py`（`check:board-contract-drift`）自动校验。
4. 同一产品存在多个硬件版本时，保留单一 target 与 `app/`，把 PCB 差异放到 `board/<variant>/` 并由 CMake 选择，不复制孪生 target。

检查：board 不得包含其他 `targets/` 的头文件，不得出现费率、对象模型或事件业务规则。

## 3. 新增或切换 RTOS

适用场景：从裸机扩展到 FreeRTOS、ThreadX、RT-Thread、uC/OS-III 或 Zephyr。

仓库已删除 `nidavellir`，不做通用 RTOS 抽象层，不定义 `nd_os_port_t`。

1. 外部内核放在 `infra/third_party/<rtos>/`（不提交到 git）或通过对应 `*_KERNEL_DIR` 环境变量注入。
2. 保留单一 target 目录与 `app/`，在 `product.toml` 的 `[platform] runtimes` 中同时列出多个运行时。
3. 在 `app/` 中放置 `entry_<rtos>.c` 与内核配置文件（如 `FreeRTOSConfig.h`），`app_core.c` 保持零 OS 头文件。
4. `infra/rtos/` 只保留 README 与必要的 `overrides/`，不放公共适配层。
5. target CMake 直接链接外部内核源码，不把内核文件复制进 `targets/`。
6. target 入口直接调用内核静态创建 API（例如 `xTaskCreateStatic` 与 `xSemaphoreCreateBinaryStatic`），避免动态内核堆分配；共享层严禁出现任何 OS 头文件或符号。

门禁 `tools/checks/check_rtos_targets.py`（`check:rtos`）、`tools/checks/check_rtos_model.py`（`check:rtos-model`）与 `tools/checks/check_platform_boundary.py`（`check:platform`）强制执行这些约束。

## 4. 新增器件驱动

适用场景：新增计量芯片、EEPROM、NOR Flash、ESAM、显示、IO、通信或 NPU 驱动。

1. 创建目录 `infra/drivers/<class>/<chip>/`，`<class>` 取 `metering`、`storage`、`security`、`npu`、`display`、`io` 或 `comm`。
2. 驱动通过注入的总线函数指针通信，不读取 board 全局变量。
3. 在所属模块的 `module.cmake` 中声明 `driver.<class>_<chip>`（`platform` 层），逐文件列出 `hfp_module_source`。
4. 在 `board/` 中实例化驱动并传入引脚与总线回调，状态块放入 `board_state`。
5. 在 `tests/unit/test_<chip>.c` 中用假总线覆盖正常与异常路径。

细节见 [device-driver.md](device-driver.md)，门禁为 `check:drivers`。

## 5. 引入第三方库

适用场景：lwIP、mbedTLS、FreeRTOS、CMSIS 等上游代码。

1. 将上游代码原样放入 `infra/third_party/<vendor>/<library>/`，保留目录结构与 LICENSE。
2. 不修改上游源码；需要配置时通过编译宏或外层适配器处理。
3. 在 `infra/<domain>/<vendor>_adapter/` 中把上游 API 翻译为消费者端口。
4. 只允许 `infra/` 适配层与 `targets/` 包含 `infra/third_party/` 头文件。
5. 在适配层 unit 的 `hfp_module_uses` 中登记依赖，公开头文件只暴露值对象与不透明句柄。

## 6. 新增或演进 Domain

新增 Domain 的步骤如下。

1. 在 `domains/<context>/<name>/` 中建立静态不透明公开头、纯 C11 实现与主机单测。
2. 在 `modules/nd-core/module.cmake`（或对应模块）声明 `hfp_module_unit(domain.<context>.<name> domain)` 并逐文件列出源文件。
3. 用显式状态枚举加纯状态转移函数或 `const` 描述符表表达逻辑，外部依赖通过消费者端口注入。
4. 在产品 `product.toml` 的 `[selection] domains` 中选中并接入产品闭包；`check:product-callers` 会拒绝无调用者的组件。

修改已有 Domain 按三档规则执行。

| 变更档位 | 方式 | 规则 | 强制验证 |
| --- | --- | --- | --- |
| Tier 1 修 bug 或内部优化 | 原地修改 | 公开头、存储字节数、线格式与 NVM 布局、不变量全部不变 | 覆盖全部使用该 domain 的单测、验收、CBMC/TLA replay、ELF 预算与 golden NVM |
| Tier 2 增量扩展 | 原地追加 | 只追加纯函数、零默认值可选字段、枚举尾项或表行；不改旧签名、不缩小 `*_STORAGE_BYTES` | 既有调用方原样编译，`check:public-structs` 与验收零回归 |
| Tier 3 破坏性或 NVM 变更 | 扩展后收缩 | 先增新 API 并一次迁完全仓调用方，再删旧 API；产品分歧抽成调用方 `const` 策略；NVM 变更升版本号并保留读迁移 | `check:legacy-compat`、`check:product-callers`、形式化门禁与 golden 语料 |

## 7. 新增 Protocol

1. 在 `components/protocol/<proto>/` 内以原生 C11 `static const` 紧凑结构体数组或 X-宏维护协议表，用 `_Static_assert` 与 C 单元测试锁死升序、唯一性、格式与边界。
2. 在 `components/protocol/<proto>/` 中实现协议状态机，在 `modules/nd-proto-<proto>/module.cmake` 中声明 `hfp_module_unit(protocol.<proto> protocol)`。复用 `nd_wire_r_t` / `nd_wire_w_t` 游标与 `const` 功能码表，产品数据经消费者端口访问。
3. 添加 `tests/fuzz/fuzz_<proto>.c` 与 ASan/UBSan 单测；`tools/checks/check_fuzz.sh --strict` 跑满语料。
4. 在目标产品 `product.toml` 的 `[selection] components` 中选中，并在 `app/wiring_comm.c` 绑定端口。

检查：未选中新协议的产品不得编译或链接该协议；禁止弱类型通用查找接口（如 `nd_get` / `nd_set` / `nd_action`）。

## 8. 新增产品或 Target

1. 创建 `targets/<line>/<product>/product.toml`，声明 `[platform]`、`[selection]` 与 `[budgets.*]`。
2. 在 `targets/<line>/<product>/` 下按需建立 `app/`、`board/`、`config/`、`build/`、`tests/`；保持 `app_core.c` 零 OS 头文件。
3. 在 `app/` 中创建静态聚合对象、注入端口并启动节拍或调度器。
4. 添加 `tests/acceptance/` 覆盖启动、端口接线与完整业务链；缺少验收入口时 `tools/ci_matrix.py` 直接失败。
5. 将构建描述符（`app/CMakeLists.txt`、`build/CMakeLists.txt` 或 IAR `.ewp`）与预算项接入 `tools/elf_budgets.toml` 和 `tools/ci_matrix.py`，确认 `product.toml` 中所有 unit 均可解析。

## 9. 定制已有产品

按变更性质选择唯一落点。

| 变更类型 | 落点 |
| --- | --- |
| 引脚、器件、电源时序 | `targets/<line>/<product>/board/` |
| 计量/存储/安全芯片型号 | `infra/drivers/<class>/<chip>/` |
| IDIS 订单对象/Profile/参数表定制 | `components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h` 与 `components/profiles/idis_pack3/cosem/generated/*.inc` 原生 C11 常量表（order overlay 用纯 C 表头 `-I` 覆盖，示例见 `tests/fixtures/idis_order_overlay/`，设计背景见 [ADR-0010](../adr/0010-idis-profile-data-driven.md)） |
| 通用业务规则（费率、计量、事件、冻结） | `domains/` 或 `components/services/` |
| 协议编解码与会话规则 | `components/protocol/<protocol>/` |
| 产品参数默认值 | `targets/<line>/<product>/config/` |
| 国网存量冻结目录内必要修复 | 先查 [domain-target-boundary.md](../design/domain-target-boundary.md) 的单调上限基线；禁止新增遗留文件，总逻辑行只降不升，减重后用 `check_domain_target_drift.py --ratchet-down` 收紧 |

不要为了单个产品修改 `infra/soc/` 的厂商文件，不要在 `domains/` 中加产品 `#ifdef`。

## 10. 提交前检查清单

- `check:layers`、`check:platform`、`check:modules`、`check:units`、`check:products`、`check:product-callers`、`check:product-link` 全部通过。
- `check:rtos` 与 `check:rtos-model` 通过，`entry_<rtos>.c` 齐全且未复制内核。
- `check:drivers` 通过；新目录在 `module.cmake` 中声明了正确 `layer` 且源文件列全。
- `check:mutable-globals`、`check:domain-target-drift`、`check:board-contract-drift` 通过，无新增未登记可变全局。
- `domains/` 与 `components/` 不含平台头或 `targets/` 头文件；`infra/third_party/` 只被 `infra/` 适配层与 `targets/` 包含。
- 新驱动配假总线单测，新 Domain 配 `check:public-structs` 与单测，新 Protocol 配 C11 常量表不变量单测、libFuzzer 与 ASan/UBSan 单测。

## 11. 裸机与 RTOS 选型

先评估业务并发需求，再决定是否引入内核。

| 场景 | 建议 |
| --- | --- |
| 全部业务可在秒级 tick 内顺序完成，驱动为轮询或短事务 | 裸机 |
| 需要后台持久化、阻塞式通信栈或明确抢占优先级 | RTOS |
| RAM 余量小于 8 KiB 或 ROM 余量小于 2 KiB | 先保持裸机并做预算评估 |

`targets/metering/idis_single` 同时构建裸机与 FreeRTOS 四条镜像，共用零 OS 的 `app_core.c`，不共用任务入口。共享层严禁出现 `FreeRTOS.h`、`xTaskCreate`、`k_thread` 或 `nd_os_port_t`。

## 12. RTOS 编程约定

推荐采用“单业务任务 + 单持久化/慢速工作任务”模型，按职责拆任务，不按外设拆任务。具体设计见 [freertos-thread-model.md](../design/freertos-thread-model.md)。

1. 业务 task 周期运行，秒变化时推进一次业务 tick（参考 `targets/metering/idis_single/app/entry_freertos.c` 的 `app_task`）。
2. 慢速写盘与异步保存放入 worker task，通过有界队列传递请求并合并重复写入。
3. 任务间只通过队列或静态二值信号量同步，禁止全局忙等。
4. 领域对象只允许单一任务修改；IDIS 当前让持久化 worker 优先级高于 `app_task`，而 `app_task` 是唯一对象修改者。
5. ISR 只调用 `FromISR` API 投递事件或通知，禁止在 ISR 中执行业务逻辑、阻塞等待或写 EEPROM。
6. 掉电保存设置有限超时，超时值严格受 PMU 保持时间约束（见 [timing-budget.md](../design/timing-budget.md)）。
7. 长耗时存储操作前后必须喂狗。
8. 栈大小按 `tools/check_elf_budgets.py` 的 `.ci` 最坏路径加 64 B 上下文帧校核，并保留 `vApplicationStackOverflowHook`。
9. 避免多个任务共用同一优先级导致时间片不可预测。

## 13. Target 组合根接线顺序

组合根按固定顺序装配，便于排错和跨产品对照。

1. 启动 SoC 时钟、看门狗与系统节拍。
2. 初始化 board（GPIO、I2C/SPI/UART、继电器与显示引脚）。
3. 初始化存储与 Flash 端口。
4. 创建静态对象模型与根状态。
5. 注入时钟、存储、计量、继电器、显示与通信端口并逐项判空。
6. 加载持久化状态与恢复检查（含掉电增量与 legacy probe）。
7. 应用产品默认参数。
8. 启动裸机主循环或 RTOS 调度器。

## 14. 演进已有 unit 的兼容规则

产品清单按 unit 名称声明依赖，修改 unit 名称属于破坏性变更。

1. **改名**：必须同步更新全部 `targets/*/*/product.toml`、所属模块 `module.cmake` 与所有 `hfp_module_uses`，再跑 `check:modules`、`check:units` 与 `check:products`。
2. **公开头**：只追加函数与尾部字段，不改旧签名，不重排已有结构体字段。
3. **持久化布局**：偏移与字节格式冻结，由 `tools/checks/check-persistence.sh`、`tools/legacy_probe.c` 与 golden 测试锁定；任何布局变更必须升版本号并保留迁移路径。
4. **端口**：优先在端口尾部追加可选函数指针并判 NULL，或拆新端口。
5. **枚举与 OBIS**：只追加不重编号；IDIS OBIS 由 `components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h` 单一 X-宏源统一管理。
6. **旧 API 退场**：先迁完全部调用方，再删除旧接口，不留长期转发壳。
7. **前向兼容**：新字段放尾部，读侧忽略未知尾部字节并接受零默认值。
8. **联合回归**：同时通过 `check-persistence.sh`、`check_idis_audit.py`、`check:products` 与全部产品验收。

## 15. CI 与门禁总览

仓库统一验证入口只有一个。

```sh
FREERTOS_KERNEL_DIR=<freertos-11.3.3> \
RTTHREAD_KERNEL_DIR=<rt-thread-5.1.0> \
./ci.sh
```

`ci.sh` 调用 `tools/ci_matrix.py`，自动发现并运行全部主机测试、交叉编译与静态门禁。主机测试分四层：`host:test`（常规单测）、`host:strict`（严格告警 + ASan/UBSan）、`host:analyzer`（GCC `-fanalyzer` 路径分析）、`host:sim-san`（整机仿真、国网验收矩阵与 IDIS 17 用例验收）。

如需在干净检出树中复现 CI（排除未跟踪文件干扰），运行以下命令。

```sh
FREERTOS_KERNEL_DIR=<freertos-11.3.3> \
RTTHREAD_KERNEL_DIR=<rt-thread-5.1.0> \
python3 tools/clean_clone_check.py
```

关键共享门禁按职责分组如下。

- **模块与分层**：`check:modules`、`check:units`、`check:layers`、`check:build-visibility`、`check:platform`、`check:drivers`、`check:products`、`check:product-callers`、`check:product-link`、`check:module-contracts`。
- **边界与漂移**：`check:domain`、`check:domain-definitions`、`check:domain-target-drift`（D2 冻结目录与 profile 守卫）、`check:board-contract-drift`（D5 板级受控复制 7 维契约）、`check:mutable-globals`、`check:public-structs`、`check:target-kernel`、`check:rtos`、`check:rtos-model`、`check:isr-para`。
- **原生常量表与生成物**：`test_idis_order_overlay`、`test_sg698_order_overlay`（纯 C 第二订单覆盖编译验证）、`check:sg645-record`、`check:meter-record`、`check:param-tables`、`check:protocol-size`。
- **预算与证据**：`check:elf-budgets`（全部 18 个 ARM + RV32 镜像，含 IDIS 100 KiB ROM 硬上限、80% RAM+stack 上限与 `unresolved_indirect_calls`）、`check:status-report`、`check:status-report-budgets`、`check:rom-budget-docs`、`check:doc-evidence`、`check:evidence-stale`、`check:ci-registry`。
- **产品与代码质量**：`check:ids`、`check:id-docs`、`check:audit`、`check:acceptance-matrix`、`check:legacy-compat`、`check:port-bindings-sim`、`check:conversion`、`check:dead-code`、`check:unused-result`、`check:shell-pipes`、`check:risk-register`。

当前 6 个固件 target 由 `ci_matrix.py` 自动覆盖：`targets/metering/stategrid_single`、`targets/metering/idis_single`（单 CMake 目录出裸机/FreeRTOS × poll/irq 4 镜像，受 `check_idis_firmware.py` 与 100 KiB 断言约束）、`targets/energy_control/bms_pcs_dualcore`、`targets/energy_control/rn8615_dualcore`、`targets/edge_ai/arc_diag_node` 与 `targets/edge_ai/rnc406_ref`。无构建描述符的目录会被显式报告跳过，不会静默通过。
