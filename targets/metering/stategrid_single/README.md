# 国网单相表样板工程

`targets/metering/stategrid_single` 是国网单相表存量兼容样板，`product.toml` 名称为 `meter_electricity_single_phase_cn`。它在一块 PCB 目录内保留 DL/T 645 与 DL/T 698.45 双协议栈、旧 EEPROM 字节布局兼容、D2 冻结边界与 D5 板级受控复制契约。

- 平台：`v85xxp/v8500`，ARM Cortex-M0。
- 运行时：`baremetal`。
- 通道：`poll`。
- 预算镜像：`stategrid_gnu_linkcheck`（GNU link-check ELF，由 CI 构建与度量）。
- 产品声明在 [product.toml](product.toml)，target units 在 [module.cmake](module.cmake)，SDK 总览见 [docs/sdk/README.md](../../../docs/sdk/README.md)。

## 1. 目录结构

```text
targets/metering/stategrid_single/
  product.toml                 产品名、baremetal/poll 平台声明与预算
  module.cmake                 16 个 target-owned unit、186 个 source 条目
  iar for arm/VG_DTZY.ewp     legacy IAR 工程（源文件清单基准）
  iar for arm-boot/V85XXP/    legacy 引导链接脚本（.icf）
  firmware/gnu/                 startup.c、link_stubs.c、link.ld（GNU link-check）
  app/                          应用根、stategrid_meter_entry.c、display/、wiring/
  app/apps/                     应用入口（D2 冻结）
  app/events/                   事件引擎与记录表（D2 冻结）
  app/freeze/                   冻结引擎（D2 冻结）
  app/metering/                 计量、电能与需量适配（D2 冻结）
  app/protocol/                 645/698 对象、记录、安全与上报端口（D2 冻结）
  app/tariff/                   费率引擎（D2 冻结）
  app/adapters/                 645 上报适配（D2 冻结）
  board/                        39 个板级文件，含 board_*、pins、transport、cpu_v85xxp_isr.c
  protocol645/                  24 个 .c/.h + generated/nd_sg645_record_table.inc（D2 冻结）
  protocol698/                  nd698_core 与 map_698_{action,get,set}（D2 冻结）
  security/                     DL/T 698 ESAM 与安全端口（D2 冻结）
  tools/app_resource_tool/      资源块布局工具（D2 冻结）
  upgrade/                      升级入口
  legacy_compat/legacy_energy.bin  legacy 172 B 能量记录 golden 语料
  tests/unit/                   17 个 test_*.c + metering_energy_harness.h
  tests/acceptance/             47 个 test_*.py，143 个 @case，对应 169 行验收矩阵
```

协议与业务规则在冻结边界内保持稳定。DL/T 645 与 DL/T 698 的通用引擎位于 `components/protocol/dl645/` 与 `components/protocol/dl698/`，Profile 与持久化逻辑位于 `components/profiles/stategrid_single/`，Schema 位于 `modules/nd-profiles-stategrid/schemas/`。

## 2. 构建与验证

参考环境为 Ubuntu 22.04、CMake 4.2.1、Zephyr SDK 1.0.1 `arm-zephyr-eabi` GCC 14.3.0（按 `arm-none-eabi-*` 暴露）；环境搭建见 [搭建本地环境并运行 CI](../../../docs/guides/how-to-setup-and-run-ci.md)。

### 2.1 GNU link-check 构建

`tools/checks/check-firmware-link.py` 使用 IAR `.ewp` 的源文件/宏/包含路径与 `firmware/gnu/link.ld` 链接出同源 GNU ELF，并导出预算检查需要的 `.su/.ci` 与对象映射。产物路径与 `tools/elf_budgets.toml` 的 `stategrid_gnu_linkcheck` 条目对应：

```sh
python3 tools/checks/check-firmware-link.py \
  --product meter_electricity_single_phase_cn \
  --elf build/stategrid_single-port-bindings.elf \
  --symbols build/stategrid_single-objects.tsv \
  --map build/stategrid_single-link.map \
  --analysis build/stategrid_single-analysis
python3 tools/check_elf_budgets.py --build-root build --only stategrid_gnu_linkcheck
```

IAR 工程 `iar for arm/VG_DTZY.ewp` 保留为 legacy 量产构建描述符。CI 环境不执行 IAR 编译器，而是用 GNU link-check 生成同源 ELF 做链接、预算与符号门禁；因此 GNU 镜像的 ROM/RAM 结论是 link-check 度量，不等同于 IAR 实编译产物。

legacy 源文件与严格边界检查：

```sh
bash tools/checks/check-legacy.sh
bash tools/checks/check-arm.sh
python3 tools/checks/check_legacy_compat.py
bash tools/checks/check-persistence.sh
```

### 2.2 Host 模拟与验收矩阵

共享 host 整机孪生是 `firmware_sim`：

```sh
cmake -S tests -B build/ci-host -G Ninja
cmake --build build/ci-host --target firmware_sim
ctest --test-dir build/ci-host -R '^firmware_sim$' --output-on-failure
```

运行国网 169 行验收矩阵对应的 47 个验收文件（143 个 `@case`）：

```sh
python3 tests/acceptance/run.py \
  --cases targets/metering/stategrid_single/tests/acceptance \
  --sim build/ci-host/firmware_sim \
  --workdir build/acceptance/work/stategrid-manual \
  --evidence-dir build/acceptance/evidence/stategrid-manual
```

也可以直接运行已注册的 CTest 验收项：

```sh
ctest --test-dir build/ci-host -R '^firmware_acceptance$' --output-on-failure
```

矩阵口径与一致性检查：

- [firmware-acceptance-matrix.md](../../../docs/firmware-acceptance-matrix.md) 当前为 **169 行**：139 行 `A`（已覆盖）、30 行 `X`（排除并给出原因）、0 行待补。
- `targets/metering/stategrid_single/tests/acceptance/` 共 47 个 `test_*.py`、143 个 `@case`，按 `@case("ACC-...", ...)` 与矩阵行对应。
- 覆盖范围包括启动/复位/掉电恢复、RTC/日历/时钟故障、电能/需量/瞬时量、费率/阶梯/结算/节假日、分钟/小时/日/月/结算/瞬时冻结与补抄、事件检测/记录/上报、负荷控制/继电器/保护/按键、显示与背光、DL/T 645 与 DL/T 698.45 读写控制与安全、升级和响应时延预算。
- 矩阵检查命令：

```sh
python3 tools/checks/check_acceptance_matrix.py --strict --quiet
python3 tools/checks/check_evidence_stale.py
```

## 3. 持久化兼容性

State Grid 的持久化不变量是“存量电表写入的字节必须仍可被新固件正确读取”。完整流程与变更步骤见 [安全演进持久化布局与掉电恢复](../../../docs/guides/how-to-change-persistence-safely.md) 与 [能源脉冲存储设计](../../../docs/design/energy-pulse-store.md)。

### 3.1 EEPROM、Flash 与高水位

- EEPROM 容量 `0xFFFF`，页宽 `128 B`，设备地址 `160`；Flash 容量 4 MiB（`0x400000`），sector 为 `4096 B`。几何常量在 `board/board_eeprom.*`、`board/board_flash.*` 与 `board/meter_config.h`。
- 资源区当前启动高水位为 `0xAF0A`；能量 snapshot 区从 `0xC000` 开始，二者之间保留 **4,342 B** 余量。启动时 `stategrid_meter_entry.c` 的 `energy_region_free` 若发现 `eeprom_used >= 0xC000`，直接拒绝启动（fail closed），保证 snapshot 区不会被新块覆盖。

### 3.2 能量快照与 legacy 记录

- snapshot 区位于 `0xC000`，包含两个 188 B slot（`0xC000` 与 `0xC0BC`）。每个 slot 为 `12 B header + 172 B blob + 4 B CRC`；一次提交分 3 次 `nd_block_program`（header、blob、CRC），按 128 B 页宽共 4 次页写。
- 旧 172 B 能量记录位于 `0x450A + 3 = 0x450D`。`targets/metering/stategrid_single/app/metering_energy_adapter.h` 定义 `STG_ENERGY_LEGACY_BLOCK_OFFSET 0x450A` 与 `STG_ENERGY_LEGACY_RECORD_OFFSET = +3`，`wiring_storage.c` 用静态断言绑定 `persistent_addr + 3u == STG_ENERGY_LEGACY_RECORD_OFFSET`。旧记录结构在 `components/profiles/stategrid_single/persistence/legacy_energy_record.h`：
  - `legacy_energy_record_t` 固定 172 B，字段偏移由 `_Static_assert` 钉死：`active_p@0`、`active_n@52`、`active_p_dec@104`、`active_n_dec@130`、`energy_checksum@156`、`month_energy_dec@160`、`month_energy@164`、`use_energy_checksum@168`。
  - 禁止重排字段、改变填充或改变 `reserved` 的含义。
- 迁移镜像保留旧固件规则：`ec_save_success == 0x5AA5` 时，`0x450A+3` 的 EC1 记录是权威来源；标志清除后优先使用 `parameter_1` 的 EC2 双备份，EC2 无效再回退 EC1。
- Schema 与 golden：`modules/nd-profiles-stategrid/schemas/persistence.yaml` 把 `legacy_energy` 登记为 `size: 172`、`versions: [0, 1]` 并内置 golden 字节；`targets/metering/stategrid_single/legacy_compat/legacy_energy.bin` 是仓库内 golden 语料。`check_legacy_compat.py` 每次运行先执行负例自检，再逐字节比较 `persistence.yaml`、生成头 `components/profiles/stategrid_single/object/generated/nd_persist_layout.h` 与语料三份内容。
- 旧结构偏移探针：`tools/checks/check-persistence.sh` 编译 `tools/legacy_probe.c` 并核对 `struct mbase_control_block_t` 大小 1368、`persistent` 偏移 849、`active_p` 偏移 852、`active_n` 偏移 904；成功输出 `persistence offsets unchanged (size 1368, persistent 849, active_p 852)`。
- 必跑回归：`test_legacy_energy_codec`、`test_legacy_energy_store`、`test_legacy_tariff_parser`、`test_file_persistence`、`test_energy_snapshot_adoption`、`test_metering_energy_*`、`test_brownout_delta` 与 `test_pulse_store_*`。

### 3.3 Schema 与生成表

- `modules/nd-profiles-stategrid/schemas/stategrid_645.yaml`、`stategrid_698.yaml` 与 `stategrid_698_meta.yaml`：Profile 645 记录列/DI、698 对象目录与 5 组对象元数据表 schema；DL/T 698 协议 schema 在 `modules/nd-proto-dl698/schemas/stategrid_698.yaml`。
- `tools/generators/gen_sg698_object_tables.py --check` 与 `tools/checks/check_sg698_object_tables.py` 校验 `components/profiles/stategrid_single/object/generated/meta/` 下 5 个对象元数据 `.inc` 与 synthetic overlay；GNU link / host / ARM 严格构建均已挂载该 include 路径（为守 D2 零改动红线未改动 IAR `VG_DTZY.ewp`，如需 IAR 真机编译需追加该 include 路径）。
- `tools/generators/gen_sg645_record_table.py --check` 校验 `protocol645/generated/nd_sg645_record_table.inc`；该生成物位于 D2 冻结目录内，任何内容变化都需要 allowlist 且逻辑行不得增长。
- `tools/generators/parameter_table.py --check` 校验 698 参数表 YAML；`hx schema verify` 校验两个 `param_generated` 头文件。
- 完整 `hx schema hfp-bundle verify --strict-stale`、重新生成步骤与 `check_protocol_size.py` 见 [在冻结边界内维护国网单相表](../../../docs/guides/how-to-maintain-stategrid-within-frozen-boundary.md)。

## 4. D2 冻结边界

`targets/metering/stategrid_single/` 下 11 个 legacy 目录冻结：

`protocol645/`、`protocol698/`、`app/apps/`、`app/events/`、`app/freeze/`、`app/metering/`、`app/protocol/`、`app/tariff/`、`app/adapters/`、`security/`、`tools/`。

当前 D2 基线：**91 个文件 / 24,671 逻辑行**（90 个 `.c/.h` 文件 + 生成的 `protocol645/generated/nd_sg645_record_table.inc`）。目录 `components/profiles/stategrid_single` 与 `components/profiles/idis_pack3` 合计 **147 个 `.c/.h` 文件**留在原位，禁止迁移到 `domains/` 或变成 symlink。

规则与命令：

- 基线文件 `tools/checks/domain_target_drift_baseline.txt`；当前 allowlist `tools/checks/domain_target_drift_allowlist.txt` 只有 1 条例外：`protocol645/upgrade_645_97.c` 将 `image_read_id_proc` 行指针改为 `const`，文件集合与逻辑行未变。
- 冻结目录禁止新增、删除、symlink 或逻辑行增长；必要修复只允许对已存在文件做最小改动，并在 allowlist 追加 `path<TAB>reason<TAB>YYYY-MM-DD`。新功能放到 `components/`、`domains/` 或允许扩展的 target 组件。
- 计量树可变全局上限：stategrid 2 条 / 1 文件（`stategrid_meter_entry.c` 的 `nd_memory` 与 `stategrid_board`），idis 9 条 / 2 文件，两个 Profile 树均 0/0；不得新增 `tools/mutable_globals_exceptions.txt` 条目。

```sh
python3 tools/checks/check_domain_target_drift.py --self-check
python3 tools/checks/check_domain_target_drift.py
```

预期扫描输出：`domain-target drift ok (frozen 91 files / 24671 logical lines; stategrid 2/1, idis 9/2, profiles 0/0 and 0/0)`。完整逐文件台账见 [Domain vs Target 边界台账](../../../docs/design/domain-target-boundary.md)。

## 5. D5 板级受控复制 7 维契约

两个计量 target 各自持有完整的 `board/` 副本，不建共享 `infra/boards/`，不定义 `device_ops`、`board_ops`、`driver_registry` 或驱动注册表风格框架。D5 用静态事实表校验 7 个维度：

| 维度 | 名称 | 抽取与约束 |
| --- | --- | --- |
| a | 引脚 | 从 `esam_pins.c`、`iic_pins.c`、`rn8209_pins.c`、`relay_pins.c`、`spi_pins.c`、`uart_pins.c`、`board_io.c` 归一化 `clr/set/write/read` 操作序列；当前 38 条 `pins.*` fact 全部 shared |
| b | 时钟/定时器 | `ND_BOARD_SYSTICK_US`、模式宏、继电器定时、时间链归属、启动/时钟配置调用序列 |
| c | 存储布局 | EEPROM/Flash 容量与几何、页配置宏、EEPROM/Flash 区枚举、资源注册、snapshot 与 legacy 偏移 |
| d | 启动行为 | `Reset_Handler` 的拷贝/清零/调用 main 顺序、裸机入口、board 与 wiring 初始化调用序列、向量表 |
| e | EEPROM 页写与 hold-up | `BOARD_EEPROM_PAGE_BYTES`、`BOARD_EEPROM_PAGE_WRITE_MS`、`BOARD_HOLDUP_MS`、`ND_BROWNOUT_MAX_WRITE_MS(...) <= BOARD_HOLDUP_MS / 2` 静态断言与 board 页参数 |
| f | 总线模式 | UART/IIC/SPI 模式默认值与数值、通道/ring/timeout/DMA 参数、EEPROM/Flash/ESAM/RN8209 回调集合与初始化调用 |
| g | 受控复制结构 | `board/` 直接子项集合 `structure.board_files`；拒绝目录/文件 symlink、跨 target `#include` 与共享驱动 include |

当前基线 `tools/checks/board_contract_baseline.json`：**59 条 shared facts**（38 条引脚 + 21 条非引脚）、**15 条 intentional diffs**、**38 条 pins**、**39/39 board files**。IDIS `board/` 是 38 个 `.c/.h` 加 `CMakeLists.txt`，stategrid `board/` 是 39 个 `.c/.h`（含 `cpu_v85xxp_isr.c`）。

修改与检查：

- 只允许常规文件副本；board 目录和文件禁止 symlink、跨 target include、共享驱动 include 及禁用抽象 token。
- 相同行为双边必须一致；单边变化报 `unregistered intentional diff`，双边同步变化报 `contract value drift`。新增或改变有意差异时更新 baseline 的 `intentional_diffs`（含 `key`、`dimension`、`idis`/`stategrid` 精确值、`reason`、`invariant`）并同步 [Domain vs Target 边界台账](../../../docs/design/domain-target-boundary.md) 第 9 节。
- 增删 board 文件登记 `structure.board_files` intentional diff，并重新评估 D5 文件集。
- 当前共享事实包含 EEPROM 容量 `65535`、页宽 `128`、Flash `4194304 B / 4096 B`、`BOARD_HOLDUP_MS = 20 ms` 下 `max_write_ms = 6 ms` 的静态断言；`meter_config.h` 的 5 ms 宏只用于静态断言，board 驱动当前未设置 `page_write_ms`，实际使用 driver 默认 3 ms，差异与完整掉电保存窗口见 [运行预算](../../../docs/design/timing-budget.md)。

```sh
python3 tools/checks/check_board_contract_drift.py --self-check
python3 tools/checks/check_board_contract_drift.py
```

## 6. 资源余量

State Grid 是双协议 legacy 兼容样板，资源余量非常薄，任何代码或常量增长都必须先减重或做预算决策。

| 指标 | 当前值 | 上限 / 余量 |
| --- | ---: | --- |
| ROM load span | 191,652 B | raw limit `191,524 B` + `128 B` LTO tolerance = 191,652 B，当前有效上限余量 **0 B** |
| ROM 距 W0-02 原上限 | 191,652 B | W0-02 原上限 191,736 B，余 **84 B** |
| static RAM | 24,800 B | RAM 总量 32,768 B |
| worst-case stack (`.ci`) | 1,412 B | 包含 32 B 中断帧 |
| RAM + stack | 26,212 B | ENDSTATE 80% 上限 26,214 B，余 **2 B**（80.0%） |

- **100 KiB 预算说明。** 项目通用红线是 100 KiB（102,400 B），当前 State Grid ROM 191,652 B 超出自有预算约束；`status.json` G4 将 `ADR-0008 State Grid dual-protocol floor` 标为 `deferred`，RAM closure 已完成（`ram_target_deferred` 已退役），ROM tier 按 Path 1 等待 W5-02 操作决策。不要在本目录以“接近 100 KiB”为前提描述 State Grid；任何向 100 KiB 收敛的改动必须单独做预算/ADR 决策。
- **禁止静默升高。** `tools/elf_budgets.toml` 的 `stategrid_gnu_linkcheck` 条目与 `product.toml` 的 `[budgets.stategrid_gnu_linkcheck]` 必须一致；`tools/check_elf_budgets.py` 与 `check:status-report-budgets` 会拒绝漂移。预算重钉流程见 [排查并重钉 ROM/RAM/栈预算](../../../docs/guides/how-to-update-budgets-and-status.md)。
- **间接调用与栈。** 当前 `unresolved_indirect_calls` 为 123；`.su/.ci` 调用图与最坏栈必须随构建保留，不能靠关闭分析侧车降低数字。

## 7. 收口与证据边界

提交前按冻结边界收口：

```sh
python3 tools/checks/check_legacy_compat.py
bash tools/checks/check-persistence.sh
python3 tools/checks/check_domain_target_drift.py
python3 tools/checks/check_board_contract_drift.py
python3 tools/checks/check_mutable_globals.py
python3 tools/checks/check_acceptance_matrix.py --strict --quiet
python3 tools/check_elf_budgets.py --build-root build --only stategrid_gnu_linkcheck
```

- `status.json` G2 记录 `stategrid_single acceptance 129/129` 与 `check_legacy_compat.py` 证据；本文矩阵数值以当前 `docs/firmware-acceptance-matrix.md` 的 169 行（139 A / 30 X）为准。
- G3/G4 的证据与边界见 [样板工程测试报告](../../../docs/sdk/sample-projects-test-report.md)：State Grid 698 验收使用 host ESAM 孪生 `tests/sim/sim_esam.c`，真机 ESAM 与 HIL 时序未验证；G5 全部项保持 `pending_hil`，硬件 HIL 未执行。
- 禁止修改 `tools/checks/domain_target_drift_baseline.txt` 的文件集合或逻辑行上限来绕过 D2；禁止破坏 D5 baseline 的共享事实来迁就单边修改。
