# 仓库清单

本文记录 `modular-001` 的模块、unit、产品 target、第三方边界以及构建/验证/发布入口。描述符粒度以 `modules/*/module.cmake`、`targets/<line>/<product>/module.cmake` 与 `product.toml` 为准；公开 API 细节见 [API 生成页面](README.md#sdk-文档地图)，测试与预算结果见 [样板工程测试报告](sample-projects-test-report.md)。

## 1. 模块与 unit 总览

`modules/*/module.cmake` 使用字面 CMake 子语言描述 unit：

```cmake
hfp_module_unit(<unit-name> <layer>)
hfp_module_source(<unit-name> <repo-relative-source>)
hfp_module_uses(<unit-name> <dependency-unit>)
```

解析库在 `tools/lib/modules.py`，门禁为 `python3 tools/checks/check_modules.py` 与 `python3 tools/checks/check_units.py`。当前 13 个模块共声明 53 个模块 unit 与 593 个源文件条目（下面逐模块给出）；另有 6 个产品 target 的 21 个 target-owned unit，全仓共 74 个 unit。

| 模块 | unit 数 | source 条目 | schema 输入 | unit 清单 / 说明 |
| --- | ---: | ---: | --- | --- |
| `nd-core` | 41 | 268 | `ipc_amp.yaml`、`mod_abi.yaml`、`persistence.yaml` | 见 1.1 分组清单 |
| `nd-algo-ai-bin` | 0 | 0 | — | 当前 `module.cmake` 只有描述符头与生成说明，无 unit/source；AI 运行时 `ai.runner` 在 `nd-core` 声明 |
| `nd-hal-v85xxp` | 1 | 56 | — | `soc.v85xxp_v8500` |
| `nd-hal-nxp` | 1 | 11 | — | `soc.nxp_mcxn947` |
| `nd-hal-st` | 1 | 10 | — | `soc.st_stm32u5` |
| `nd-hal-renergy` | 2 | 32 | — | `soc.renergy_rn8615`、`soc.renergy_rnc406` |
| `nd-profiles-stategrid` | 1 | 59 | `persistence.yaml`、`stategrid_645.yaml`、`stategrid_698.yaml`、`stategrid_698_meta.yaml` | `profiles.stategrid_single` |
| `nd-profiles-idis` | 1 | 88 | `idis_obis.yaml`、`idis_profile.yaml` | `profiles.idis_pack3` |
| `nd-proto-dl645` | 1 | 12 | — | `protocol.dl645` |
| `nd-proto-dl698` | 1 | 37 | `stategrid_698.yaml` | `protocol.dl698` |
| `nd-proto-dlms` | 1 | 11 | — | `protocol.dlms` |
| `nd-proto-modbus` | 1 | 3 | — | `protocol.modbus` |
| `nd-third-party` | 1 | 6 | — | `third_party.arm_cmsis`（6 个 CMSIS 头） |

### 1.1 `nd-core` 的 41 个 unit

| 层 | unit |
| --- | --- |
| domain | `domain.common`、`domain.common.security`、`domain.metering`、`domain.power_control.load_control`、`domain.power_control.tariff`、`domain.telemetry.ai`、`domain.telemetry.events`、`domain.telemetry.freeze` |
| core | `ai.runner`、`core.buf`、`core.bus`、`core.fifo`、`core.ports`、`core.types`、`core.utils` |
| driver | `driver.metering_rn8209`、`driver.npu_virtual_npu`、`driver.security_esam`、`driver.storage_block`、`driver.storage_eeprom`、`driver.storage_mx25l3206e` |
| infra | `infra.boot.app`、`infra.boot.drivers`、`infra.boot.hd`、`infra.boot.updata`、`infra.soc` |
| ipc / mod_abi | `ipc.amp`、`mod_abi` |
| security | `security.ed25519`、`security.esam` |
| services | `services.block_transfer`、`services.ip`、`services.maintenance`、`services.mbus`、`services.metering`、`services.ota_verify`、`services.push`、`services.time_format` |
| storage | `storage.engine`、`storage.memory` |
| product | `target.host` |

其余模块的 unit 名称与依赖可从对应 `modules/<name>/module.cmake` 与 `hfp-module.yml` 直接读取；例如 `nd-profiles-idis` 依赖 `nd-core` 与 `nd-proto-dlms`，`nd-profiles-stategrid` 依赖 `nd-core`、`nd-proto-dl645` 与 `nd-proto-dl698`。

## 2. 六个固件产品 `product.toml` 矩阵

每个产品在 `targets/<line>/<product>/product.toml` 声明平台、运行时、组件闭包和预算。预算与 `tools/elf_budgets.toml` 必须一致，由 `python3 tools/product_manifest.py --check-all` 校验。

| 产品（target 目录） | `product.toml` 名称 | SoC / 架构 | `runtimes` | `transports` | 镜像预算名（实测 ROM） | 职责 |
| --- | --- | --- | --- | --- | --- | --- |
| IDIS（`targets/metering/idis_single`） | `meter_electricity_single_phase_idis` | `v85xxp/v8500` / Cortex-M0 | `baremetal`、`freertos` | `poll`、`irq` | `idis_single_baremetal_poll` 88,352 B；`idis_single_baremetal_irq` 88,704 B；`idis_single_freertos_poll` 93,112 B；`idis_single_freertos_irq` 94,832 B | IDIS Pack3、DLMS/COSEM、22 profile |
| 国网单相表（`targets/metering/stategrid_single`） | `meter_electricity_single_phase_cn` | `v85xxp/v8500` / Cortex-M0 | `baremetal` | `poll` | `stategrid_gnu_linkcheck` 191,652 B | DL/T 645 与 DL/T 698、旧 EEPROM 兼容、IAR legacy 工程与 GNU link-check |
| BMS PCS 双核（`targets/energy_control/bms_pcs_dualcore`） | `energy_control_bms_pcs_dualcore` | `nxp/mcxn947` / Cortex-M33 | `freertos`、`baremetal`、`rtthread` | — | `bms_pcs_dualcore_core0` 6,848 B；`bms_pcs_dualcore_core0_rtthread` 10,496 B；`bms_pcs_dualcore_core1` 1,832 B | AMP 双核、IPC、Modbus、静态双核装配 |
| RN8615 双核（`targets/energy_control/rn8615_dualcore`） | `energy_control_rn8615_dualcore` | `renergy/rn8615` / RV32IMAC | `baremetal`、`freertos`、`threadx` | — | `rn8615_dualcore_core0_baremetal` 6,968 B；`core0_freertos` 10,496 B；`core0_threadx` 10,872 B；`core1` 7,056 B | RISC-V 双核 AMP、ThreadX 6.4.3、共享 SRAM |
| 边缘 AI 诊断节点（`targets/edge_ai/arc_diag_node`） | `edge_ai_arc_diag_node` | `nxp/mcxn947` / Cortex-M33 | `freertos`、`baremetal` | — | `arc_diag_node_core0` 14,700 B；`arc_diag_node_core1` 2,304 B | 异步 NPU 推理壳、Ed25519 OTA、Profile M 4 个静态槽与 MPU |
| RNC406 参考（`targets/edge_ai/rnc406_ref`） | `edge_ai_rnc406_ref` | `renergy/rnc406` / RV32IMAC | `baremetal`、`freertos`、`threadx` | — | `rnc406_ref_core0_baremetal` 2,452 B；`core0_freertos` 6,040 B；`core0_threadx` 6,600 B；`core1_baremetal` 2,132 B | 双核参考平台、NPU 边界、RV32 ThreadX |

补充：

- `transports` 未在部分产品声明；这些 target 的通道与模式由各自 `board/board_transport.h` 与 CMake 选项决定。
- 全部 18 个固件 ELF 中，10 个 ARM 镜像与 8 个 RV32 镜像的 ROM/static RAM/stack/`unresolved_indirect_calls` 实测表见 [sample-projects-test-report.md](sample-projects-test-report.md)。
- `tests/platform/` 另外构建 STM32U5/MCXN947 的 baremetal、FreeRTOS、ThreadX、uC/OS-III、RT-Thread、Zephyr 平台矩阵，不占用产品 `product.toml` 列表。

### 2.1 产品 target-owned unit（21 个）

| 产品目录 | source 条目 | target unit |
| --- | ---: | --- |
| `targets/metering/idis_single` | 55 | `target.metering.idis_single` |
| `targets/metering/stategrid_single` | 186 | `platform.stategrid_board`、`platform.stategrid_upgrade`、`target.metering.stategrid_single`、`.adapters`、`.apps`、`.events`、`.firmware`、`.freeze`、`.iar_for_arm`、`.iar_for_arm_boot`、`.metering`、`.protocol645`、`.protocol698`、`.security`、`.tariff`、`.tools` |
| `targets/energy_control/bms_pcs_dualcore` | 19 | `target.energy_control.bms_pcs_dualcore` |
| `targets/energy_control/rn8615_dualcore` | 21 | `target.energy_control.rn8615_dualcore` |
| `targets/edge_ai/arc_diag_node` | 18 | `target.edge_ai.arc_diag_node` |
| `targets/edge_ai/rnc406_ref` | 20 | `target.edge_ai.rnc406_ref` |

## 3. 第三方与外部内核边界

| 路径 / 资源 | 跟踪与来源 | 许可与使用边界 |
| --- | --- | --- |
| `infra/third_party/arm/cmsis/` | git 跟踪 6 个 `.h` 文件（`cmsis_armcc.h`、`cmsis_compiler.h`、`cmsis_gcc.h`、`cmsis_iccarm.h`、`cmsis_version.h`、`core_cm0.h`）；Arm CMSIS Cortex-M0 头文件包 V5.0.5 | 文件头声明 `SPDX-License-Identifier: Apache-2.0`；只允许被 `infra/` SoC 包与 `targets/` 构建包含，`domains/` 与 `components/` 不得包含 |
| `tests/third_party/unity/` | git 跟踪的 Unity C 测试框架，含 `LICENSE.txt` | MIT；仅测试构建使用，不进入任何产品固件 |
| `infra/third_party/freertos/FreeRTOS-KernelV11.3.3` | `.gitignore` 忽略的外部 checkout / 符号链接，不在 git 跟踪树内 | FreeRTOS 11.3.3 内核由 `FREERTOS_KERNEL_DIR` 在构建时提供；仓库不内嵌内核源码，不复制到 `targets/` |
| ThreadX 6.4.3 | 外部 checkout，`THREADX_KERNEL_DIR` 提供 | 外部内核自身携带上游许可；CMake 直接链接外部源码，仓库只保存 target 的薄入口与移植胶水 |
| uC/OS-III 3.08.02 | 外部 checkout，`UCOS3_KERNEL_DIR` 提供 | 同上；只在平台矩阵与许可约定范围内链接 |
| RT-Thread 5.1.0 | 外部 checkout，`RTTHREAD_KERNEL_DIR` 提供 | 同上；产品 `bms_pcs_dualcore` 与平台矩阵使用 |
| Zephyr 4.3.0 | 外部 workspace，`ZEPHYR_KERNEL_DIR` 指向含 `.west/config` 的目录 | 通过 `west build` 构建 `tests/platform/zephyr`；内核与模块树不提交 |
| RTEMS | 仅 `tests/platform/rtos/rtems/entry_rtems.c`、`rtems_entry.h` 与 `tests/platform/stubs/include/rtems.h` 桩 | 契约编译；外部 `arm-rtems` 工具链与 STM32U5 BSP 缺失，`status.json` G3 标注 `pending_tool` |

边界规则：

1. `infra/third_party/` 的头文件只允许 `infra/` 适配层与 `targets/` 包含；`domains/`、`components/`、`components/profiles/` 不得直接包含第三方或 SoC 头。
2. 外部 RTOS 内核不进入仓库、不复制进 target 目录。`targets/<line>/<product>/` 只保存入口、配置和必要的移植胶水（如 RV32 ThreadX 的 `threadx_trap.S`、`threadx_port.c`）。
3. SoC 厂商目录 `infra/soc/v85xxp/v8500/vendor/` 按原样导入；构建仅对厂商源降低警告，不改变业务层边界。
4. 第三方与平台边界由 `tools/checks/check_platform_boundary.py`、`tools/checks/check_rtos_targets.py`、`tools/checks/check-layers.sh`、`tools/checks/check_drivers.py` 与 `tools/checks/check_modules.py` 机械检查。

## 4. 构建、验证与发布入口

### 4.1 组合与构建

| 入口 | 用途 | 命令 / 路径 |
| --- | --- | --- |
| 产品清单解析 | 解析 `product.toml` 的组件闭包、选源并校验预算与 ELF 表一致 | `python3 tools/product_manifest.py --cmake <product-name> --output <file>`；`python3 tools/product_manifest.py --check-all` |
| CMake 产品构建 | IDIS、BMS PCS、RN8615、Arc Diag、RNC406 | `targets/*/*/build/CMakeLists.txt`，配合 `cmake/toolchains/arm-none-eabi.cmake` 或 `riscv64-unknown-elf.cmake`；部分 target 在 `build/toolchain` 固定工具链文件 |
| 国网 legacy 构建 | IAR 工程与 GNU link-check | `targets/metering/stategrid_single/iar for arm/VG_DTZY.ewp`；GNU link 由 `tools/checks/check-firmware-link.py --product meter_electricity_single_phase_cn --elf ... --symbols ... --map ... --analysis ...` 生成 |
| 平台矩阵 | 共享 domain/component 跨 SoC/RTOS 编译验证 | `python3 tools/generators/build_soc_matrix.py --build-dir build/soc-matrix` |
| Host 构建 | 主机单测、验收、sanitizer 与 fuzz 前置 | `cmake -S tests -B build/ci-host -G Ninja && cmake --build build/ci-host` |
| 统一 CI | 全量门禁入口 | `./ci.sh`（调用 `tools/ci_matrix.py`）；干净检出复现用 `python3 tools/clean_clone_check.py` |
| hx 固定 | schema 编译器版本与 SHA-256 校验 | `bash tools/checks/bootstrap_hx.sh --check`；pin 在 `tools/hx_release.txt` |

### 4.2 主要验证与生成工具

| 工具 / 检查 | 职责 |
| --- | --- |
| `tools/check_elf_budgets.py` | 读取 `tools/elf_budgets.toml`，校验 18 镜像 ROM、静态 RAM、最坏栈、RAM% 与 `unresolved_indirect_calls`；可写 `--json` |
| `tools/generate_status_report.py --verify` | 校验 `status.json` 与预算 JSON 绑定 |
| `tools/checks/check_idis_firmware.py` | IDIS 100 KiB ROM 硬上限与镜像产物检查 |
| `tools/check_doc_evidence.py` | 文档临时/仓外路径、内部链接与 `docs/*.md` 引用检查 |
| `tools/checks/check_acceptance_matrix.py` | 核对国网 169 行验收矩阵与 `@case` 覆盖，`--strict` 要求全部 A/X |
| `tools/checks/check_evidence_stale.py` | 校验证据修订摘要；修改验收或测试输入后按指南递增 revision |
| `tools/checks/check_ci_registry.py` | 校验 CI lane 注册一致 |
| `tools/checks/check_domain_target_drift.py` | D2 冻结目录 91 文件 / 24,671 逻辑行与 profiles 147 文件守卫 |
| `tools/checks/check_board_contract_drift.py` | D5 两计量 target board 受控复制 7 维契约（59 shared / 15 intentional / 38 pins / 39 board files） |
| `tools/checks/check_mutable_globals.py`、`check_port_bindings.py`、`check_public_structs.py` | 可变全局、ELF 遗留 `*_bind` 与公开结构兼容门禁 |
| `tools/check_formal.sh --strict`、`tools/check_formal_negatives.sh --strict` | CBMC 16 harness 与 18/18 变异负例；TLA+ 6 模型与 6 trace replay |
| `tools/checks/check_fuzz.sh --strict --runs 10000` | 9 个 libFuzzer 目标 |
| `tools/checks/check-persistence.sh`、`tools/checks/check_legacy_compat.py` | legacy probe 偏移与 `persistence.yaml` / 生成头 / golden 语料逐字节对齐 |
| `tools/checks/check_rtos_targets.py`、`tools/checks/check_platform_boundary.py` | RTOS 入口、OS 隔离与平台边界 |
| `tools/generators/gen_api_docs.py` | 从 module 描述符与公开头生成 5 个 Markdown API 页面，支持 `--check` |
| `tools/generators/gen_test_report.py` | 生成样板工程测试报告，支持 `--check` 与 `--elf-budgets-json <path>` |
| `tools/generators/gen_idis_profile_tables.py`、`tools/checks/check_idis_profile_tables.py` | IDIS schema 到 `.inc` 生成与 overlay 验证 |
| `tools/generators/gen_sg698_object_tables.py`、`tools/checks/check_sg698_object_tables.py` | 国网 698 对象元数据 schema 到 `generated/meta/*.inc` 生成与 overlay 验证 |
| `tools/generators/gen_sg645_record_table.py`、`tools/generators/parameter_table.py` | 国网 645 记录表与 698 参数表生成/检查 |
| `tools/generators/gen_meter_record.py`、`tools/generators/build_idis_registry.py` | 计量记录与 IDIS 外部 NDRG 注册表生成 |
| `tools/generators/new_module.py`、`new_port.py`、`new_acceptance_case.py` | 新模块、回调表端口与 IDIS 验收脚手架 |

### 4.3 文档与发布

- 手写入口：`docs/sdk/README.md`、`docs/sdk/api-programming-guide.md`、`docs/sdk/repo-inventory.md`、各 target `README.md`。
- 生成入口：`docs/sdk/api/*.md`、`docs/sdk/sample-projects-test-report.md`；生成器为上面列出的两个 Python 脚本。
- HTML API：`doxygen docs/sdk/Doxyfile` 输出到 `build/docs/api-html/`；该目录是临时输出，不提交。
- 发布 bundle：

```sh
python3 tools/generators/release_bundle.py \
  --root . \
  --output build/modular-001-release.tar.gz \
  --epoch 0
```

bundle 只包含 git 已跟踪路径，按固定顺序、固定 mtime、`uid/gid=0` 与空 owner 名打包，stderr 打印文件数、字节数与 SHA-256。`--list` 只预览清单，`--include <prefix>` 可重复覆盖默认路径前缀。
