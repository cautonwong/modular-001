# IDIS Pack3 单相表样板工程

`targets/metering/idis_single` 是 IDIS Pack3 单相表产品样板，`product.toml` 名称为 `meter_electricity_single_phase_idis`。一个 target 目录通过构建选项同时产出裸机/FreeRTOS × poll/irq 四条镜像，不复制源码树：

- 平台：`v85xxp/v8500`，ARM Cortex-M0。
- 运行时：`baremetal`、`freertos`。
- 通道模式：`poll`、`irq`。
- 业务与 Profile：`profiles.idis_pack3`，22 个 IDIS profile，DLMS/COSEM 对象模型与数据驱动生成表。

产品声明在 [product.toml](product.toml)，target-owned unit 在 [module.cmake](module.cmake)，SDK 总览见 [docs/sdk/README.md](../../../docs/sdk/README.md)。

## 1. 四条镜像

| 镜像产物 | `APP_RUNTIME` | `ND_BOARD_TRANSPORT` | 板级模式 | 入口 |
| --- | --- | --- | --- | --- |
| `idis_baremetal_poll.elf` | `baremetal` | `poll` | UART 轮询，SPI 轮询 | `app/entry_baremetal.c` |
| `idis_baremetal_irq.elf` | `baremetal` | `irq` | UART 中断，SPI DMA | `app/entry_baremetal.c` |
| `idis_freertos_poll.elf` | `freertos` | `poll` | FreeRTOS 静态任务，UART/SPI 轮询 | `app/entry_freertos.c` |
| `idis_freertos_irq.elf` | `freertos` | `irq` | FreeRTOS 静态任务，UART 中断/SPI DMA | `app/entry_freertos.c` |

四条镜像共享 `app/app_core.c`、各 `wiring_*.c`、`board/`、组件与 Profile。`app/app_core.c` 不包含任何 OS 头文件或符号；裸机 `SysTick_Handler` 与 FreeRTOS `vApplicationTickHook` 都只调用 `app_core_tick_from_isr()` 推进同一事件/时基核心。`APP_RUNTIME` 与 `ND_BOARD_TRANSPORT` 在 [build/CMakeLists.txt](build/CMakeLists.txt) 中校验；FreeRTOS 镜像使用静态任务、静态队列与静态二值信号量，不依赖内核堆。

## 2. 目录结构

```text
targets/metering/idis_single/
  product.toml                 产品名、组件闭包、4 条镜像预算
  module.cmake                 target.metering.idis_single 的 55 个 source 条目
  app/
    app_core.c / app_core.h    零 OS 事件/电源/时基核心
    entry_baremetal.c          裸机主循环、SysTick、SVC/PendSV 自陷
    entry_freertos.c           FreeRTOS 静态任务与保存队列
    wiring_power.c             idis_app_init、掉电捕获与保存钩子
    wiring_metering.c          计量、能量账与脉冲存储接线
    wiring_storage.c / wiring_comm.c / board_ports.c / wiring_state.c
    startup.c / image_stub.c / FreeRTOSConfig.h
  board/                       39 个条目：board_*、pins、iic/spi/uart、relay、meter_config、CMakeLists.txt
  build/
    CMakeLists.txt             四条镜像的构建开关与目标
    idis.ld                    Cortex-M0 链接脚本，含 100 KiB ROM 断言
  tests/
    unit/                      40 个 target/Profile 单元测试
    acceptance/                test_idis_acceptance.py（17 例）与 README.md
```

Profile 与生成表位于 `components/profiles/idis_pack3/`；Schema 与锁文件位于 `modules/nd-profiles-idis/schemas/`。协议引擎位于 `components/protocol/dlms/`，通用服务与存储引擎位于 `components/services/` 与 `components/storage/`。

## 3. 构建

需要参考工具链（Zephyr SDK 1.0.1 `arm-zephyr-eabi` GCC 14.3.0，按 `arm-none-eabi-*` 暴露）、CMake 4.2.1 与 Ninja；工具链 pin 与验证方法见 [搭建本地环境并运行 CI](../../../docs/guides/how-to-setup-and-run-ci.md)。

裸机镜像：

```sh
cmake -S targets/metering/idis_single/build -B build/idis-baremetal-poll -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/toolchains/arm-none-eabi.cmake" \
  -DAPP_RUNTIME=baremetal -DND_BOARD_TRANSPORT=poll
cmake --build build/idis-baremetal-poll
```

FreeRTOS 镜像需要 FreeRTOS 11.3.3 checkout（可用 `FREERTOS_KERNEL_DIR` 指向；若已放在默认路径 `infra/third_party/freertos/FreeRTOS-KernelV11.3.3` 可省略该参数）：

```sh
export FREERTOS_KERNEL_DIR=<freertos-11.3.3-checkout>
cmake -S targets/metering/idis_single/build -B build/idis-freertos-irq -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/toolchains/arm-none-eabi.cmake" \
  -DAPP_RUNTIME=freertos -DND_BOARD_TRANSPORT=irq \
  -DFREERTOS_KERNEL_DIR="$FREERTOS_KERNEL_DIR"
cmake --build build/idis-freertos-irq
```

其余两条镜像只替换构建目录、`-DAPP_RUNTIME={baremetal,freertos}` 与 `-DND_BOARD_TRANSPORT={poll,irq}`。每条构建生成对应 `idis_<runtime>_<transport>.elf`、`.bin`、`.map` 与 `.su/.ci` 分析侧车。不要在构建目录启用 ccache，否则 `.ci` 调用图侧车可能丢失，导致最坏栈被低估。

### 3.1 Host 模拟与 17 例验收

Host 侧有两个可执行目标：`idis_host_runner` 是 IDIS 验收的宿主孪生，`firmware_sim` 是共享整机模拟器。先构建并运行基础 host 测试：

```sh
cmake -S tests -B build/ci-host -G Ninja
cmake --build build/ci-host --target idis_host_runner firmware_sim
ctest --test-dir build/ci-host -R '^(firmware_sim|firmware_acceptance)$' --output-on-failure
```

IDIS 的 17 条验收由 `targets/metering/idis_single/tests/acceptance/test_idis_acceptance.py` 登记，通过共享 runner 执行：

```sh
python3 tests/acceptance/run.py \
  --runner build/ci-host/idis_host_runner \
  --cases targets/metering/idis_single/tests/acceptance \
  --select tag:idis \
  --workdir build/acceptance/work/idis-manual \
  --evidence-dir build/acceptance/evidence/idis-manual
```

17 条用例覆盖：

- 计费/费率与日历：`idis.billing-default`、`idis.default-calendar`、`idis.tariff-switch-energy`、`idis.midnight-capture`
- 掉电与重启：`idis.power-loss`、`idis.energy-journal-power-cut`、`idis.restart-persistence`、`idis.restart-no-duplicate-capture`、`idis.power-failure`
- 注册表与脚本持久化：`idis.registry-load`、`idis.registry-default`、`idis.script-override-persist`
- legacy profile 与坏记录：`idis.legacy-profile-hold`、`idis.legacy-release`、`idis.legacy-uart-release`、`idis.boot-rejects-bad-energy-base`
- DLMS 自检链路：`idis.dlms-end-to-end`

审计与 Profile 表门禁：

```sh
python3 tools/checks/check_idis_audit.py build/ci-host/idis_host_runner
python3 tools/checks/check_idis_profile_tables.py --host-build build/ci-host
```

`check_idis_audit.py` 接受 4 个无效 OBIS 的 20 个属性失败与 3 个等待真实密码端口的 method 失败，要求脚本失败为 0。`check_idis_profile_tables.py` 运行生成器自检、`--check` 与 synthetic overlay host 验证。

## 4. 资源预算与 100 KiB 硬上限

`tools/elf_budgets.toml` 与 [sample-projects-test-report.md](../../../docs/sdk/sample-projects-test-report.md) 记录当前实测值。ROM 为 load span（`bin` 大小口径）；`raw limit + 128 B tolerance` 是当前预算上界，128 B 只覆盖 LTO 分区哈希，不是新功能增长额度。

| 镜像 | 实测 ROM (B) | Raw limit + tolerance (B) | 距 102,400 B 硬上限 (B) | 静态 RAM (B) | 最坏栈 (B) | RAM+stack (B) / % | 距 80% 上限 52,428 B (B) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `idis_single_baremetal_poll` | 88,352 | 88,224 + 128 = 88,352 | 14,048 | 37,244 | 4,656 | 41,900 / 63.9% | 10,528 |
| `idis_single_baremetal_irq` | 88,704 | 88,576 + 128 = 88,704 | 13,696 | 38,788 | 4,656 | 43,444 / 66.3% | 8,984 |
| `idis_single_freertos_poll` | 93,112 | 92,984 + 128 = 93,112 | 9,288 | 43,672 | 4,296 | 47,968 / 73.2% | 4,460 |
| `idis_single_freertos_irq` | 94,832 | 94,704 + 128 = 94,832 | 7,568 | 46,224 | 4,296 | 50,520 / 77.1% | 1,908 |

约束：

- **100 KiB 是硬上限。** `build/idis.ld` 中有 `ASSERT(_sidata + SIZEOF(.data) <= ORIGIN(ROM) + 100K, ...)`，`tools/checks/check_idis_firmware.py` 固定 `ROM_BYTES = 100 * 1024`（102,400 B）。当前最紧 FreeRTOS IRQ 镜像余量 7,568 B。
- **预算上界是零增长线。** 四条镜像的有效 ROM 上界都等于当前实测值；`tools/check_elf_budgets.py` 与 `check:status-report-budgets` 不允许静默升高。任何增长必须先减重并重新测量，流程见 [排查并重钉 ROM/RAM/栈预算](../../../docs/guides/how-to-update-budgets-and-status.md)。
- **RAM 目标为 80%。** 当前最紧 FreeRTOS IRQ 为 50,520 B（77.1%），距 ENDSTATE 80% 上限 52,428 B 只剩 1,908 B。
- **静态分配。** FreeRTOS 任务栈/TCB、保存队列、二值信号量和 idle 存储都在 `entry_freertos.c` 静态声明；`unresolved_indirect_calls` 当前四条均为 68，保持不增。

## 5. 持久化布局

固定地址与生成表由 `_Static_assert`、Schema 与 golden 测试锁定，细节见 [安全演进持久化布局与掉电恢复](../../../docs/guides/how-to-change-persistence-safely.md) 与 [能源脉冲存储设计](../../../docs/design/energy-pulse-store.md)。

- **EEPROM 固定区：** `NDRG` 外部注册表 `0xD800`（头 8 B，最多 360 条每项 8 B，尾 2 B，不得越过 `0xE400`），calibration `0xE400` 16 B 记录（legacy `0xE000` 仅作迁移来源），energy `0xE800` 与 `0xEC00` 两个相邻 1 KiB slot，brownout `0xF000` / `0xF080` 两个 128 B slot。
- **Flash 固定区：** energy journal `0xA0000` 16 KiB；image `0x100000`；profile 区 `0x0..0x9B000` 共 22 个 profile，release marker `0x9F000` 起 4 KiB。
- **Profile 布局：** `layout_version: 4`，`sector_bytes: 4096`，`slot_bytes: 128`，`flash_budget_bytes: 655360`，`release_marker_offset: 0x9F000`，`max_captures_per_profile: 12`。`capacity_envelope = ((region_bytes / sector_bytes) - 1) * 32`；最后 region 末尾为 `0x9B000`，到 marker 保留 16 KiB。
- **Brownout delta：** 固定 128 B，字段偏移与 CRC 由 `domains/common/brownout_delta.h` 静态断言；板级 `BOARD_HOLDUP_MS`、`BOARD_EEPROM_PAGE_BYTES` 与页写时间必须满足 `ND_BROWNOUT_MAX_WRITE_MS(...) <= BOARD_HOLDUP_MS / 2`。这个断言只覆盖 delta 页写，不覆盖完整同步保存路径。

## 6. Schema 定制入口

IDIS 订单对象、Profile 与参数表定制收敛到 Schema 与确定性 `.inc` 生成表，不手改生成物。主入口：

- `modules/nd-profiles-idis/schemas/idis_obis.yaml`：规范对象字典，每个对象由唯一 symbol key 对应一个 6 字节 LN。
- `modules/nd-profiles-idis/schemas/idis_profile.yaml`：22 个 profile 的固定 Flash 偏移、容量、capture 列表、周期与 legacy 基址。
- `modules/nd-profiles-idis/schemas/schema.lock`：schema 输入 SHA-256 锁定。
- `tools/generators/gen_idis_profile_tables.py`：解析 schema key 并生成 `components/profiles/idis_pack3/cosem/generated/` 下全部 7 个 `const` `.inc` 表（`nd_idis_profile_table.inc`、`nd_ic_register_params.inc`、`nd_ic_register_objects.inc`、`nd_ic_data_table.inc`、`nd_ic_script_table.inc`、`nd_cosem_port_rules.inc`、`nd_ic_association_seeds.inc`）。

常用命令：

```sh
python3 tools/generators/gen_idis_profile_tables.py --self-check
python3 tools/generators/gen_idis_profile_tables.py --check
python3 tools/checks/check_idis_profile_tables.py --host-build build/ci-host
```

合成订单 overlay 可在不修改仓库内 schema 的前提下验证“只改 schema 与生成表”的变更路径：

```sh
python3 tools/generators/gen_idis_profile_tables.py \
  --overlay <overlay.yaml> \
  --out-dir <out-dir>
```

修改规则：

1. 仅调整固定 `layout_version: 4` envelope 内的 `capacity`、`captures`、`capture_period` 时，保持全部 `flash_offset`、`legacy_base_offset` 与 release marker 不变，运行 `--check` 与 `check_idis_profile_tables.py`。
2. 新增 profile、移动偏移、改变容量 envelope 或持久化记录布局时，必须提升 `layout_version` 并写非空 `migration`。启动遇到 legacy 镜像且 `reset_legacy == 0` 或 `release_pending` 非零时，必须保留旧镜像并 hold 全部 store，直到先写 ACTIVE marker、重置全部 profile 并成功擦除 marker。
3. 同时更新 `schema.lock` 与 `hx schema hfp-bundle verify --strict-stale` 输出；`hx` 二进制固定与构建见 `tools/hx_release.txt` 与 `bash tools/checks/bootstrap_hx.sh --check`。schema verify 命令见 [安全演进持久化布局与掉电恢复](../../../docs/guides/how-to-change-persistence-safely.md)。
4. 外部 NDRG 注册表 blob 由 `tools/generators/build_idis_registry.py` 生成，仍与编译期分发表分离，见 `docs/idis-object-registry.md`。
5. 架构决策与 Phase 0/1/2 边界见 [ADR-0010](../../../docs/adr/0010-idis-profile-data-driven.md)、[Phase 0 规格](../../../docs/design/idis-profile-data-driven-phase0.md)、[Phase 1 规格](../../../docs/design/idis-profile-data-driven-phase1.md)、[Phase 2 规格](../../../docs/design/idis-profile-data-driven-phase2.md)。

## 7. 证据边界

- `status.json` G2 记录 `idis_single acceptance 17/17`，G3 记录 4 条镜像低于 100 KiB；本文中的 ROM/RAM 数值来自 `tools/elf_budgets.toml` 与 `build/elf-budgets.json` 实测。
- G5 为 `pending_hil`，硬件 HIL 未执行；休眠电流、EEPROM/Flash 真实写时间、保持窗和 ESAM 硅片时序都没有 HIL 结论。
- G3 子项 `ESAM and DLMS end-to-end wiring` 为 `deferred`：`idis.dlms-end-to-end` 只运行内存内 `nd_idis_dlms_self_check`（硬编码密钥，没有 ESAM 端口、传输层或 APDU 加密/MAC），`board/board_esam.c` 的延迟由 `tools/checks/check_board_esam_deferral.py` 检查。
- 完整门禁结果与未通过/未执行边界见 [样板工程测试报告](../../../docs/sdk/sample-projects-test-report.md)。
