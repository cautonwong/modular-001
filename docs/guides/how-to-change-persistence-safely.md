# 安全演进持久化布局与掉电恢复

适用：修改 IDIS 或 State Grid 的 Flash/EEPROM 布局、记录格式、快照/日志或掉电保存路径。持久化背景见 [energy-pulse-store.md](../design/energy-pulse-store.md) 与 [record-retrieval.md](../design/record-retrieval.md)。任何持久化变更先确认旧镜像仍可读或明确拒绝覆盖。

## 1. 先核对固定契约

### IDIS

- SPI Flash profile 区：`components/profiles/idis_pack3/cosem/nd_idis_profile_table.c` 与其原生 C11 表 `components/profiles/idis_pack3/cosem/generated/nd_idis_profile_table.inc` 当前 `layout_version: 4`，22 个 profile。固定参数：`sector_bytes: 4096`，`slot_bytes: 128`，`flash_budget_bytes: 655360`，`release_marker_offset: 0x9F000`，`release_marker_bytes: 4096`，`max_captures_per_profile: 12`。
- 每个 profile 的 `flash_offset` 与 pre-v4 `legacy_base_offset` 是固定契约。`capacity_envelope` 由 `((region_bytes / sector_bytes) - 1) * 32` 计算。`capacity` 只能在 `1..capacity_envelope` 内调整，capture 数只能在 `1..max_captures_per_profile` 内调整。22 个 profile 的最后 region 末尾是 `0x9B000`，到 release marker `0x9F000` 之间保留 16 KiB。表内 OBIS 一律引用 `components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h` 的符号常量。
- release marker 占 `0x9F000` 起 4 KiB。代码常量在 `components/profiles/idis_pack3/cosem/nd_idis_profiles.h`，`_Static_assert` 在 `nd_idis_profile_table.c` 与 `nd_idis_profile_table.h` 中锁定 region 不越过 marker。
- EEPROM 固定地址在 `components/profiles/idis_pack3/cosem/nd_idis_calibration.h`、`nd_idis_energy_store.h` 与 `targets/metering/idis_single/app/wiring_state.h` 中由 `_Static_assert` 或枚举钉住：`NDRG` 外部注册表 `0xD800`（头 8 B、最多 360 条每项 8 B、尾 2 B，尾部不得越过 `0xE400`），calibration `0xE400` 16 B 记录（legacy `0xE000` 仅作迁移来源），energy `0xE800` 与 `0xEC00` 两个相邻 1 KiB slot，brownout `EEPROM_BROWNOUT_A=0xF000` 与 `EEPROM_BROWNOUT_B=0xF080`。
- Brownout delta 固定 128 B。`domains/common/brownout_delta.h` 的 `_Static_assert` 锁定字段偏移：`gen_seq` 4，`fwd_pulses` 8，`rev_pulses` 34，`flags` 60，`power_ts_lo` 68，`tail_rsv` 76，`crc32` 124。`ND_BROWNOUT_MAX_WRITE_MS` 使用 `BOARD_EEPROM_PAGE_WRITE_MS` 与 `BOARD_EEPROM_PAGE_BYTES`，`meter_config.h` 断言不超过 `BOARD_HOLDUP_MS / 2`。布局变动必须同步 `test_brownout_delta` 与 CRC 覆盖。
- IDIS 另外使用 Flash journal `FLASH_ENERGY_JOURNAL=0xA0000` 16 KiB 与 EEPROM base slots `0xE800/0xEC00`。修改这些值同步 `wiring_state.h` 与 board contract。

### State Grid

- EEPROM 容量 `0xFFFF`，页宽 128 B。Flash 是 4 MiB，sector 为 4096 B，常量在 `targets/metering/stategrid_single/board/board_flash.h`。资源区、snapshot 与旧镜像的偏移由 `targets/metering/stategrid_single/app/wiring/wiring_storage.c` 的注册调用决定。Flash 侧 `mbase_block_event_flash1`、`mbase_block_event_flash2` 与 `public_block_flash` 的长度同样受 D5 baseline 的 `storage.region_map` 约束。EEPROM high-water 当前为 `0xAF0A`，snapshot 区从 `0xC000` 开始，二者之间保留 4,342 B。启动 guard 在 `energy_region_free` 中检查 `eeprom_used >= 0xC000` 会拒绝启动。
- 能量 snapshot 是 `0xC000` 起的两个 188 B slot，每个 slot 为 172 B blob + 12 B header + 4 B CRC。旧 172 B 记录在 `0x450A + 3 = 0x450D`。`wiring_storage.c` 断言 `persistent_addr + 3u == STG_ENERGY_LEGACY_RECORD_OFFSET`，旧记录常量与结构在 `targets/metering/stategrid_single/app/metering_energy_adapter.h` 与 `components/profiles/stategrid_single/persistence/legacy_energy_record.h`。
- 旧记录的 172 B golden 与字段偏移由原生 C11 `components/profiles/stategrid_single/object/generated/nd_persist_layout.h` 中的 `_Static_assert` 与 `nd_persist_legacy_energy_golden` 锁定。修改 State Grid 持久化字段时同步 `nd_persist_layout.h`、`nd_persist_migrate.c`、`legacy_energy_record.h` 与 `test_legacy_energy_codec`，不要改已有字段偏移或 golden 的含义；`tools/checks/check_legacy_compat.py` 会逐字节比对 C golden 与 `legacy_compat/legacy_energy.bin`。
- 迁移镜像保留旧固件规则：`ec_save_success == 0x5AA5` 时 `0x450A+3` 的 EC1 是权威来源。标志清后优先 `parameter_1` 的 EC2 双备份，EC2 无效再回退 EC1。不要改旧记录字段顺序或填充。D5 contract checker 会捕获 board/EEPROM 几何与 region map 漂移。State Grid 页写等待仍走 driver 默认 3 ms，`meter_config.h` 的 5 ms 宏只用于静态断言约束，差异见 `docs/design/timing-budget.md`。

## 2. 固定 envelope 内调整与 bump layout_version

### 固定 `layout_version: 4` 内允许的调整

在 `components/profiles/idis_pack3/cosem/generated/nd_idis_profile_table.inc` 中只调整 `capacity`、`captures`、`capture_period` 等 envelope 内字段时，保持 `base_offset` 与 `legacy_base_offset` 原值，且不要提升 `layout_version`。捕获对象必须引用 `nd_idis_ids.h` 的规范 `ND_OBIS_*` 常量；`test_idis_profile_table` 与 `test_schema_generated` 的 C 不变量测试会检查 22 个 profile 的冻结地址、sector 对齐、region 不重叠、不越过 release marker、capture 数与规范 OBIS 覆盖。

修改后运行：

```sh
ctest --test-dir build/ci-host -R '^(test_idis_profile_table|test_idis_order_overlay|test_schema_generated)$' --output-on-failure
```

第一项验证生产表不变量与冻结 golden，第二项用 `-I tests/fixtures/idis_order_overlay` 纯 C 合成第二订单表覆盖真实类源码编译运行，证明改订单表不改任何类 `.c`，且不依赖 YAML 或 Python 生成器。如有 profile/capture 变化，同步更新 `test_idis_profile_table.c` 的冻结 golden 期望与 `test_schema_generated.c` 的持久化 golden，并保留 `_Static_assert` 的 22 profile 与 marker 边界断言。

### 允许 bump `layout_version` 时

新增 profile、移动 `flash_offset`、改变容量 envelope 或改变持久化记录布局时，必须 bump `layout_version` 并给出迁移策略。固定 envelope 内的小改动不要 bump。

1. 提升 `components/profiles/idis_pack3/cosem/nd_idis_profile_table.c` 的 `_Static_assert(ND_IDIS_PROFILE_GEN_LAYOUT_VERSION == 4u)` 与 `nd_idis_profile_table.inc` 中的 layout version 常量，并实现迁移逻辑。表继续携带 `legacy_base_offsets[]`，迁移期间必须保留 pre-v4 或上一版的旧基址，不能覆盖旧镜像。
2. 保持 release marker `0x9F000` 与 640 KiB Flash 预算不变。在 C 单元测试中检查所有新 region 不重叠、sector 对齐、region 末尾在 marker 之前、`capacity` 不超过 `capacity_envelope`。
3. 更新 `nd_idis_profile_table.c` 与 `nd_idis_profile_table.h` 的静态断言及迁移逻辑。
4. 在迁移路径上验证 legacy probe 与 hold 判据。`nd_idis_profile_table_init` 遇到 `ND_PROFILE_STORE_LEGACY_IMAGE` 且 `reset_legacy == 0` 或 `release_pending` 非零时，必须保留旧镜像并 hold 全部 store。`nd_idis_profile_table_boot` 以 `reset_legacy = 0` 启动。`nd_idis_profiles_legacy_held` 必须返回 hold 状态。release marker 中任何 ACTIVE 记录必须优先 hold 全部 store，并压住自动 reset。
5. release 流程先写 ACTIVE marker，再 reset 全部 22 个 ring，全部成功后擦除 marker。失败重试继续追加 ACTIVE 并保持 hold。启动扫描读错误必须 fail closed 返回 `-1`，不能把读错误判为空 store。
6. 运行 `test_idis_profile_table`、`test_profile_store`、`test_idis_profile_path`、`test_profile_power_loss`、`test_idis_profile_window`、`test_idis_order_overlay` 与全量 CI，确认旧镜像探测、hold、release 跨重启与 torn marker 行为。

State Grid 旧布局由 `components/profiles/stategrid_single/object/generated/nd_persist_layout.h` 的版本常量、`nd_persist_migrate.c` 与 172 B golden 固定，不使用 IDIS 的 `flash_layout.layout_version` 字段。修改 `wiring_storage.c`、`metering_energy_adapter.h`、`legacy_energy_record.h` 或 `nd_persist_layout.h` 时，保留 `0x450A+3`、snapshot `0xC000` 两 slot、legacy guard 与旧记录 172 B 格式。同步更新 `tools/checks/board_contract_baseline.json` 的 `storage.region_map` intentional diff 与 `docs/design/domain-target-boundary.md` 第 9 节。旧记录字段禁止重排，`legacy_energy_record.h` 的 offset 与 172 B 断言必须保留。发生不兼容布局变化时，新增持久化版本常量与旧版本 golden 及迁移路径，不能覆盖旧版本含义。

## 3. 必跑回归清单

先构建 host 测试目标：

```sh
cmake -S tests -B build/ci-host -G Ninja
cmake --build build/ci-host
```

必跑分组：

- Golden：`test_idis_profile_table`（`test_generated_profile_table_matches_frozen_golden`），`test_profile_store`（4 个 golden 用例，含 `test_v3_golden_is_held_as_a_legacy_image`），`test_legacy_energy_codec`（`test_sealed_record_matches_the_legacy_golden` 与 `test_literal_golden_decodes`），`test_schema_generated`。
- Power loss：`test_profile_power_loss`、`test_idis_energy_store`、`test_brownout_delta`、`test_energy_snapshot_adoption`、`test_metering_energy_power_cut`、`test_legacy_energy_store`。
- Wear：`test_profile_wear`、`test_pulse_store_wear`。
- Crash：`test_pulse_store_crash`、`test_profile_power_loss` 的 torn 用例，以及 `tests/fuzz/fuzz_recovery.c` 的 fuzz 目标。
- 旧布局探针：`./tools/checks/check-persistence.sh`。预期打印 `persistence offsets unchanged (size 1368, persistent 849, active_p 852)`，脚本同时校验 `active_n 904`。

一次运行上述持久化相关单测：

```sh
ctest --test-dir build/ci-host -R '^(test_idis_profile_table|test_profile_store|test_profile_power_loss|test_profile_wear|test_idis_profile_path|test_idis_profile_window|test_idis_calibration|test_idis_registry|test_idis_energy_store|test_idis_energy_commit|test_brownout_delta|test_pulse_store_crash|test_pulse_store_wear|test_pulse_store_snapshot|test_energy_snapshot_adoption|test_legacy_energy_codec|test_legacy_energy_store|test_file_persistence|test_metering_energy_power_cut|test_schema_generated)$' --output-on-failure
```

再运行持久化专用门禁：

```sh
./tools/checks/check-persistence.sh
ctest --test-dir build/ci-host -R '^(test_idis_order_overlay|test_sg698_order_overlay)$' --output-on-failure
python3 tools/checks/check_board_contract_drift.py
python3 tools/checks/check_domain_target_drift.py
FUZZ_BUILD_DIR=<fuzz-build-dir> ./tools/checks/check_fuzz.sh --runs 1000
```

修改了测试文件或验收矩阵时，按 [how-to-add-tests-acceptance-and-formal.md](how-to-add-tests-acceptance-and-formal.md) 第 3 节递增 evidence revision 并运行 `python3 tools/checks/check_evidence_stale.py --write`。最后运行 `./ci.sh` 并确认 `check-persistence.sh`、两个纯 C order overlay 测试、预算门禁与 `status.json --verify` 全部通过。
