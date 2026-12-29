# modular-001 SDK

`modular-001` 是面向智能电表、能源控制与边缘 AI 的 C11 多 SoC、多 RTOS 组件化固件 SDK。SDK 的核心不是通用 RTOS 抽象，而是四平面静态装配：纯领域规则 `domains/`、可复用组件 `components/`、平台能力 `infra/` 与单板组合根 `targets/<line>/<product>/`。可复用聚合通过定长静态不透明存储暴露句柄，零运行时堆分配，消费者定义端口，组合根在启动时完成全部接线。

本目录把 SDK 的读法、编程契约、模块清单、样板工程说明与验证证据放在一起。

## 5 分钟起步

先构建 host 测试目标并跑通 IDIS 的 17 条验收，再校验文档生成物：

```sh
cmake -S tests -B build/ci-host -G Ninja
cmake --build build/ci-host --target idis_host_runner firmware_sim
python3 tests/acceptance/run.py \
  --runner build/ci-host/idis_host_runner \
  --cases targets/metering/idis_single/tests/acceptance \
  --select tag:idis \
  --workdir build/acceptance/work/idis-manual \
  --evidence-dir build/acceptance/evidence/idis-manual

python3 tools/check_doc_evidence.py
python3 tools/generators/gen_api_docs.py --check
python3 tools/generators/gen_test_report.py --check
doxygen docs/sdk/Doxyfile
```

`doxygen` 把离线 HTML 写到 `build/docs/api-html/`；查看后可按需要删除 `build/docs/`。完整本地环境、工具链 pin 与全量 `./ci.sh` 见 [搭建本地环境并运行 CI](../guides/how-to-setup-and-run-ci.md)。

## SDK 文档地图

| 文档 | 读它解决什么问题 |
| --- | --- |
| [api-programming-guide.md](api-programming-guide.md) | 六条 SDK 编程契约：零堆存储、错误码与 DAR、端口基数、并发/掉电/看门狗、8 步组合根初始化、常用调用模式 |
| [repo-inventory.md](repo-inventory.md) | 13 个 ADR-0009 模块与 unit、6 个固件 target 的 `product.toml` 矩阵、第三方边界、构建/验证/发布入口 |
| [sample-projects-test-report.md](sample-projects-test-report.md) | 由 `status.json` 与实测 ELF 预算生成的测试报告，含 host、验收、形式化与 G5 边界 |
| [api/domains.md](api/domains.md) | 从 `modules/*/module.cmake` 公开头生成的 Domain API |
| [api/components-core-services.md](api/components-core-services.md) | 核心、服务、存储、安全、IPC、AI 与 Profile API |
| [api/components-protocol.md](api/components-protocol.md) | DLMS/COSEM、DL/T 645、DL/T 698、Modbus 等协议 API |
| [api/drivers.md](api/drivers.md) | `infra/drivers/` 板外器件驱动 API |
| [api/ports.md](api/ports.md) | 消费者定义端口与调用约定 |
| [Doxyfile](Doxyfile) | 离线 HTML API 文档配置 |

样板工程各自的说明：

- [IDIS Pack3 单相表样板](../../targets/metering/idis_single/README.md)
- [国网单相表兼容样板](../../targets/metering/stategrid_single/README.md)
- [RNC406 双核参考样板](../../targets/edge_ai/rnc406_ref/README.md)
- [RN8615 双核参考样板](../../targets/energy_control/rn8615_dualcore/README.md)

## 架构与零 OS 运行时核心

四平面依赖严格单向：

```text
domains/   纯领域规则、聚合与状态机，不依赖平台、协议、OS 或 target
components/ 协议、Profile、服务、存储、安全、IPC、AI 与模块 ABI
infra/     SoC HAL、板外器件驱动与外部内核/第三方库边界
targets/   每块 PCB 唯一的组合根：静态状态、端口接线与薄运行时入口
```

每个产品 target 共享一个零 OS 的 `app_core.c`。以 `targets/metering/idis_single/app/app_core.c` 为例，它不包含任何 OS 头文件，也不引用 OS 符号，只提供以下调度无关能力：

- `app_core_init()` 初始化事件环、`power_fsm` 与单调时基
- `app_core_tick_from_isr()` 在节拍中断中推进时基并投递事件
- `app_core_post_from_isr()` 从 ISR 投递产品事件
- `app_poll_once()` 每次只消费一个最高优先级事件，供主循环或业务任务调用
- `app_core_can_sleep()` 汇总 `active_mask`、掉电增量与事件环，全部为空时才允许 WFI 或 Tickless Idle
- `app_core_set_brownout_capture()` / `app_core_set_save_hooks()` 注入掉电捕获与保存动作

运行时切换留在 target 的薄入口里，不在共享层造“OS 抽象”：

| 入口形态 | 典型文件 | 作用 |
| --- | --- | --- |
| 裸机 | `entry_baremetal.c`、`main_baremetal.c` | 初始化 SoC 节拍与 board，进入主循环，空闲时 `WFI` |
| FreeRTOS | `entry_freertos.c` | 静态创建任务/队列/信号量，SysTick hook 驱动 `app_core_tick_from_isr()` |
| ThreadX | `entry_threadx.c` | 直接调用 ThreadX 原生静态对象 API，平台胶水放 target |
| RT-Thread | `entry_rtthread.c`、`main_rtthread.c` | 直接调用 RT-Thread 原生入口，配置放 target |
| 契约编译 | `tests/platform/rtos/<rtos>/entry_*.c` | Zephyr / uC/OS-III / RT-Thread 入口契约与桩编译 |

一条 build 配方可切换多个镜像。`targets/metering/idis_single` 用 `APP_RUNTIME`（`baremetal`/`freertos`）和 `ND_BOARD_TRANSPORT`（`poll`/`irq`）从同一目录生成四条镜像，不复制源码树。`tools/checks/check_rtos_targets.py` 与 `tools/checks/check_rtos_model.py` 禁止共享层出现 OS 头或 OS 符号，并要求内核对象静态分配。

## ADR-0009 模块清单

全仓 13 个 `modules/*/module.cmake` 模块。共 53 个模块 unit，另有 21 个产品 target unit；完整逐 unit 与源文件入口见 [repo-inventory.md](repo-inventory.md)。

| 模块 | unit 数 | 职责 |
| --- | ---: | --- |
| `nd-core` | 41 | domain、core、services、storage、protocol profile、security、IPC、AI、driver 与 `target.host` 主体 |
| `nd-algo-ai-bin` | 0 | 当前描述符仅保留模块头，无 unit/source；AI 单元 `ai.runner` 在 `nd-core` 中声明 |
| `nd-hal-v85xxp` | 1 | `soc.v85xxp_v8500`，Cortex-M0 电表 SoC 包 |
| `nd-hal-nxp` | 1 | `soc.nxp_mcxn947`，Cortex-M33 双核/边缘 AI SoC 包 |
| `nd-hal-st` | 1 | `soc.st_stm32u5`，Cortex-M33 平台矩阵 SoC 包 |
| `nd-hal-renergy` | 2 | `soc.renergy_rn8615`、`soc.renergy_rnc406`，RV32IMAC 双核 SoC 包 |
| `nd-profiles-stategrid` | 1 | `profiles.stategrid_single` 国网协议与持久化 Profile |
| `nd-profiles-idis` | 1 | `profiles.idis_pack3` IDIS/COSEM 数据驱动 Profile |
| `nd-proto-dl645` | 1 | `protocol.dl645` DL/T 645 协议引擎 |
| `nd-proto-dl698` | 1 | `protocol.dl698` DL/T 698.45 协议引擎 |
| `nd-proto-dlms` | 1 | `protocol.dlms` DLMS/COSEM 引擎与 A-XDR |
| `nd-proto-modbus` | 1 | `protocol.modbus` 表驱动 Modbus 服务 |
| `nd-third-party` | 1 | `third_party.arm_cmsis`，受控 CMSIS 头文件包 |

## SoC、架构与 7 运行时矩阵

运行时取值为 `baremetal`、`freertos`、`threadx`、`ucos3`、`rtthread`、`zephyr`。`●` 表示仓库内已有实构建镜像或平台矩阵实构建。`—` 表示当前未接入该组合。

| SoC | 架构 | 产品 / 平台镜像 | baremetal | FreeRTOS 11.3.3 | ThreadX 6.4.3 | uC/OS-III 3.08.02 | RT-Thread 5.1.0 | Zephyr 4.3.0 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `v85xxp/v8500` | ARM Cortex-M0 (ARMv6-M) | `stategrid_single`、`idis_single` | ● | ● (`idis_single`) | — | — | — | — |
| `nxp/mcxn947` | ARM Cortex-M33 (ARMv8-M) | `bms_pcs_dualcore`、`arc_diag_node`、平台矩阵 | ● | ● | — | — | ● (`bms_pcs_dualcore`) | — |
| `st/stm32u5` | ARM Cortex-M33 (ARMv8-M) | 平台矩阵 `tests/platform` | ● | — | ● | ● | ● | ● |
| `renergy/rn8615` | RISC-V RV32IMAC（双核） | `rn8615_dualcore` | ● | ● | ● | — | — | — |
| `renergy/rnc406` | RISC-V RV32IMAC（双核） | `rnc406_ref` | ● | ● | ● | — | — | — |

说明：

- 平台矩阵脚本 `tools/generators/build_soc_matrix.py` 与 `tests/platform/CMakeLists.txt` 负责多 SoC / 多 RTOS 共享源码一致性验证。FreeRTOS/ThreadX/uC/OS-III/RT-Thread/Zephyr 的内核实构建需要外部 checkout，由 `FREERTOS_KERNEL_DIR`、`THREADX_KERNEL_DIR`、`UCOS3_KERNEL_DIR`、`RTTHREAD_KERNEL_DIR`、`ZEPHYR_KERNEL_DIR` 指向。
- RTEMS 与 Renode 已按 ADR-0011 从终态与 CI 矩阵退役；`status.json` 不再保留相关 `pending_tool` 条目。
- 内核源码不进入仓库；`infra/third_party/freertos/FreeRTOS-KernelV11.3.3` 在已跟踪树中不存在，只在构建时由外部 checkout 提供。

## 样板工程索引

| 样板 | SoC / 架构 | 运行时与镜像 | 重点 |
| --- | --- | --- | --- |
| [IDIS 单相表](../../targets/metering/idis_single/README.md) | `v85xxp/v8500` Cortex-M0 | baremetal/FreeRTOS × poll/irq，4 镜像 | IDIS Pack3 22 profile、DLMS/COSEM、零堆静态任务、Schema 生成表 |
| [国网单相表](../../targets/metering/stategrid_single/README.md) | `v85xxp/v8500` Cortex-M0 | baremetal/poll，GNU link-check 1 镜像 | DL/T 645 与 DL/T 698、旧 EEPROM 字节兼容、D2 冻结与 D5 板级契约 |
| [BMS PCS 双核](../../targets/energy_control/bms_pcs_dualcore/product.toml) | `nxp/mcxn947` Cortex-M33 | FreeRTOS/RT-Thread + baremetal Core1 | AMP 双核、IPC、Modbus 与 MCXN947 装配 |
| [RN8615 双核](../../targets/energy_control/rn8615_dualcore/README.md) | `renergy/rn8615` RV32IMAC | baremetal/FreeRTOS/ThreadX，4 镜像 | RISC-V 双核 AMP、ThreadX 6.4.3 移植胶水、共享 SRAM |
| [BLDC 泵 FOC 控制](../../targets/drive/bldc_pump/product.toml) | `nxp/mcxn947` Cortex-M33 | baremetal | Q15 FOC、A 档预算准入调度、deferred 事件与采样块环、L2 保护与直通急停 |
| [环境监测终端](../../targets/sensor/env_monitor/product.toml) | `st/stm32u5` Cortex-M33 | baremetal | 定点阈值/告警 FSM、ADS1115 采集、SSD1306 异步刷新、10 B Modbus 寄存器表 |
| [边缘 AI 诊断节点](../../targets/edge_ai/arc_diag_node/product.toml) | `nxp/mcxn947` Cortex-M33 | FreeRTOS + baremetal Core1 | 异步 NPU 推理壳、Ed25519 OTA、Profile M 静态模块槽与 MPU |
| [RNC406 参考样板](../../targets/edge_ai/rnc406_ref/README.md) | `renergy/rnc406` RV32IMAC | baremetal/FreeRTOS/ThreadX，4 镜像 | 双核参考平台、NPU 边界、RV32 ThreadX |

主机侧另有 `tests/platform/` 多 SoC/多 RTOS 矩阵与 `tests/sim/` 整机孪生 `firmware_sim`。`firmware_sim` 承载国网 169 行验收矩阵与盲区验证，`idis_host_runner` 承载 IDIS 17 例验收。

## 离线 API 文档与确定性生成器

SDK API 有三层入口：

1. **生成式 Markdown API 清单。** `tools/generators/gen_api_docs.py` 读取 `modules/*/module.cmake`，提取每个 unit 的公开 `.h`，解析不透明句柄、结构体、宏、函数原型与简要注释，生成 `docs/sdk/api/` 下 5 个页面。`--check` 按字节比较已提交页面，任何漂移失败。
2. **Doxygen 离线 HTML。** `docs/sdk/Doxyfile` 扫描 `domains/`、`components/`、`infra/drivers/` 的 `.h`，输出到 `build/docs/api-html/`。生成物是临时构建产物，不提交到版本库。
3. **样板工程测试报告。** `tools/generators/gen_test_report.py` 直接读取 `status.json`、`tools/elf_budgets.toml`、`docs/firmware-acceptance-matrix.md` 和实测预算 JSON；`--check` 验证页面是否与当前证据一致。默认读取 `build/elf-budgets.json`，也可用 `--elf-budgets-json <path>` 指定测量文件。无实测 JSON 时退回已提交的基线快照，报告内会注明来源。

生成命令：

```sh
python3 tools/generators/gen_api_docs.py
python3 tools/generators/gen_api_docs.py --check
python3 tools/generators/gen_test_report.py
python3 tools/generators/gen_test_report.py --check
python3 tools/check_doc_evidence.py
```

报告严格继承 `status.json` 的边界：G1–G4 为 `pass`，G5 为 `pending_hil`，硬件 HIL 未执行；IDIS ESAM/DLMS 端到端已闭合，仍保留的 `deferred` 仅为 ADR-0008 State Grid 双协议下限，`pending_tool` 已清零。当前数值与完整边界见 [sample-projects-test-report.md](sample-projects-test-report.md)。

## 发布打包

`tools/generators/release_bundle.py` 从 `git ls-files` 打包已跟踪路径，按排序后的条目、固定 epoch（`--epoch` 或 `SOURCE_DATE_EPOCH`，默认 `0`）、`uid/gid=0` 与空 owner 名生成确定性 `tar.gz`，并固定 gzip 头时间。默认包含 `AGENTS.md`、`ARCHITECTURE.md`、`ENDSTATE.md`、`README.md`、`ci.sh`、`cmake/`、`components/`、`domains/`、`docs/`、`infra/`、`modules/`、`targets/`、`tests/`、`tools/`、`formal/`、`.local/` 与 `status.json`。

```sh
python3 tools/generators/release_bundle.py \
  --root . \
  --output build/modular-001-release.tar.gz \
  --epoch 0
```

常用选项：

- `--list` 只列出将进入 bundle 的已跟踪路径。
- `--include <prefix>` 可重复，覆盖默认前缀集合。
- stderr 输出 `release bundle: N files, N bytes, sha256=...`，可用于发布审计。

协议与 Profile 常量表为原生 C11 `static const` 数组或 X-宏，由 `_Static_assert` 与 C 单元测试校验，不依赖外部 `hx` 二进制；发布前先确保新增文件已进入 git 跟踪；bundle 不会收未跟踪文件。

## 编程契约速览

完整定义与真实代码示例见 [api-programming-guide.md](api-programming-guide.md)。

1. **静态不透明句柄。** 调用方声明 `*_storage_t` 或 `*_STORAGE_*` 静态存储并把它交给 `*_init()`；内部布局隐藏在 `.c`，不调用 `malloc`，不提供 `destroy()`。
2. **错误码与协议结果。** 公共端口返回 `0` 成功、负数失败；DLMS 使用 `nd_cosem_result_t`，DL/T 698 使用线上 DAR 码并在响应边界统一转换，DL/T 645 使用线上错误字节与结果字。
3. **消费者定义端口按基数分流。** 基数 1 用直接 C 原型加 `void *ctx`，基数 ≥ 2 用 `static const` 回调表加 `void *ctx`；不建 `device_ops`、`board_ops` 或注册表。
4. **并发与掉电。** `app_core.c` 零 OS；ISR 只投递事件；业务单步受 WCET 约束；保存动作放 worker 或有界超时；掉电只写不超过 128 B 的 brownout delta；长存储操作前后喂狗。
5. **8 步组合根初始化。** 先初始化零 OS 核心，再绑 board、GPIO、存储、掉电捕获、测量/UART/RTC、对象与持久化恢复，最后安装保存钩子并进入主循环或调度器。
6. **调用模式。** Domain 聚合用不透明句柄加值结果，协议引擎喂字节并拉取响应，存储经 `nd_store_t` 或静态端口适配到 EEPROM/Flash/主机文件。

## 架构边界与状态

- `domains/` 不依赖 `components/`、`infra/`、`targets/`；`components/` 不依赖 `infra/` 或 `targets/`；`infra/` 与 `targets/` 只向内依赖。
- 一块 board 只服务一个产品，board 文件放 `targets/<line>/<product>/board/`，不设共享 `infra/boards/`、`device_ops` 或 `board_ops`。
- 持久化布局是冻结契约，变更必须走版本化与迁移流程，见 [安全演进持久化布局与掉电恢复](../guides/how-to-change-persistence-safely.md)。
- 范围与冻结规则见 [Domain vs Target 边界台账](../design/domain-target-boundary.md)，验证分层见 [验证与约束](../guides/verification.md)，扩展方法见 [产品线平台扩展指南](../guides/product-platform-extension.md)。
