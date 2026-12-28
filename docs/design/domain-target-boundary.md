# Domain vs Target 边界台账（D1）

- D1 基线 HEAD：`972d0b13`；D6 收口基线 HEAD：`30e27fa3`（D6 文档收口提交在其上）；采样日期：2026-12-17。
- 范围：`targets/metering/stategrid_single`、`targets/metering/idis_single`、`components/profiles/stategrid_single`、`components/profiles/idis_pack3` 四棵树内全部 `.c` / `.h`；D1 阶段不改变代码、预算、测试和构建脚本（后续 D2–D5 实际变更见第 6–9 节，D6 收口汇总见第 10 节）。
- 本轮已确认原则：不加统一 infra 驱动层/`device_ops`/驱动注册表/bus 抽象；`components/profiles/{stategrid_single,idis_pack3}` 保留为产品 profile 组件，不启动迁移；stategrid 遗留目录禁止新增文件或增长，只允许删除与重写瘦身（单调上限门禁见第 6 节）；不新增可变全局或 `mutable_globals_exceptions`，且必须保持持久化字节兼容。
- 词表：`keep`（源留原 owner，正常维护但受门禁约束）、`freeze`（stategrid legacy target-owned 冻结目录）、`extract`（D3 从 target 抽纯业务规则到 `domains/`）、`controlled-copy`（两 target 各自保有 board 文件，按 D5 契约检查漂移）。

## 1. 依赖规则（逐行引用）

- `R-C`（components profile）：只可 include `domains/*`、`components/*` 和本 profile 头文件；禁止 `targets/*`、`infra/soc/*`、OS 头；端口由消费者定义；本轮 profiles 留在 `components/profiles/`，不迁 domains。
- `R-T`（target runtime/board）：只可 include `domains/*`、`components/*`、`infra/*` 和本 target 内头文件；禁止引用其他 target；board 只通过本 target 的 pins/driver/board_state；禁止统一 `device_ops`/驱动注册表/bus 抽象；新增状态进组合根静态不透明实例，不新增可变全局或 exception。
- `R-TF`（stategrid 遗留 target 目录）：依赖方向同 `R-T`；禁止新增遗留文件或增长总逻辑行，允许整文件删除与重写瘦身；必要修改必须保持持久化字节兼容并由单调上限门禁复核。
- `R-TG`（generated）：遵循所属 plane 规则；由 schema/generator 生成，禁止手改；由 `check_protocol_size.py`、`hx schema verify`、`test_schema_generated.c`/`test_param_table_check.c` 把关。
- `R-B`（board controlled-copy）：依赖方向同 `R-T`；两计量 target 的同名 board 文件是受控副本，不共享驱动框架；D5 用静态/契约漂移检查覆盖引脚、时钟、存储布局、启动行为、EEPROM 页参数和总线模式，并输出 intentional-diff 清单。
- `R-TT`（target tests）：仅测试构建，不进入产品固件源；可调用被测 target/profile/domain 接口；由 `tools/module_test_owners.txt` 登记测试归属；替身不得进入产品源。


## 2. stategrid 冻结 legacy target-owned 目录与第 1 步允许项

冻结目录清单（位于 `targets/metering/stategrid_single/`，与已确认基线一致）：

`protocol645/`、`protocol698/`、`app/apps/`、`app/events/`、`app/freeze/`、`app/metering/`、`app/protocol/`、`app/tariff/`、`app/adapters/`、`security/`、`tools/`。

冻结规则：

1. 禁止新增协议/业务功能、顺手重构或扩大依赖；文件集合与逻辑行数不得增长。
2. 任何必要修改必须遵守 D2 单调上限规则（当前文件集必须是基线子集、总文件数与总逻辑行不得超过基线；不得破坏持久化字节兼容）。
3. `ctl_11_read03.c` 仍在冻结目录内，但已被 `tools/module_excludes.txt` 标为 `not-in-shipping-image`，不在当前产品链接源中。
4. 未列入冻结清单的 stategrid target 目录（`app/` 根、`app/display/`、`app/wiring/`、`board/`、`firmware/gnu/`、`tests/unit/`、`upgrade/`）按表中 `keep`/`controlled-copy`/`R-TT` 管理，不属于可自由扩 scope 的协议业务区。
5. 第 1 步已允许的运行时/存储/电源修复范围仅指运行时状态机、掉电保存/恢复、存储所有权与看门狗相关、逐项记录的修复；本 D1 基线的冻结目录没有第 1 步修改（第 1 步 stategrid 落盘只有 `docs/design/timing-budget.md` 与 `board/meter_config.h` 注释，后者不在冻结目录）。后续若在冻结目录做此类修复，仍按逐项记录或 allowlist 处理。

## 3. 基线指标（当前树；D1 基线在 972d0b13 采样，D3/D4、Phase 0/1/2 与 State Grid 对象表切片后更新 LOC；D5/D6 未改四树源码）

### 3.1 四棵树文件数、LOC、可变全局与测试

| 树 | `.c/.h` 文件数 | LOC（`wc -l`/换行数） | mutable globals（entries / files） | 树内 `test_*.c` |
| --- | ---: | ---: | ---: | ---: |
| `targets/metering/stategrid_single` | 205 | 44,286 | 2 / 1 | 17 |
| `targets/metering/idis_single` | 95 | 17,112 | 9 / 2 | 40 |
| `components/profiles/stategrid_single` | 59 | 11,512 | 0 / 0 | 0 |
| `components/profiles/idis_pack3` | 88 | 14,926 | 0 / 0 | 0 |
| **合计** | **447** | **87,836** | **11 / 3** | **57** |

- LOC 口径：每个文件计换行符数（等价 `find ... -name '*.c' -o -name '*.h' -print0 | xargs -0 wc -l`，含空行与注释）；不是去注释逻辑行。
- 四棵 profile 树 `components/profiles/*` 的 mutable globals 为 0；四棵树合计 11 条 / 3 个文件（全部在计量 target），无 header 条目。
- 全仓基线对照（`tools/mutable_globals_baseline.txt` + `python3 tools/checks/check_mutable_globals.py`）：86 entries / 38 files / 28 in headers（D4 两批后）；`mutable_globals_exceptions.txt` 中无计量 tree 条目，D1 不新增 exception。
- 测试基线：全仓 `test_*.c` 共 186（`tests/unit` 129 + idis target 40 + stategrid target 17）；host ctest 188（186 unit + 2 sim），strict ASan/UBSan 186，IDIS 验收 17/17；stategrid 验收矩阵 169 行（A=139、X=30、143 个 `@case`）。

### 3.2 mutable globals 逐文件基线（D4 输入，D4 两批后 11 条）

| 文件 | 条数 | 符号@行 |
| --- | ---: | --- |
| `targets/metering/idis_single/app/entry_freertos.c` | 8 | `app_stack`@28, `app_tcb`@29, `worker_stack`@30, `worker_tcb`@31, `idle_stack`@32, `idle_tcb`@33, `save_queue_buffer`@34, `save_done_buffer`@35 |
| `targets/metering/idis_single/app/wiring_state.c` | 1 | `g_idis_storage_state`@5 |
| `targets/metering/stategrid_single/app/stategrid_meter_entry.c` | 2 | `nd_memory`@559, `stategrid_board`@561 |

### 3.3 包络来源与当前值

- 预算/包络来源文件：`targets/metering/idis_single/product.toml`（`[budgets.*]`）、`targets/metering/stategrid_single/product.toml`（`[budgets.*]`）、`tools/elf_budgets.toml`、`tools/generate_status_report.py`、`status.json`、`docs/ROADMAP.md`；量测工具 `tools/check_elf_budgets.py`、`tools/checks/check_idis_firmware.py`、`tools/checks/check-firmware-link.py`。
- IDIS 实测/有效 ROM 上限（含 128 B LTO tolerance）：裸机 POLL `88,352 B`、裸机 IRQ `88,704 B`、FreeRTOS POLL `93,112 B`、FreeRTOS IRQ `94,832 B`；对应 raw limit `88,224 / 88,576 / 92,984 / 94,704 B`。RAM+stack：`41,900 / 43,444 / 47,968 / 50,520 B`；最紧余量 `7,568 B`（距 `102,400 B` 硬上限）。
- stategrid GNU link-check：ROM load span `140,399 B`（limit `140,271 B` + `128 B` tolerance，0 B 余量；仍在 W0-02 原 191,736 B 上限内，余 51,337 B）；静态 RAM `24,176 B`，最坏栈 `1,272 B`，RAM+stack `25,448 B`（77.7%，距 26,214 B ENDSTATE 上限 766 B）。
- 状态绑定：`status.json` 的 `elf_budgets_sha256` 由 18 镜像 `tools/check_elf_budgets.py --build-root ... --json` 生成并 `generate_status_report.py --verify` 校验；D1 基线阶段不改这些文件，D3/D4 与 Phase 0/1/2 已按实测预算重新绑定更新 `status.json`/ELF budgets（只降不升），D5/D6 未改预算，当前值见本段与第 10 节。

### 3.4 采样命令（可直接复跑）

```sh
cd "$(git rev-parse --show-toplevel)"
# 1) 文件清单 + LOC（按目录）；输出与本台账第 4 节核对
python3 - <<'PY'
from pathlib import Path
trees = [
  "targets/metering/stategrid_single",
  "targets/metering/idis_single",
  "components/profiles/stategrid_single",
  "components/profiles/idis_pack3",
]
for t in trees:
    files = sorted(p for p in Path(t).rglob("*") if p.suffix in (".c", ".h"))
    loc = sum(p.read_text(errors="replace").count("\n") for p in files)
    print(t, len(files), loc)
PY
# 2) 可变全局逐文件/逐树
python3 - <<'PY'
from pathlib import Path
trees = ["targets/metering/stategrid_single", "targets/metering/idis_single",
         "components/profiles/stategrid_single", "components/profiles/idis_pack3"]
rows = [l.split() for l in Path("tools/mutable_globals_baseline.txt").read_text().splitlines()
        if l.strip() and not l.startswith("#")]
for t in trees:
    sub = [r for r in rows if r[0].startswith(t + "/")]
    print(t, "entries", len(sub), "files", len({r[0] for r in sub}))
PY
# 3) 测试计数
find . -name 'test_*.c' -not -path './build/*' | wc -l
find targets/metering/idis_single -name 'test_*.c' | wc -l
find targets/metering/stategrid_single -name 'test_*.c' | wc -l
# 4) 门禁复核（不产生代码/预算改动）
python3 tools/check_doc_evidence.py
python3 tools/checks/check_mutable_globals.py
python3 tools/checks/check_modules.py
```

第 4 节文件台账覆盖检查命令：

```sh
python3 - <<'PY'
from pathlib import Path
trees = [
  "targets/metering/stategrid_single",
  "targets/metering/idis_single",
  "components/profiles/stategrid_single",
  "components/profiles/idis_pack3",
]
expected = sorted(str(p) for t in trees for p in Path(t).rglob("*")
                  if p.suffix in (".c", ".h"))
doc = Path("docs/design/domain-target-boundary.md").read_text()
block = doc.split("<!-- D1_FILE_TABLE_" + "START -->", 1)[1].split("<!-- D1_FILE_TABLE_" + "END -->", 1)[0]
listed = []
for line in block.splitlines():
    if not line.startswith("| `"):
        continue
    cells = [c.strip() for c in line.strip().strip("|").split("|")]
    base = cells[0].strip("`")
    for name in cells[1].split(","):
        name = name.strip().strip("`")
        if name:
            listed.append(f"{base}/{name}")
missing = sorted(set(expected) - set(listed))
extra = sorted(set(listed) - set(expected))
print(f"expected={len(expected)} listed={len(listed)} unique={len(set(listed))} missing={len(missing)} extra={len(extra)} duplicates={len(listed)-len(set(listed))}")
assert not missing and not extra and len(listed) == len(expected)
PY
```

## 4. 文件级台账（四棵树 100% 覆盖）

列说明：`文件清单` 为目录内全部 `.c/.h`；`files / LOC` 为该行文件数与换行数；`plane` 为四平面或测试平面；`owner` 为 `module.cmake` / `product.toml` 的 unit 或 `module_test_owners.txt` 归属；处置与依赖规则见第 1、2 节。

<!-- D1_FILE_TABLE_START -->

### 4.1 `targets/metering/stategrid_single`（205 files / 44,286 LOC）

| 目录 | 文件清单 | files / LOC | plane | owner | 处置 | 依赖规则 | 测试归属 |
| --- | --- | ---: | --- | --- | --- | --- | --- |
| `targets/metering/stategrid_single/app` | app_core.c, app_core.h, app_entry.h, backlight_adapter.c, channels.h, display.c, display_control_adapter.c, display_control_adapter.h, display_data_adapter.c, dl698_parameter_adapter.c, dl698_report_adapter.c, driver_entry.c, driver_entry.h, esam_status_adapter.c, event_data_adapter.c, freeze_data_adapter.c, iar_linker_symbols.h, key_config.h, meter_base_adapter.c, meter_status_adapter.c, metering_energy_adapter.c, metering_energy_adapter.h, metering_input_adapter.c, param_access.h, pids.h, platform_adapter.c, ram_budget.h, record_message_adapter.c, record_storage_adapter.c, relay_control_adapter.c, relay_control_adapter.h, relay_control_ui.c, relay_control_ui.h, relay_status_adapter.c, stategrid_context.c, stategrid_context.h, stategrid_meter_entry.c, storage_device.c, storage_device.h, tariff_lookup.c, tariff_lookup.h, tariff_lookup_eeprom.c, timer_adapter.c, uart_timeout.h, uart_timeout_adapter.c | 45 / 7351 | targets | target.metering.stategrid_single | keep | R-T | stategrid `tests/unit`：`test_composition_metering.c`、`test_stategrid_storage_state.c`、`test_mbase_search_counts.c`、`test_rn8209c_get.c`；stategrid acceptance |
| `targets/metering/stategrid_single/app/adapters` | fr_645_report.c | 1 / 739 | targets | target.metering.stategrid_single.adapters | freeze | R-TF | 共享 `tests/unit/test_nd645_report.c`、`test_nd645_request.c`、`test_nd698_report.c`；stategrid acceptance |
| `targets/metering/stategrid_single/app/apps` | app_meter_base_entry.c | 1 / 559 | targets | target.metering.stategrid_single.apps | freeze | R-TF | `test_power_off.c`、`test_power_failure.c`、`test_file_persistence.c`、`test_composition_metering.c` |
| `targets/metering/stategrid_single/app/display` | backlight.h, backlight_control.c, backlight_control.h, display_data_port.h | 4 / 130 | targets | target.metering.stategrid_single | keep | R-T | `tests/unit/test_display_control.c`、`test_display_data_port.c`；stategrid display acceptance |
| `targets/metering/stategrid_single/app/events` | event_engine.c, events_applications.h, gs_record_tables.h | 3 / 983 | targets | target.metering.stategrid_single.events | freeze | R-TF | `test_event_catalog.c`、`test_event_data_port.c`、`test_event_duration.c`、`test_event_log.c`、`test_cover_open.c`、`test_record_capture.c` |
| `targets/metering/stategrid_single/app/freeze` | freeze_engine.c | 1 / 430 | targets | target.metering.stategrid_single.freeze | freeze | R-TF | `test_freeze_backfill.c`、`test_freeze_data_port.c`、`test_freeze_schedule.c`、`test_freeze_sequence.c`、`test_freeze_storage.c` |
| `targets/metering/stategrid_single/app/metering` | demand_adapter.c, electrical_measurement.c, energy_engine.c, metering_applications.h, rn8209_target.h, runstatus.c, static_checksum.c | 7 / 2135 | targets | target.metering.stategrid_single.metering | freeze | R-TF | `test_metering_energy_*.c`（6 个）、`test_demand_adapter.c`、`test_demand_history.c`、`test_energy_snapshot_adoption.c`、`test_rn8209c_get.c`、`test_stategrid_rn8209_state.c` |
| `targets/metering/stategrid_single/app/protocol` | dl645_object_port.c, dl645_object_port.h, dl698_connect_security_port.c, dl698_connect_security_port.h, dl698_mapper_compat.c, dl698_mapper_compat.h, dl698_object_port.c, dl698_object_port.h, dl698_record_port.c, dl698_record_port.h, dl698_report_list_state.c, dl698_report_list_state.h, dl698_report_policy.c, dl698_report_policy.h, dl698_report_port.c, dl698_report_retry.c, dl698_report_retry.h, dl698_security_port.c, dl698_security_port.h, security_mode_map.c, security_mode_map.h | 21 / 3011 | targets | target.metering.stategrid_single | freeze | R-TF | `test_dl645_object_port_root.c`、`test_dl698_*.c`、`test_nd698_*.c`、`test_report_policy.c`、`test_report_retry.c`、`test_security_*.c` |
| `targets/metering/stategrid_single/app/tariff` | tariff_engine.c | 1 / 202 | targets | target.metering.stategrid_single.tariff | freeze | R-TF | `test_tariff.c`、`test_tariff_lookup.c`、`test_tariff_validate.c`、`test_tariff_check_645.c` |
| `targets/metering/stategrid_single/app/wiring` | wiring_comm.c, wiring_metering.c, wiring_power.c, wiring_stategrid.h, wiring_storage.c | 5 / 522 | targets | target.metering.stategrid_single | keep | R-T | `test_composition_metering.c`、`test_metering_energy_*.c`、`test_stategrid_storage_state.c`、`test_power_timebase.c`、`test_power_off.c`、`test_power_failure.c` |
| `targets/metering/stategrid_single/board` | board_eeprom.c, board_eeprom.h, board_esam.c, board_esam.h, board_flash.c, board_flash.h, board_io.c, board_io.h, board_rn8209.c, board_rn8209.h, board_state.h, board_transport.c, board_transport.h, board_transport_soc.c, cpu_v85xxp_isr.c, esam_pins.c, esam_pins.h, iic_driver.c, iic_driver.h, iic_pins.c, iic_pins.h, meter_config.h, meter_status.h, pin_ops.h, relay.c, relay_config.h, relay_pins.c, relay_pins.h, rn8209_pins.c, rn8209_pins.h, spi_driver.c, spi_driver.h, spi_pins.c, spi_pins.h, time_link_instance.h, uart_driver.c, uart_driver.h, uart_pins.c, uart_pins.h | 39 / 3398 | targets | platform.stategrid_board | controlled-copy | R-B | `test_stategrid_storage_state.c`、`test_stategrid_esam_state.c`、`test_stategrid_rn8209_state.c`、`test_rn8209c_get.c`、`tests/unit/test_eeprom.c`、`test_nor_flash.c`、`test_board_transport.c`；D5 契约 |
| `targets/metering/stategrid_single/firmware/gnu` | link_stubs.c, startup.c | 2 / 67 | targets | target.metering.stategrid_single.firmware | keep | R-T | 构建/链接 lane `tools/checks/check-firmware-link.py`；stategrid boot acceptance（无独立单测文件） |
| `targets/metering/stategrid_single/protocol645` | 645id_table.c, 645id_table.h, ctl_01_.c, ctl_03_SafeAuthen.c, ctl_03_SafeAuthen.h, ctl_04_.c, ctl_11_read00.c, ctl_11_read02.c, ctl_11_read03.c, ctl_11_read05.c, ctl_11_record.h, ctl_11_rsd_info.h, ctl_14_check.c, ctl_14_write.c, ctl_1f_other.c, ctl_61_ft.c, ctl_other.c, ctl_other.h, dl645_policy.c, dl645_policy.h, dl645_read.c, dl645_read.h, upgrade_645_97.c, upgrade_645_97.h | 24 / 8770 | targets | target.metering.stategrid_single.protocol645 | freeze | R-TF | `test_nd645_*.c`、`test_dl645_object_port_root.c`、`test_tariff_check_645.c`；注意 `ctl_11_read03.c` 被 `tools/module_excludes.txt` 标为 `not-in-shipping-image` |
| `targets/metering/stategrid_single/protocol698` | event_oad_view.c, event_oad_view.h, factory_cfg.c, nd698_core.c, nd698_core.h, record_capture_view.c, record_capture_view.h, resource_map.h | 8 / 3294 | targets | target.metering.stategrid_single.protocol698 | freeze | R-TF | `test_nd698_*.c`、`test_dl698_*.c`、`test_multi_link_interleaved.c`、`test_axdr_698_len.c`、`test_nd698_axdr_codec.c` |
| `targets/metering/stategrid_single/protocol698/map_698_action` | action_2_Variable.c, action_3_Event.c, action_4_Parameter.c, action_5_Frozen.c, action_8_Control.c, action_f_Other.c | 6 / 2775 | targets | target.metering.stategrid_single.protocol698 | freeze | R-TF | `test_nd698_*.c`、`test_dl698_*.c`、`test_multi_link_interleaved.c`、`test_param_table_check.c` |
| `targets/metering/stategrid_single/protocol698/map_698_get` | get_3_Event.c, get_4_Parameter.c, get_f_Other.c | 3 / 1481 | targets | target.metering.stategrid_single.protocol698 | freeze | R-TF | `test_nd698_*.c`、`test_dl698_*.c`、`test_schema_generated.c`、`test_param_table_check.c` |
| `targets/metering/stategrid_single/protocol698/map_698_set` | set_2_Variable.c, set_3_Event.c, set_4_Parameter.c, set_5_Frozen.c, set_8_Control.c, set_f_Other.c | 6 / 2507 | targets | target.metering.stategrid_single.protocol698 | freeze | R-TF | `test_nd698_*.c`、`test_dl698_*.c`、`test_multi_link_interleaved.c`、`test_param_table_check.c` |
| `targets/metering/stategrid_single/security` | dl698_esam_port.c, dl698_esam_port.h, esam_pro.c, esam_pro.h, fr_698_esam.c | 5 / 1487 | targets | target.metering.stategrid_single.security | freeze | R-TF | `test_stategrid_esam_state.c`、`test_esam.c`、`test_esam_port_bounds.c`、`test_dl698_esam_port.c`、`test_nd698_security*.c`、`test_security_*.c` |
| `targets/metering/stategrid_single/tests/unit` | metering_energy_harness.h, test_composition_metering.c, test_file_persistence.c, test_legacy_energy_codec.c, test_legacy_energy_store.c, test_legacy_tariff_parser.c, test_mbase_search_counts.c, test_metering_energy_clear_fault.c, test_metering_energy_fault_latch.c, test_metering_energy_month_clear.c, test_metering_energy_power_cut.c, test_metering_energy_retry.c, test_metering_energy_storage_fault.c, test_rn8209c_get.c, test_stategrid_esam_state.c, test_stategrid_rn8209_state.c, test_stategrid_storage_state.c, test_tariff_lookup.c | 18 / 2605 | tests | product-metering-stategrid（module_test_owners） | keep | R-TT | 自持：17 个 `test_*.c` + `metering_energy_harness.h`；由 `targets/metering/stategrid_single/tests/acceptance/` 与 `tests/host` 组成验收/仿真 lane |
| `targets/metering/stategrid_single/tools/app_resource_tool` | resource_tool.c, resource_tool.h, test_resource.h | 3 / 1675 | targets | target.metering.stategrid_single.tools | freeze | R-TF | `test_param_table_check.c`、`test_stategrid_storage_state.c`、stategrid storage/parameter acceptance |
| `targets/metering/stategrid_single/upgrade` | upgrade.c, upgrade_info.h | 2 / 165 | targets | platform.stategrid_upgrade | keep | R-T | `test_composition_metering.c`；stategrid upgrade acceptance（无独立单测文件） |

### 4.2 `targets/metering/idis_single`（95 files / 17,112 LOC）

| 目录 | 文件清单 | files / LOC | plane | owner | 处置 | 依赖规则 | 测试归属 |
| --- | --- | ---: | --- | --- | --- | --- | --- |
| `targets/metering/idis_single/app` | FreeRTOSConfig.h, app_core.c, app_core.h, board_ports.c, board_ports.h, entry_baremetal.c, entry_freertos.c, image_stub.c, startup.c, time_link_instance.c, wiring_comm.c, wiring_idis.h, wiring_power.c, wiring_state.c, wiring_state.h, wiring_storage.c | 16 / 2000 | targets | target.metering.idis_single | keep | R-T | `tests/unit/test_idis_app_core.c`、`test_brownout_delta.c`、`test_power_timebase.c`、`test_power_failure.c`、`test_async_storage.c`；target `tests/unit/test_idis_*.c`；IDIS acceptance |
| `targets/metering/idis_single/app` | wiring_metering.c | 1 / 251 | targets | target.metering.idis_single | keep（D3 已完成纯规则下沉；本文件保留测量/存储绑定） | R-T | `tests/unit/test_brownout_delta.c`（domain 纯规则）、`test_idis_energy_pulse_rate.c`、`test_idis_energy_commit.c`、`test_idis_wiring_power.c` |
| `targets/metering/idis_single/board` | board_eeprom.c, board_eeprom.h, board_esam.c, board_esam.h, board_flash.c, board_flash.h, board_io.c, board_io.h, board_rn8209.c, board_rn8209.h, board_state.h, board_transport.c, board_transport.h, board_transport_soc.c, esam_pins.c, esam_pins.h, iic_driver.c, iic_driver.h, iic_pins.c, iic_pins.h, meter_config.h, meter_status.h, pin_ops.h, relay.c, relay_config.h, relay_pins.c, relay_pins.h, rn8209_pins.c, rn8209_pins.h, spi_driver.c, spi_driver.h, spi_pins.c, spi_pins.h, time_link_instance.h, uart_driver.c, uart_driver.h, uart_pins.c, uart_pins.h | 38 / 2799 | targets | target.metering.idis_single | controlled-copy | R-B | `tests/unit/test_idis_board_eeprom_state.c`、`test_idis_board_esam_state.c`、`test_idis_board_flash_state.c`、`test_idis_board_transport_context.c`、`test_idis_uart_descriptor.c`；共享 `test_eeprom.c`、`test_nor_flash.c`、`test_rn8209.c`、`test_board_transport.c`；D5 契约 |
| `targets/metering/idis_single/tests/unit` | test_alarm_state.c, test_event_desc.c, test_idis_access.c, test_idis_association.c, test_idis_calendar.c, test_idis_calibration.c, test_idis_clock.c, test_idis_demand.c, test_idis_disconnect.c, test_idis_dlms_wiring.c, test_idis_energy_commit.c, test_idis_energy_pulse_rate.c, test_idis_energy_store.c, test_idis_event_path.c, test_idis_extended.c, test_idis_function.c, test_idis_image.c, test_idis_limiter.c, test_idis_mbus.c, test_idis_monitor.c, test_idis_pq.c, test_idis_pq_params.c, test_idis_profile_path.c, test_idis_profile_table.c, test_idis_profile_window.c, test_idis_push.c, test_idis_register.c, test_idis_registry.c, test_idis_scheduler.c, test_idis_script_table.c, test_idis_setup.c, test_idis_single_action.c, test_idis_special_days.c, test_idis_wiring_power.c, test_profile_power_loss.c, test_profile_ring_property.c, test_profile_store.c, test_profile_store_read_count.c, test_profile_wear.c, test_sector_store_window.c | 40 / 12062 | tests | nd-profiles-idis（module_test_owners） | keep | R-TT | 自持：40 个 `test_*.c`；由 `tests/host/idis_host_main.c` 与 `targets/metering/idis_single/tests/acceptance/` 组成 host/验收 lane |

### 4.3 `components/profiles/stategrid_single`（59 files / 11,512 LOC）

| 目录 | 文件清单 | files / LOC | plane | owner | 处置 | 依赖规则 | 测试归属 |
| --- | --- | ---: | --- | --- | --- | --- | --- |
| `components/profiles/stategrid_single/include` | app_config.h, context_view.h, demand_adapter.h, display_applications.h, dl698_report_adapter.h, dl698_report_port.h, event_data_port.h, fr_645_report.h, freeze_applications.h, freeze_data_port.h, gs_record.h, message.h, meter_flags.h, meter_wire_status.h, nd_sg_generated.h, port.h, resource_blocks.h, resource_ids.h, tariff_applications.h | 19 / 1326 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-C | stategrid target tests + 共享 `test_freeze_*.c`、`test_event_*.c`、`test_display_*.c`、`test_meter_base_port.c`、`test_nd698_*.c`、`test_nd645_*.c`、`test_host_composition.c` |
| `components/profiles/stategrid_single/object` | nd_obj_capture.c, nd_obj_control.c, nd_obj_demand.c, nd_obj_energy.c, nd_obj_event.c, nd_obj_freeze.c, nd_obj_freeze.h, nd_obj_freeze_key.c, nd_obj_meter_type.c, nd_obj_meter_type.h, nd_obj_model.h, nd_obj_monitor.c, nd_obj_other.c, nd_obj_parameter.c, nd_obj_record.c, nd_obj_record.h, nd_obj_variable.c, nd_obj_variable_set.c | 18 / 4447 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-C | `test_nd698_*.c`、`test_dl645_*.c`、`test_event_*.c`、`test_freeze_*.c`、`test_parameter_store.c`、`test_param_table_check.c`、`test_schema_generated.c` |
| `components/profiles/stategrid_single/object/generated` | nd_obj_catalog_ids.h, nd_obj_dispatch.c, nd_persist_layout.h, nd_persist_migrate.c, nd_schema_compliance.h, nd_sg645_table.c | 6 / 2514 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-TG | `test_schema_generated.c`、`test_param_table_check.c`、`tools/checks/check_protocol_size.py` |
| `components/profiles/stategrid_single/object/param_generated/item` | stategrid_parameter_item_param_table.h | 1 / 818 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-TG | `test_param_table_check.c`、`test_schema_generated.c`；stategrid parameters acceptance |
| `components/profiles/stategrid_single/object/param_generated/item_1` | stategrid_parameter_item_1_param_table.h | 1 / 210 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-TG | `test_param_table_check.c`、`test_schema_generated.c`；stategrid parameters acceptance |
| `components/profiles/stategrid_single/persistence` | legacy_control_block.h, legacy_energy_codec.c, legacy_energy_codec.h, legacy_energy_layout.h, legacy_energy_record.h, legacy_energy_store.c, legacy_energy_store.h, legacy_tariff_ids.h, legacy_tariff_parser.c, legacy_tariff_parser.h, meter_base_view.h, meter_record.h | 12 / 2098 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-C | `test_legacy_energy_codec.c`、`test_legacy_energy_store.c`、`test_legacy_tariff_parser.c`、`test_file_persistence.c`、`test_energy_snapshot_adoption.c`、`test_metering_energy_*.c`、`test_pulse_store_*.c` |
| `components/profiles/stategrid_single/protocol698` | factory_cfg.h, nd698_legacy.h | 2 / 99 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-C | `test_nd698_*.c`、`test_dl698_*.c`、`test_param_table_check.c`、`test_composition_metering.c` |

### 4.4 `components/profiles/idis_pack3`（88 files / 14,926 LOC）

| 目录 | 文件清单 | files / LOC | plane | owner | 处置 | 依赖规则 | 测试归属 |
| --- | --- | ---: | --- | --- | --- | --- | --- |
| `components/profiles/idis_pack3/cosem` | nd_alarm_state.c, nd_alarm_state.h, nd_clock_port.h, nd_cosem_classes.h, nd_cosem_port.c, nd_cosem_port.h, nd_idis_average.c, nd_idis_average.h, nd_idis_calibration.c, nd_idis_calibration.h, nd_idis_capture.c, nd_idis_capture.h, nd_idis_dlms.c, nd_idis_dlms.h, nd_idis_energy_store.c, nd_idis_energy_store.h, nd_idis_event.c, nd_idis_event.h, nd_idis_event_desc.c, nd_idis_event_desc.h, nd_idis_event_map.c, nd_idis_event_map.h, nd_idis_mbus.c, nd_idis_mbus.h, nd_idis_objects.h, nd_idis_pq.c, nd_idis_pq.h, nd_idis_profile.c, nd_idis_profile.h, nd_idis_profile_table.c, nd_idis_profile_table.h, nd_idis_profiles.c, nd_idis_profiles.h, nd_idis_registry.c, nd_idis_registry.h, nd_idis_scheduler.c, nd_idis_scheduler.h, nd_measurement_port.h, nd_profile_store.c, nd_profile_store.h | 40 / 4632 | components | profiles.idis_pack3（module nd-profiles-idis） | keep | R-C | target `tests/unit/test_idis_*.c`、共享 `test_profile_*.c`、`test_pulse_store_*.c`、`test_alarm_state.c`、`test_event_desc.c`、`test_energy_set.c` |
| `components/profiles/idis_pack3/cosem/classes` | nd_ic_association.c, nd_ic_association.h, nd_ic_calendar.c, nd_ic_calendar.h, nd_ic_clock.c, nd_ic_clock.h, nd_ic_data.c, nd_ic_data.h, nd_ic_demand.c, nd_ic_demand.h, nd_ic_disconnect.c, nd_ic_disconnect.h, nd_ic_extended_register.c, nd_ic_extended_register.h, nd_ic_function_control.c, nd_ic_function_control.h, nd_ic_image_transfer.c, nd_ic_image_transfer.h, nd_ic_limiter.c, nd_ic_limiter.h, nd_ic_mbus_client.c, nd_ic_mbus_client.h, nd_ic_mbus_port_setup.c, nd_ic_mbus_port_setup.h, nd_ic_mbus_value.c, nd_ic_mbus_value.h, nd_ic_profile_generic.c, nd_ic_profile_generic.h, nd_ic_push.c, nd_ic_push.h, nd_ic_register.c, nd_ic_register.h, nd_ic_register_activation.c, nd_ic_register_activation.h, nd_ic_register_monitor.c, nd_ic_register_monitor.h, nd_ic_script_table.c, nd_ic_script_table.h, nd_ic_setup.c, nd_ic_setup.h, nd_ic_single_action.c, nd_ic_single_action.h, nd_idis_setup_table.h | 43 / 9624 | components | profiles.idis_pack3（module nd-profiles-idis） | keep | R-C | target `tests/unit/test_idis_*.c`（COSEM class 覆盖）、共享 `test_dlms_*.c`、`test_profile_generic.c`、`test_profile_status.c`、`test_axdr.c` |
| `components/profiles/idis_pack3/mapper_idis` | nd_idis_energy.c, nd_idis_energy.h, nd_idis_ids.c, nd_idis_ids.h | 4 / 383 | components | profiles.idis_pack3（module nd-profiles-idis） | keep | R-C | `test_idis_dlms_wiring.c`、`test_idis_access.c`、`test_idis_event_path.c`、`test_schema_generated.c`；IDIS acceptance |
| `components/profiles/idis_pack3/mapper_idis/generated` | nd_idis_obis_table.h | 1 / 287 | components | profiles.idis_pack3（module nd-profiles-idis） | keep | R-TG | `test_schema_generated.c`、`tools/checks/check_protocol_size.py` |

<!-- D1_FILE_TABLE_END -->

## 5. D3 / D4 / D5 出口

- **D3 纯规则下沉出口**：从 `targets/metering/idis_single/app/wiring_metering.c` 抽出 brownout delta 计数/饱和加法（以及 `brownout_count_pulse` 的槽位 fold 纯规则）到 `domains/common/brownout_delta`；target 只保留测量、pulse store、能量账与硬件存储绑定；不得引入平台/OS 头或改变持久化字节；目标文件 LOC 下降，domain 单测 + IDIS unit/acceptance/ELF 预算全部通过。D3 已完成，见第 7 节。
- **D4 可变全局清理出口**：以第 3.2 节 32 条 / 10 文件为输入，逐文件分类为“可消除”与“必要静态（RTOS 内核/任务栈/TCB 或组合根静态根存储）”；按文件小批次清理，每批 `mutable_globals_baseline` 净减少、无新增 exception、`domains/` 与 `components/` 保持 0，必要静态条目在台账逐条写理由且总数非增，全量门禁通过。D4 已完成，见第 8 节。
- **D5 板级受控复制一致性出口**：保留两 target 各自 `board/`、不共享驱动框架；新增静态/契约漂移检查（引脚、时钟、存储布局、启动行为、EEPROM `page_write_ms`/页参数、总线模式），输出 intentional-diff 清单；检查器自检负例通过；两产品构建、验收和 ELF 预算通过，且无 `board_ops` 或运行期分发。D5 已完成，见第 9 节。
- D1 阶段只落台账与可复核脚本/命令，不改代码/预算/测试；D2 冻结/漂移门禁已接入（见第 6 节），D3/D4/D5 已完成（见第 7/8/9 节），D6 汇总见第 10 节。

## 6. D2 冻结与漂移门禁（已接入）

- 工具与基线：`tools/checks/check_domain_target_drift.py` 读取单调基线 `tools/checks/domain_target_drift_baseline.txt`（`legacy_files`、`legacy_lines`、`legacy <path>` 与 `profile <path>`）；原 allowlist 已退役。CI 共享检查 lane 为 `tools/ci_matrix.py` 的 `check:domain-target-drift`，已由 `tools/checks/check_ci_registry.py` 校验注册。
- 逻辑行定义（D2 口径）：去掉 C 注释（`/*...*/`、`//...`）并拼接反斜杠续行后的非空行数；D1 表使用物理 LOC/`.c/.h` 计数，两者口径不同。当前遗留目录共 **91 个文件**（90 个 `.c/.h` + 生成的 `protocol645/generated/nd_sg645_record_table.inc`）/ **24,671 逻辑行**：

| 冻结目录（`targets/metering/stategrid_single/` 下） | 文件数 | 其中 `.c/.h` | 逻辑行数 |
| --- | ---: | ---: | ---: |
| `protocol645/` | 25 | 24 | 7,279 |
| `protocol698/`（含 `map_698_action/get/set`） | 23 | 23 | 8,039 |
| `app/apps/` | 1 | 1 | 396 |
| `app/events/` | 3 | 3 | 954 |
| `app/freeze/` | 1 | 1 | 420 |
| `app/metering/` | 7 | 7 | 1,816 |
| `app/protocol/` | 21 | 21 | 2,500 |
| `app/tariff/` | 1 | 1 | 198 |
| `app/adapters/` | 1 | 1 | 542 |
| `security/` | 5 | 5 | 1,190 |
| `tools/` | 3 | 3 | 1,337 |
| **合计** | **91** | **90** | **24,671** |

- 单调上限执行：当前遗留文件集合必须是基线 `legacy` 路径的子集（新增文件失败）；总文件数不得超过 `legacy_files`，总逻辑行不得超过 `legacy_lines`；整文件删除与重写瘦身允许，原 allowlist 机制已退役。`--ratchet-down` 在当前集合/总行数不高于基线时重写基线、去掉已删路径并收紧计数，遇新增文件或增长则拒绝且绝不升高。Profiles 规则执行：`components/profiles/stategrid_single` 与 `components/profiles/idis_pack3` 必须仍为真实目录；基线 147 个 `.c/.h`（59 + 88）必须留在原处且不得为 symlink；`domains/` 不得出现 `profiles`/`stategrid_single`/`idis_pack3`/`nd-profiles-*` 路径、profile symlink 别名或 include 重定向。
- 可变全局执行：复用 `tools/checks/check_mutable_globals.py` 的实际扫描（`names()`），四树上限 stategrid `2/1`、idis `9/2`、profiles `0/0` 与 `0/0`（entries/files）；`tools/mutable_globals_exceptions.txt` 不得出现任何计量树条目（当前 0）。
- 自检（每次运行内嵌，CI 不传 `--self-check`）：干净 fixture 通过；覆盖新增遗留文件失败、总逻辑行增长失败、同规模重写通过、合法删文件降行通过、`--ratchet-down` 收紧与拒绝增长、profile 目录迁移、`domains` profile 别名、可变全局条目/文件数增长、profile 可变全局增长和计量树 exception 条目。当前实跑：`domain-target drift self-check ok`；仓库扫描输出 `domain-target drift ok (legacy 91 files / 24671 logical lines (baseline 91 / 24671); stategrid 2/1, idis 9/2, profiles 0/0 and 0/0)`。
- 范围约束：D2 接入时未改 D3/D4/D5 代码、ELF 预算或测试语义；D3/D4/D5 现均已完成（见第 7/8/9 节）。

## 7. D3 纯规则下沉落地状态（已完成）

- 已从 `targets/metering/idis_single/app/wiring_metering.c` 删除 `brownout_count_add` / `brownout_count_pulse` 实现；新纯规则 API 位于 `domains/common/brownout_delta.h/.c`：
  - `nd_brownout_delta_count_add(uint16_t current, uint32_t add)`：饱和到 `0xFFFF`（含 `UINT32_MAX` 不 32-bit 回绕）。
  - `nd_brownout_delta_count_slot(delta, direction, slot, count)`：`direction` 为 0（FWD）/非 0（REV）；越界 slot（`>= ND_BROWNOUT_PULSE_SLOTS`）忽略并返回 0，否则按方向分槽饱和累加并返回 1。
  - `nd_brownout_delta_count_pulse(delta, direction, tariff, count)`：tariff 0（total）或 `>= ND_BROWNOUT_PULSE_SLOTS` 折到 slot 1（与 `nd_energy_pulse_tariff` 一致），再调用 slot 规则。
  - `nd_brownout_delta_merge_lanes(delta, counts[ND_BROWNOUT_DELTA_PULSE_LANES])`：按 `lane = (tariff - 1) * 2 + (reverse ? 1 : 0)` 逐 lane 合并 replay 增量并饱和累加。
- 依赖说明：`brownout_delta.h` 不 include `pulse_lane.h`/`energy.h`；虽然允许引用 domain 头，但 `check_units` 禁止 `domain.common -> domain.metering` 环（`domain.metering -> domain.common` 已经由 `demand_history.h -> calendar.h` 建立）。API 因此用 `uint8_t direction/tariff` 与固定 24 lane 参数，tariff/lane 映射在 `brownout_delta.c` 内镜像实现，并由 domain 测试对 `pulse_lane.h` 的 `nd_energy_pulse_tariff` 全 256 个 tariff 与全 24 lane 逐项交叉校验；`wiring_power.c` 用 `_Static_assert` 绑定 `ND_PULSE_LANES == ND_BROWNOUT_DELTA_PULSE_LANES`。没有引入 `components/`、`targets/`、`infra/` 或 OS 头；所有函数只操作传入 `nd_brownout_delta_t *`/参数，不访问 `idis_storage()` 或任何 target 全局；128 B 布局、字段偏移、CRC 语义未变。
- 调用方：`wiring_metering.c` 调用 `nd_brownout_delta_count_pulse(..., direction == ND_ENERGY_REVERSE ? 1u : 0u, tariff, 1u)`；`wiring_power.c` 的 `brownout_seed_live` 调用 `nd_brownout_delta_merge_lanes`，`brownout_recover` 的 energy/journal 绑定保持不变；`wiring_state.h` 删除两条 target 私有规则声明；`test_idis_wiring_power.c` 的替身改为调用 domain API，原 9 用例保留。
- LOC 变化：`wiring_metering.c` 273 → 251（-22）；`wiring_power.c` 457 → 448（-9）；`wiring_state.h` 208 → 206（-2）；`domains/common/brownout_delta.c` 130 → 181（+51）；`domains/common/brownout_delta.h` 72 → 90（+18）；`tests/unit/test_brownout_delta.c` 138 → 287（+149，新增 4 组 domain 纯规则用例）；`test_idis_wiring_power.c` 681 → 660（-21）。当时四树 447 files / 87,505 LOC（D3 当时值；D4 后当前值 447 files / 87,572 LOC，见 3.1 与第 10 节）；D2 冻结基线 91 files / 24,671 logical lines 与 profiles 147 files 未变，D2 门禁仍通过。
- 实测证据：`test_brownout_delta` 新增饱和边界、FWD/REV slot、tariff 映射与越界忽略、多次累加与 replay 合并用例；`test_idis_wiring_power` 原 9 用例通过；host ctest 188/188、strict 186/186、IDIS 验收 17/17；IDIS ROM 重新绑定 89,540 / 91,164 / 95,424 / 96,016 B（RAM+stack 41,804 / 43,348 / 47,892 / 50,444 B）；formal brownout delta 251 properties、pulse header 1863 properties，`tools/check_formal.sh --strict` 通过。D3 当时未改 D4/D5 代码；D4/D5 后续已完成（见第 8/9 节）。

## 8. D4 可变全局清理落地状态（已完成）

- 批次与数字（entries/files）：

| 时点 | IDIS | stategrid | 四树合计 | 全仓 |
| --- | ---: | ---: | ---: | ---: |
| D4 输入（D1 3.2） | 21 / 6 | 11 / 4 | 32 / 10 | 107 / 45 |
| 第 1 批（`78f7a522`，IDIS） | 9 / 2 | 11 / 4 | 20 / 6 | 95 / 41 |
| 第 2 批（`2ea7aeaa`，stategrid） | 9 / 2 | 2 / 1 | 11 / 3 | 86 / 38 |

- `domains/` 与 `components/` 保持 0；`tools/mutable_globals_exceptions.txt` 无新增计量树条目；`tools/mutable_globals_baseline.txt` 全程只有移除和行号漂移。
- D2 漂移门禁 `MUTABLE_LIMITS` 与自检 fixture 已同步为 stategrid `2/1`、idis `9/2`、profiles `0/0` and `0/0`；`protocol645/upgrade_645_97.c` 的 const 化当时通过 allowlist 登记（文件集合/逻辑行未变），该 allowlist 已在单调上限改造中退役。
- 32 → 11 逐文件变化：
  - `idis_single/app/board_ports.c`：`board_buffers` 移入既有 `nd_idis_board_state_t`（flash_sector、uart_fifo、uart_fifo_buffer），`board_ir_read` 接收 board state；1 → 0。
  - `idis_single/app/entry_baremetal.c`：`systick_ticks` 移入 `idis_power_state_t::systick_ticks`；1 → 0。
  - `idis_single/app/entry_freertos.c`：`critical_pending`/`save_queue_storage` 移入 `idis_power_state_t`；`save_queue`/`save_done` 改为由静态 queue/semaphore 存储地址派生句柄；`save_queue_buffer`/`save_done_buffer` 与六个任务栈/TCB 保留为必要 FreeRTOS 静态存储（`xTaskCreateStatic`/`xQueueCreateStatic`/`xSemaphoreCreateBinaryStatic` 要求，无 heap）；12 → 8。
  - `idis_single/app/time_link_instance.c`：`ndv_time_link_instance` 移入 `nd_idis_board_state_t::time_link`，该文件保留 `nd_idis_board_time_link()` 访问器；1 → 0。
  - `idis_single/app/wiring_state.c`：四个产品状态对象聚合为单一受限根 `idis_root_state_t`，沿用既有 `g_idis_storage_state` 符号（避免新增全局），accessors 不变；4 → 1。
  - `idis_single/board/board_esam.c`：`esam_storage`/`esam` 移入 `nd_idis_board_state_t`；2 → 0。
  - `stategrid_single/app/metering_energy_adapter.c`：`state_buffer`/`energy`/`ledger` 移入既有 `stategrid_context_t`（arena 由 `__nd_malloc` 清零），reset 通过 instance；3 → 0。
  - `stategrid_single/app/stategrid_meter_entry.c`：`link_4851`/`link_plc`/`link_ir` 移入 `stategrid_context_t::dl698_links[3]`，`ctx_645_server` 移入 `dl645_link`；`nd_memory`（RAM arena 根）与 `stategrid_board`（板级/组合根状态）保留为必要静态根；6 → 2。
  - `stategrid_single/board/cpu_v85xxp_isr.c`：`Isr_Function` 移入既有 `stategrid_board_state_t::isr_table`；1 → 0。
  - `stategrid_single/protocol645/upgrade_645_97.c`：`image_read_id_proc` 改为 `*const` 行指针表，逻辑行未增，D2 allowlist 已登记；1 → 0。
- 剩余 11 条逐条理由：
  - `entry_freertos.c` `app_stack`@28：`app_task` 的 FreeRTOS 静态任务栈（832 words），`xTaskCreateStatic` 必须持有可写静态栈。
  - `entry_freertos.c` `app_tcb`@29：`app_task` 的 `StaticTask_t` 静态 TCB。
  - `entry_freertos.c` `worker_stack`@30：`worker_task` 的静态任务栈（512 words）。
  - `entry_freertos.c` `worker_tcb`@31：`worker_task` 的 `StaticTask_t` 静态 TCB。
  - `entry_freertos.c` `idle_stack`@32：idle 任务静态栈（`configMINIMAL_STACK_SIZE`），由 `vApplicationGetIdleTaskMemory` 提供。
  - `entry_freertos.c` `idle_tcb`@33：idle 任务 `StaticTask_t` TCB。
  - `entry_freertos.c` `save_queue_buffer`@34：`xQueueCreateStatic` 的 `StaticQueue_t` 存储（queue 控制块地址即句柄）。
  - `entry_freertos.c` `save_done_buffer`@35：`xSemaphoreCreateBinaryStatic` 的 `StaticSemaphore_t` 存储。
  - `wiring_state.c` `g_idis_storage_state`@5：唯一受限组合根根聚合（comm/metering/storage/power），沿用既有符号避免新增可变全局；被四个 accessor 持久引用。
  - `stategrid_meter_entry.c` `nd_memory`@559：`__no_init` RAM arena 后备数组，所有实例/资源块从该可写 arena 分配，不能 const。
  - `stategrid_meter_entry.c` `stategrid_board`@561：唯一板级/组合根状态（硬件驱动状态、显示/队列/时间链路、ISR 表与 app 绑定），不能 const。
- D4 持久化字节/布局与 D5 板级行为未改；未迁 profiles、未引入统一驱动模型；D5 后续已完成（见第 9 节）。
- 最终门禁与预算证据：`./ci.sh` 全绿（`== all targets ok ==`；环境：Zephyr workspace + 离线 west/PYTHONPATH + cross-compile 工具链）；host ctest 188/188、strict ASan/UBSan 186/186、IDIS 验收 17/17；IDIS 4 固件 ROM 90,120 / 91,708 / 96,144 / 96,696 B 与 RAM+stack 41,900 / 43,444 / 47,968 / 50,520 B；stategrid ROM 191,652 B（raw limit 191,524 + 128 tolerance）/ static RAM 24,800 B / stack 1,412 B / RAM+stack 26,212 B = 80.0%（2 B ENDSTATE 余量）；`check_elf_budgets.py` 全 18 镜像与 `generate_status_report.py --verify` 通过；`FORMAL_JOBS=2 tools/check_formal.sh --strict` → `formal: ok`（brownout delta 251、pulse header 1863 properties）；evidence revisions `adapters-rewrite 47` / `acceptance-matrix 60`；`user_alloc_baseline.txt` 因 `legacy_energy_store.c energy` 符号消失而清空并同步（0 entries）；`mutable globals ok (86 entries in 38 files, 28 in headers)`；D2 drift 扫描通过（frozen 91 / 24,671；stategrid 2/1、idis 9/2、profiles 0/0 ×2）。首次 `./ci.sh` 仅因上述 `user_alloc_baseline` 旧条目与随之未生成的 `elf-budgets.json` 失败，更新后第二次全量通过。

## 9. D5 板级受控复制一致性契约/漂移落地状态（已完成）

- 基线与工具：`tools/checks/check_board_contract_drift.py` 读取 `tools/checks/board_contract_baseline.json`（schema `board-contract-drift-v1`；`shared` 59 facts、`intentional_diffs` 15 条）；CI lane `check:board-contract-drift` 注册在 `tools/ci_matrix.py`，由 `tools/checks/check_ci_registry.py` 校验。
- 受控复制约束：两 target `board/` 只允许常规文件副本；IDIS 39 个条目（38 个 `.c/.h` + `CMakeLists.txt`），stategrid 39 个 `.c/.h`（含 `cpu_v85xxp_isr.c`）。检查器拒绝 board 目录/文件 symlink、跨 target `#include`、共享驱动 include（含 `board_ops`/`device_ops`/`driver_registry`/`register_driver`/`driver_ops` 的 include）以及这些抽象 token 本身；不引入共享驱动框架、设备/板抽象或运行期驱动注册表。本轮只新增检查器/baseline/CI 接入/文档，未改源码、board 行为、预算或持久化字节。
- 维度抽取方式（a-g）：
  - **a 引脚**：解析 `esam_pins.c`、`iic_pins.c`、`rn8209_pins.c`、`relay_pins.c`、`spi_pins.c`、`uart_pins.c`、`board_io.c` 的函数体，将 `nd_pin_reg_clear`/`nd_pin_reg_set`/`nd_pin_write`/`nd_pin_read` 归一为 `clr/set:GPIOx:REG:bit`、`write:GPIOx:bit:value`、`read:GPIOx:bit`；抽取 38 条 `pins.*` fact，全部为 shared（0 条引脚差异）。
  - **b 时钟/定时器**：解析 `board_transport.h` 的 `ND_BOARD_SYSTICK_US` 与 mode 宏、`relay_config.h`/`relay.c` 的继电器定时字段、`time_link_instance.h` 的时间链归属 API、`entry_baremetal.c`/`entry_freertos.c`/`driver_entry.c`/`wiring_power.c`/`stategrid_meter_entry.c` 的时钟/定时器调用序列，以及 target `.c` 中 `CLK_ClockConfig` 函数的 `CLK_Struct.*`/`Periphral` 赋值与 `CLK_*` 调用。
  - **c 存储布局**：解析 `board_eeprom.*`/`board_flash.*`/`meter_config.h` 的容量/几何/页配置宏与结构体、`wiring_state.h` 的 EEPROM/FLASH 枚举并解析 profile 常量、`wiring_storage.c` 的 `register_parameter`/`register_log`/`add_block`/`add_device` 资源调用、`metering_energy_adapter.h` 的 snapshot/legacy 偏移；跨 target 几何/容量/页参数共享，region map 与 brownout slots 登记为 intentional diff。
  - **d 启动行为**：解析 `Reset_Handler` 的 `_sidata/_sdata/_edata`、`_sbss/_ebss`、`main` 顺序；抽取 `entry_baremetal_main`/`entry_freertos_main`/`board_bind`/`idis_app_init`（IDIS）与 `main`/`dev_init`/`stategrid_wiring_power_init`/`stategrid_wiring_all`（stategrid）完整调用序列；解析向量表以及 `board_eeprom`/`board_flash`/`board_esam`/`board_rn8209*`/`board_uart_init`/`communication_chlx_init` 初始化调用。
  - **e EEPROM 页写与 hold-up**：解析 `meter_config.h` 的 `BOARD_EEPROM_PAGE_BYTES`、`BOARD_EEPROM_PAGE_WRITE_MS`、`BOARD_HOLDUP_MS` 与 `_Static_assert(ND_BROWNOUT_MAX_WRITE_MS(...) <= BOARD_HOLDUP_MS / 2)`；解析 `board_eeprom.c` 的 `.page_size`/`.page_write_ms`（缺省回落到 driver `ND_EEPROM_DEFAULT_PAGE_WRITE_MS`）并计算 `max_write_ms`/`holds`。
  - **f 总线模式**：解析 `board_transport.h` 的 mode 数值/默认模式/channels/ring/timeout/DMA chunk/FreeRTOS 开关；解析 `board_ports.c`/`driver_entry.c` 的 UART 配置数组与 `board_rn8209.c` 的 RN8209 UART 配置；解析 EEPROM/FLASH/ESAM/RN8209 的 `.bus` 回调集合、IIC/SPI 初始化调用与 mode3、SPI DMA hw 回调签名/ctx setter、UART IRQ 存储形态、UART callback API 字段与签名。
  - **g 受控复制结构**：`board/` 直接子项集合作为 `structure.board_files` fact；`validate_structure` 检查 board 目录/文件 symlink、跨 target include、共享驱动 include 与禁用抽象 token。
- 共享契约值（59 facts 中 38 条引脚 + 21 条非引脚；两 target 必须逐项相等且等于 baseline；单边变化报 `unregistered intentional diff`，双边同步变化报 `contract value drift`）：
  - 引脚共享摘要（全部 38 个 `pins.*` fact 共享；每个函数的完整 `clr/set/write/read` op 序列见 baseline JSON）：ESAM CS=PC0、power=PC7（on -> 0）；IIC EEPROM power=PC6（on -> 1）、SCL=PC4、SDA=PC5；RN8209 reset=PA15、TX=PB5；relay ON=PE11、OFF=PC11；SPI flash power=PB8（on -> 0）、CS=PB9、SCK=PB10、MISO=PB11、MOSI=PB12；UART RS485 receiver enable=PA7、RX=PA12、TX=PB2；board_io backlight=PB4、relay LED=PE12、PLC event=PC10、cover input=PA14、key input=PA2、relay feedback input=PC8。

| 共享 fact | 契约值（IDIS == stategrid == baseline） |
| --- | --- |
| `bus.eeprom_callbacks` | `[["delay_us=bus_delay","read=bus_read","write=bus_write"]]` |
| `bus.esam_callbacks` | `[["cs=bus_cs","delay_us=bus_delay","power=bus_power","transfer=bus_transfer"]]` |
| `bus.flash_callbacks` | `[["delay_us=bus_delay","select=bus_select","transfer=bus_transfer"]]` |
| `bus.flash_init_calls` | `["nd_spi_flash_power_set","nd_board_spi_init","nd_mx25l3206e_init"]` |
| `bus.iic_init_calls` | `["nd_iic_eeprom_power_set","IIC_DELAY","IIC_DELAY","IIC_DELAY","nd_iic_sda_output","nd_iic_sda_set","IIC_DELAY","nd_iic_scl_set","nd_iic_scl_output","IIC_DELAY"]` |
| `bus.rn8209_callbacks` | `[["delay_us=bus_delay","read=bus_read","reset=bus_reset","write=bus_write"]]` |
| `bus.spi_driver` | `{"init_calls":["spi_bus_init"],"mode3":true}` |
| `bus.transport_defaults` | `{"iic_default_mode":0,"mode_values":{"dma":2,"irq":1,"poll":0},"spi_default_mode":0,"spi_dma_chunk":256,"spi_timeout_us":20000,"systick_us":10000,"uart_channels":6,"uart_default_mode":0,"uart_rx_ring":128,"uart_rx_timeout_us":100000,"use_freertos":0}` |
| `bus.uart_configs` | `{"rn8209":["UART_MODE_Msk","UART_PARITY_EVEN_LIB","UART_WORDLEN_9B","UART_FIRSTBIT_LSB","4800 * ND_BOARD_RN8209_FR_K"],"uart_485":["UART_MODE_Msk","UART_PARITY_EVEN_LIB","UART_WORDLEN_9B","UART_FIRSTBIT_LSB","9600"],"uart_ir":["UART_MODE_Msk","UART_PARITY_EVEN_LIB","UART_WORDLEN_9B","UART_FIRSTBIT_LSB","1200"],"uart_module":["UART_MODE_Msk","UART_PARITY_EVEN_LIB","UART_WORDLEN_9B","UART_FIRSTBIT_LSB","9600"]}` |
| `clock.relay_timer` | `{"feedback_ticks":200,"stopped":"true","timeout":8,"timer_id":"RELAY_TM"}` |
| `clock.systick_us` | `10000` |
| `init.board_eeprom` | `["nd_board_iic_init","nd_eeprom_init"]` |
| `init.board_esam` | `["nd_esam_init"]` |
| `init.board_flash` | `["nd_spi_flash_power_set","nd_board_spi_init","nd_mx25l3206e_init"]` |
| `meter.holdup_constraint` | `{"half_holdup_ms":10,"holds":true,"holdup_ms":20,"max_write_ms":6,"page_bytes_macro":128,"page_write_ms_macro":5,"static_assert_formula":true}` |
| `startup.reset_handler` | `["copy_sdata","zero_bss","call_main"]` |
| `storage.eeprom_capacity` | `65535` |
| `storage.eeprom_device_address` | `160` |
| `storage.eeprom_page_bytes` | `128` |
| `storage.eeprom_page_bytes_macro` | `128` |
| `storage.flash_geometry` | `{"config_size":4194304,"mod_assert":true,"sector":4096,"size":4194304}` |

- 自检与实跑：每次运行内嵌 self-check（干净 fixture + 18 个负例：`pins`、`clock`、`storage`、`page-write-ms`、`page-bytes`、`bus-mode`、`startup-order`、`unregistered-diff`、`registered-diff-changed`、`contract-drift`、`symlink`、`board-dir-symlink`、`cross-target-include`、`shared-driver-include`、`board-ops`、`device-ops`、`driver-registry`、`file-set`）。实跑：

```sh
python3 tools/checks/check_board_contract_drift.py --self-check
# board contract drift self-check ok: clean fixture and 18 negative cases rejected
python3 tools/checks/check_board_contract_drift.py
# board contract drift ok (shared 59 facts, intentional 15 diffs, pins 38, board files 39/39)
python3 tools/checks/check_ci_registry.py
# ci registry ok (10 top-level tools entries)
```

- Intentional-diff 精确清单（15 条；结构化值、reason、invariant 与 machine-readable baseline 一致）：

  - **`bus.transport_dma_hw`（维度 f）**
    - IDIS: `{"dma_hw_ctx_setter":["nd_board_spi_bind"],"hw_stop_params":"void","hw_wait_idle_params":"void","spi_bind_symbol":true}`
    - stategrid: `{"dma_hw_ctx_setter":["esam_flush"],"hw_stop_params":"void *ctx","hw_wait_idle_params":"void *ctx","spi_bind_symbol":false}`
    - 原因（reason）：IDIS DMA hw stop/wait callbacks take no context and bind hw_ctx in nd_board_spi_bind; stategrid passes void *ctx and sets hw_ctx in esam_flush.
    - 不变量（invariant）：Same SPI2 DMA start/stop/wait-idle call order and ND_BOARD_SPI_DMA_CHUNK=256 chunks; no behavior change.

  - **`bus.transport_semaphore`（维度 f）**
    - IDIS: `{"op_semaphore":"static","sem_storage":true}`
    - stategrid: `{"op_semaphore":"dynamic","sem_storage":false}`
    - 原因（reason）：IDIS board_transport uses FreeRTOS static binary semaphore storage (StaticSemaphore_t sem_storage) for zero heap; stategrid legacy board_transport uses dynamic xSemaphoreCreateBinary().
    - 不变量（invariant）：Only compiled under ND_BOARD_USE_FREERTOS==1; default polling builds and bare-metal ISR/flag paths are identical; timeout/take/complete semantics unchanged.

  - **`bus.transport_uart_irq`（维度 f）**
    - IDIS: `{"storage":"per_channel_struct"}`
    - stategrid: `{"storage":"state_arrays"}`
    - 原因（reason）：IDIS stores per-channel IRQ state in nd_idis_uart_irq_t structs (rx, tx, index); stategrid board state stores uart_rx[]/uart_tx[]/uart_irq[] arrays.
    - 不变量（invariant）：Same 6 UART channel indexes, IRQ registration (IRQ_UART0_TX/RX + 2*index), 128-byte RX ring and timeout semantics.

  - **`bus.uart_callback_api`（维度 f）**
    - IDIS: `{"param_field":"CallBackSendPara","receive_cb":"void","send_cb":"void *CallBackSendPara"}`
    - stategrid: `{"param_field":"CallBackPara","receive_cb":"void *CallBackPara","send_cb":"void *CallBackPara"}`
    - 原因（reason）：IDIS uart_chl_init_t keeps legacy CallBackReceiveTimeOut(void) and send callback with CallBackSendPara; stategrid forwards CallBackPara to both callbacks.
    - 不变量（invariant）：UART baud/parity/word-length/first-bit configs and channel initialization remain identical; callback context is only an existing per-target interface difference.

  - **`clock.init_sequences`（维度 b）**
    - IDIS:

      ```json
      {"entry_baremetal_main":["mcu_init","cm0_systick_init","ndv_timer_init","idis_app_init"],"entry_freertos_main":["mcu_init","ndv_timer_reset","idis_app_init"],"idis_app_init":["rtc_init"]}
      ```
    - stategrid: `{"main":["mcu_init","ndv_timer_init","dev_init","board_irq_bind"],"report_port_open":["cm0_systick_init","uart_chl_open"],"stategrid_wiring_power_init":["read_mcu_rtc"]}`
    - 原因（reason）：IDIS baremetal starts cm0_systick_init(1) + ndv_timer_init, FreeRTOS resets the timer list and uses the kernel tick, and rtc_init runs in idis_app_init; stategrid starts ndv_timer_init before board/context dev_init/board_irq_bind, reads RTC in stategrid_wiring_power_init, and configures cm0_systick_init(1) in report_port_open.
    - 不变量（invariant）：Both keep a single 10 ms SysTick/timer source (ND_BOARD_SYSTICK_US=10000) and initialize RTC/timer before the runtime loop; no double timebase.

  - **`clock.soc_config`（维度 b）**
    - IDIS: `{"explicit_clk_config":false}`
    - stategrid:

      ```json
      {"explicit_clk_config":true,"functions":{"mcu_main_frequency_mode":{"assignments":{"AHBSource":"CLK_AHBSEL_LSPLL","ClockType":"CLK_TYPE_AHBSRC | CLK_TYPE_PLLL | CLK_TYPE_HCLK | CLK_TYPE_PCLK | CLK_TYPE_RTCCLK","HCLK.Divider":"1","PCLK.Divider":"1","PLLL.Frequency":"CLK_PLLL_26_2144MHz","PLLL.Source":"CLK_PLLLSRC_XTALL","PLLL.State":"CLK_PLLL_ON","Periphral":"CLK_APBPERIPHRAL_PMU | CLK_APBPERIPHRAL_RTC | CLK_APBPERIPHRAL_ANA | CLK_APBPERIPHRAL_TIMER | CLK_APBPERIPHRAL_UART3 | CLK_APBPERIPHRAL_UART4 | CLK_APBPERIPHRAL_UART5 | CLK_APBPERIPHRAL_UART0","RTCCLK.Divider":"0","RTCCLK.Source":"0"},"calls":["CLK_ClockConfig(&CLK_Struct)","CLK_AHBPeriphralCmd((CLK_AHBPERIPHRAL_LCD | CLK_AHBPERIPHRAL_GPIO), ENABLE)","CLK_APBPeriphralCmd(Periphral, ENABLE)"]},"report_port_open":{"assignments":{"AHBSource":"CLK_AHBSEL_LSPLL","ClockType":"CLK_TYPE_AHBSRC | CLK_TYPE_PLLL | CLK_TYPE_HCLK | CLK_TYPE_PCLK","HCLK.Divider":"1","PCLK.Divider":"1","PLLL.Frequency":"CLK_PLLL_26_2144MHz","PLLL.Source":"CLK_PLLLSRC_XTALL","PLLL.State":"CLK_PLLL_ON","Periphral":"CLK_APBPERIPHRAL_UART4"},"calls":["CLK_ClockConfig(&CLK_Struct)","CLK_AHBPeriphralCmd(( CLK_AHBPERIPHRAL_GPIO), ENABLE)","CLK_APBPeriphralCmd(Periphral, ENABLE)","cm0_systick_init(1)","uart_chl_open(instance->board, UART_MODULE_CHL)"]}}}
      ```
    - 原因（reason）：Stategrid explicitly programs PLL/APB clocks (CLK_PLLL_26_2144MHz, AHBSource LSPLL, HCLK/PCLK divider 1) in mcu_main_frequency_mode/report_port_open; IDIS relies on shared mcu_init(NULL) defaults.
    - 不变量（invariant）：IDIS remains on the SoC default clock path; stategrid clock configuration values are frozen here; both share the 10 ms SysTick contract.

  - **`clock.time_link_api`（维度 b）**
    - IDIS: `{"owner":"board_state_member","symbol":"nd_idis_board_time_link"}`
    - stategrid: `{"owner":"board_root_macro","symbol":"ndv_time_link_root"}`
    - 原因（reason）：IDIS stores the timer table inside nd_idis_board_state_t and exposes nd_idis_board_time_link(state); stategrid keeps the board root macro ndv_time_link_instance through ndv_time_link_root().
    - 不变量（invariant）：Single timer table per product instance; no writable global timer table added; all callers use one board-owned link.

  - **`init.board_rn8209`（维度 d）**
    - IDIS: `{"board_bind":["board_rn8209_init","nd_board_spi_bind"],"board_rn8209_init":["nd_rn8209_init"]}`
    - stategrid: `{"board_rn8209":["nd_rn8209_init"]}`
    - 原因（reason）：IDIS initializes RN8209 eagerly through board_bind -> board_rn8209_init -> nd_rn8209_init; stategrid initializes lazily on first board_rn8209(state) call.
    - 不变量（invariant）：Both use the same UART channel 3 and 4800 * ND_BOARD_RN8209_FR_K config plus reset/bus callbacks; lazy vs eager timing is the only difference.

  - **`init.board_uart`（维度 d）**
    - IDIS: `{"board_uart_init":["fifoBuf_init","fifoBuf_init","fifoBuf_init","uart_channel_init","uart_channel_init","uart_channel_init"]}`
    - stategrid: `{"communication_chlx_init":["uart_chl_initialize"]}`
    - 原因（reason）：IDIS board_ports board_uart_init initializes three local FIFOs then calls uart_channel_init per channel; stategrid communication_chlx_init passes link FIFOs to uart_chl_initialize per channel.
    - 不变量（invariant）：Same three UART channel configs and indices (RS4851, module, IR) and the same initialization effect; no cross-target sharing.

  - **`startup.sequences`（维度 d）**
    - IDIS:

      ```json
      {"board_bind":["board_rn8209_init","nd_board_spi_bind"],"entry_baremetal_main":["mcu_init","cm0_systick_init","ndv_timer_init","nd_idis_board_time_link","idis_storage","idis_app_init","idis_app_poll","app_core_can_sleep","idis_app_core","idis_app_second_step"],"entry_freertos_main":["mcu_init","ndv_timer_reset","nd_idis_board_time_link","idis_storage","mcu_clear_watchdog","idis_app_init","xQueueCreateStatic","idis_power","xSemaphoreCreateBinaryStatic","app_core_set_save_hooks","idis_app_core","xTaskCreateStatic","xTaskCreateStatic","vTaskStartScheduler"],"idis_app_init":["idis_power","app_core_init","idis_power","board_bind","idis_storage","mcu_clear_watchdog","nd_board_relay_led_set","board_gpio_init","idis_storage","nd_board_relay_feedback_input_enable","nd_board_cover_input_enable","nd_board_key_input_enable","board_store_init","idis_storage","board_flash_init","idis_storage","app_core_set_brownout_capture","idis_power","board_measurement_init","idis_storage","idis_metering","board_uart_init","idis_storage","rtc_init","init_objects","idis_board_crypto","nd_idis_association_bind_crypto","idis_metering","brownout_seed","mcu_clear_watchdog","app_core_set_save_hooks","idis_power"]}
      ```
    - stategrid:

      ```json
      {"dev_init":["mcu_main_power_on_config","IOStateCheckInit","board_eeprom","nd_board_key_input_enable","board_flash","rn8209_target_power","esam_698_init"],"main":["mcu_init","ndv_timer_init","stategrid_board_init","stategrid_context_create","dev_init","board_irq_bind","baremetal_instance_entry_main"],"stategrid_wiring_all":["stategrid_wiring_power_init","stategrid_wiring_storage_cache","stategrid_wiring_comm_buffers","stategrid_wiring_comm_698_block","stategrid_wiring_comm_645_block","stategrid_wiring_metering_mbase","communication_channel_init","nd_malloc","nd645_engine_size","dl645_object_port","nd_mbase_tsa","nd_mb_mbase","nd645_engine_init","nd645_engine_size","stategrid_wiring_metering_regions","stategrid_wiring_comm_bus","stategrid_wiring_metering_apps","stategrid_wiring_storage_resources","init_timer","stategrid_wiring_storage_restore"],"stategrid_wiring_power_init":["stategrid_context_init","app_core_init","nd_display_data_port","nd_freeze_data_port","csstack_base_init","read_mcu_rtc"]}
      ```
    - 原因（reason）：Different composition roots: IDIS entry_baremetal/freertos main -> idis_app_init (board_bind/gpio/store/flash/measurement/uart/rtc/objects/brownout_seed); stategrid GNU main -> board/context create -> dev_init (power, IO state, eeprom, key, flash, rn8209, esam) -> board_irq_bind -> stategrid_wiring_all.
    - 不变量（invariant）：Board resources are initialized before the runtime loop and before storage restore; extracted call orders are intentionally frozen per target.

  - **`startup.vector_table`（维度 d）**
    - IDIS:

      ```json
      ["_estack","Reset_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","SVC_Handler","Default_Handler","Default_Handler","PendSV_Handler","SysTick_Handler","PMU_IRQHandler","RTC_IRQHandler","U32K0_IRQHandler","U32K1_IRQHandler","I2C_IRQHandler","SPI1_IRQHandler","UART0_IRQHandler","UART1_IRQHandler","UART2_IRQHandler","UART3_IRQHandler","UART4_IRQHandler","UART5_IRQHandler","ISO78160_IRQHandler","ISO78161_IRQHandler","TMR0_IRQHandler","TMR1_IRQHandler","TMR2_IRQHandler","TMR3_IRQHandler","PWM0_IRQHandler","PWM1_IRQHandler","PWM2_IRQHandler","PWM3_IRQHandler","DMA_IRQHandler","FLASH_IRQHandler","ANA_IRQHandler","Default_Handler","Default_Handler","SPI2_IRQHandler","Default_Handler","Default_Handler","Default_Handler","Default_Handler"]
      ```
    - stategrid:

      ```json
      ["_estack","Reset_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler","Default_Handler"]
      ```
    - 原因（reason）：IDIS app/startup.c carries the full product vector table (48 entries including named IRQ handlers); stategrid firmware/gnu/startup.c is the GNU link-check minimal 16-entry table (runtime IAR/vendor vectors are separate).
    - 不变量（invariant）：Both Reset_Handler copy .data, zero .bss and call main; board IRQ registration remains interrupt-safe via the shared dispatch table.

  - **`storage.brownout_slots`（维度 c）**
    - IDIS: `{"A":61440,"B":61568}`
    - stategrid: `null`
    - 原因（reason）：IDIS uses two 128-byte brownout delta EEPROM slots at 0xF000/0xF080; stategrid stores energy via snapshot/legacy regions and has no brownout slot pair.
    - 不变量（invariant）：EEPROM geometry/capacity stays shared; any addition or move of a brownout slot in either target fails; persistent offsets remain frozen.

  - **`storage.eeprom_page_write_ms`（维度 e）**
    - IDIS: `{"config":"BOARD_EEPROM_PAGE_WRITE_MS","effective_ms":5,"max_write_ms":6}`
    - stategrid: `{"config":"<driver-default>","effective_ms":3,"max_write_ms":4}`
    - 原因（reason）：IDIS configures page_write_ms = BOARD_EEPROM_PAGE_WRITE_MS (5 ms board assumption); stategrid leaves .page_write_ms omitted so the driver uses ND_EEPROM_DEFAULT_PAGE_WRITE_MS (3 ms), the documented timing-budget open item.
    - 不变量（invariant）：Both use 128-byte pages and the meter_config static assert (5 ms macro -> 6 ms <= 10 ms half of 20 ms hold-up) holds; effective write windows 6 ms/4 ms remain within 20 ms hold-up.

  - **`storage.region_map`（维度 c）**
    - IDIS:

      ```json
      {"kind":"idis_eeprom_enum","values":{"EEPROM_BROWNOUT_A":61440,"EEPROM_BROWNOUT_B":61568,"EEPROM_CALENDAR":7168,"EEPROM_CALENDAR_EXTRA":9216,"EEPROM_CLOCK":5120,"EEPROM_DEMAND":1024,"EEPROM_DISCONNECT":2048,"EEPROM_ENERGY":4096,"EEPROM_ENERGY_BASE":59392,"EEPROM_ENERGY_BASE_ALT":60416,"EEPROM_ENERGY_BASE_BYTES":1024,"EEPROM_EVENT":0,"EEPROM_IMAGE":35840,"EEPROM_LIMITER":34816,"EEPROM_MAX_DEMAND":3072,"EEPROM_MBUS":16384,"EEPROM_MONITOR":33792,"EEPROM_PERIOD":300,"EEPROM_POWER":32768,"EEPROM_PQ":6144,"EEPROM_PUSH":18432,"EEPROM_REGISTRY":55296,"EEPROM_RELAYS":15360,"EEPROM_SCRIPT":22528,"EEPROM_SETUP":36864,"EEPROM_SINGLE_ACTION":30720,"FLASH_ENERGY_JOURNAL":655360,"FLASH_ENERGY_JOURNAL_BYTES":16384,"FLASH_IMAGE":1048576}}
      ```
    - stategrid:

      ```json
      {"kind":"stategrid_resource_regions","registrations":[{"block":"control_block_cache","device":"RES_DEV_RAM","op":"add_block","size":"STG_RAM_CACHE_BLOCK_SIZE"},{"device":"RES_DEV_EEPROM","op":"add_device","sector":"0x00"},{"device":"RES_DEV_FLASH","op":"add_device","sector":"BOARD_FLASH_SECTOR"},{"block":"mbase_block_parameter_1","device":"RES_DEV_EEPROM","op":"register_parameter","size":"1 * 1024"},{"block":"mbase_block_parameter_1_bp","device":"RES_DEV_EEPROM","op":"register_parameter","size":"1 * 1024"},{"block":"mbase_block_parameter","device":"RES_DEV_EEPROM","op":"register_parameter","size":"15 * 1024"},{"block":"mbase_block_static_eprom","device":"RES_DEV_EEPROM","op":"add_block","size":"STG_RAM_MBASE_STATIC_SIZE"},{"block":"mbase_block_static_eprom_bp","device":"RES_DEV_EEPROM","op":"add_block","size":"STG_RAM_MBASE_STATIC_SIZE"},{"block":"mbase_block_persistent_eprom","device":"RES_DEV_EEPROM","op":"add_block","size":"STG_RAM_MBASE_PERSISTENT_SIZE"},{"block":"mbase_block_event","device":"RES_DEV_EEPROM","op":"register_log","size":"26 * 1024"},{"block":"mbase_block_event_flash1","device":"RES_DEV_FLASH","op":"register_log","size":"(MinuteFreeze_SECTION_SIZE) * 4 * 1024"},{"block":"mbase_block_event_flash2","device":"RES_DEV_FLASH","op":"register_log","size":"(HourFreeze_SECTION_SIZE + DayFreeze_SECTION_SIZE + MonthFreeze_SECTION_SIZE) * 4 * 1024"},{"block":"public_block_flash","device":"RES_DEV_FLASH","op":"add_block","size":"4096*2"}],"values":{"STG_ENERGY_LEGACY_BLOCK_OFFSET":17674,"STG_ENERGY_LEGACY_RECORD_OFFSET":17677,"STG_ENERGY_SNAPSHOT_BLOB_BYTES":172,"STG_ENERGY_SNAPSHOT_OFFSET":49152}}
      ```
    - 原因（reason）：IDIS layout is the wiring_state.h EEPROM/FLASH enum plus resolved registry/energy-base constants; stategrid layout is the wiring_storage.c resource allocator registration list with snapshot/blob/legacy offsets.
    - 不变量（invariant）：Shared EEPROM 0xFFFF / flash 4 MiB + 4 KiB sector / 128-byte page geometry stays fixed; all per-target offsets and block sizes are frozen; legacy record offset 0x450A+3 preserved.

  - **`structure.board_files`（维度 g）**
    - IDIS:

      ```json
      ["CMakeLists.txt","board_eeprom.c","board_eeprom.h","board_esam.c","board_esam.h","board_flash.c","board_flash.h","board_io.c","board_io.h","board_rn8209.c","board_rn8209.h","board_state.h","board_transport.c","board_transport.h","board_transport_soc.c","esam_pins.c","esam_pins.h","iic_driver.c","iic_driver.h","iic_pins.c","iic_pins.h","meter_config.h","meter_status.h","pin_ops.h","relay.c","relay_config.h","relay_pins.c","relay_pins.h","rn8209_pins.c","rn8209_pins.h","spi_driver.c","spi_driver.h","spi_pins.c","spi_pins.h","time_link_instance.h","uart_driver.c","uart_driver.h","uart_pins.c","uart_pins.h"]
      ```
    - stategrid:

      ```json
      ["board_eeprom.c","board_eeprom.h","board_esam.c","board_esam.h","board_flash.c","board_flash.h","board_io.c","board_io.h","board_rn8209.c","board_rn8209.h","board_state.h","board_transport.c","board_transport.h","board_transport_soc.c","cpu_v85xxp_isr.c","esam_pins.c","esam_pins.h","iic_driver.c","iic_driver.h","iic_pins.c","iic_pins.h","meter_config.h","meter_status.h","pin_ops.h","relay.c","relay_config.h","relay_pins.c","relay_pins.h","rn8209_pins.c","rn8209_pins.h","spi_driver.c","spi_driver.h","spi_pins.c","spi_pins.h","time_link_instance.h","uart_driver.c","uart_driver.h","uart_pins.c","uart_pins.h"]
      ```
    - 原因（reason）：IDIS board has a local CMake object-library build (CMakeLists.txt); stategrid board includes cpu_v85xxp_isr.c and uses the product/IAR/GNU source lists instead.
    - 不变量（invariant）：Controlled copies stay regular files only with no symlinks, cross-target includes or shared driver layer; common file names remain copy-per-target.

- D1/D2 复核：四树文件台账/指标不变（447 files / 87,572 LOC，台账 447/447 0 missing/0 extra）；D2 冻结仍为 91 files / 24,671 logical lines；mutable globals 仍为 stategrid 2/1、idis 9/2、profiles 0/0 ×2（全仓 86 entries / 38 files / 28 headers，计量树 exception 0）；未新增 exception 或可变全局，未改 ELF 预算与测试语义。
- 最终门禁与预算证据：`./ci.sh` 全绿（rc=0，`== all targets ok ==`；环境：Zephyr workspace + 离线 west/PYTHONPATH + cross-compile 工具链）；host ctest 188/188、strict ASan/UBSan 186/186、IDIS 验收 17/17；IDIS 4 固件 ROM 90,120 / 91,708 / 96,144 / 96,696 B 与 RAM+stack 41,900 / 43,444 / 47,968 / 50,520 B；stategrid ROM 191,652 B（raw limit 191,524 + 128 tolerance）/ static RAM 24,800 B / worst stack 1,412 B / RAM+stack 26,212 B = 80.0%（2 B ENDSTATE 余量）；`check_elf_budgets.py` 全 18 镜像、`generate_status_report.py --verify`、`check_ci_registry.py`（10 top-level tools entries）通过；`FORMAL_JOBS=2 tools/check_formal.sh --strict` → `formal: ok`（brownout delta 251、pulse header 1863 properties）；`check_doc_evidence.py` → `design evidence ok`；`check_evidence_stale.py` → `evidence revisions ok (2 ids)`；D1 台账 447/447、D2 `domain-target drift ok`、`mutable globals ok` 与 D5 扫描上述输出全部实跑通过。
- D5 完成状态：检查器、baseline/intentional-diff 清单、CI 接入、D1/D2 门禁与全量门禁证据在本节闭环；D5 无遗留源码改动。

## 10. D6 收口与验收汇总（已完成）

### 10.1 D1–D5 本地提交与结果

| 阶段 | 本地提交 | 内容与结果 |
| --- | --- | --- |
| D1 | `c3175099` | `docs(design): add D1 domain-target boundary ledger`；建立四树边界台账（447 个 `.c/.h` 全量覆盖）、依赖规则 `R-C/R-T/R-TF/R-TG/R-B/R-TT` 与基线；D1 阶段不改代码、预算、测试或构建脚本。 |
| D2 | `ab84ae30` | `feat(checks): add D2 domain-target drift and frozen scope gate`；冻结 stategrid legacy 目录 **91 文件 / 24,671 逻辑行**，锁定 profiles **147 文件**与 mutable 上限，新增 self-check 与 CI lane `check:domain-target-drift`。 |
| D3 | `e47acae4` | `feat(domain): extract D3 brownout delta pure rules to domain common`；从 `wiring_metering.c`/`wiring_power.c` 抽出 brownout delta 纯规则到 `domains/common/brownout_delta.{h,c}`（128 B 布局/CRC 不变），纯净 domain 单测通过；D3 时点四树 447 文件 / 87,505 LOC。 |
| D4 第 1 批 | `78f7a522` | `refactor(target): clean IDIS mutable globals (D4 batch 1)`；IDIS mutable 21/6 → 9/2，四树 32/10 → 20/6，全仓 107/45 → 95/41。 |
| D4 第 2 批 | `2ea7aeaa` | `refactor(target): clean stategrid mutable globals (D4 batch 2)`；stategrid 11/4 → 2/1，四树 11/3，全仓 86/38；同步 D2 上限/fixture、预算/status 与 D1 台账。 |
| D4 收口 | `63a8b993` | `docs(design): close D4 mutable-global cleanup and evidence`；补齐第 8 节、`user_alloc_baseline` 清空同步、evidence revisions `adapters-rewrite 47` / `acceptance-matrix 60` 与 D4 最终全量门禁证据。 |
| D5 | `30e27fa3` | `feat(checks): add D5 board controlled-copy contract drift gate`；新增 `check_board_contract_drift.py` + baseline（59 shared / 15 intentional / 38 pins / board 39:39）、18 个负例 self-check、CI lane `check:board-contract-drift` 与第 9 节精确清单。 |

### 10.2 最终实测基线

| 四棵树 | `.c/.h` 文件数 | LOC（`wc -l`/换行数） | mutable globals（entries / files） |
| --- | ---: | ---: | ---: |
| `targets/metering/stategrid_single` | 205 | 44,286 | 2 / 1 |
| `targets/metering/idis_single` | 95 | 17,112 | 9 / 2 |
| `components/profiles/stategrid_single` | 59 | 11,512 | 0 / 0 |
| `components/profiles/idis_pack3` | 88 | 14,926 | 0 / 0 |
| **合计** | **447** | **87,836** | **11 / 3** |

- D1 台账覆盖 **447/447**（0 missing / 0 extra / 0 duplicates）；全仓 mutable globals **86 entries / 38 files / 28 in headers**，计量树 exception 0；`mutable_globals_baseline.txt` 与 `mutable_globals_exceptions.txt` 无新增计量树条目。
- D2 遗留基线现为单调上限 **91 文件 / 24,671 逻辑行**（profiles **147 文件**仍成立）；原 allowlist 已退役，`--ratchet-down` 只降不升；D5 受控复制 **59 shared / 15 intentional / 38 pins / board files 39/39**。
- 测试与验收：全仓 `test_*.c` **186**；host ctest **188/188**（186 unit + 2 sim）；strict ASan/UBSan **186/186**；IDIS 验收 **17/17**；stategrid 验收矩阵 169 行（A=139、X=30、143 个 `@case`）。
- IDIS 4 固件 ROM：**88,352 / 88,704 / 93,112 / 94,832 B**（对应 raw limit `88,224 / 88,576 / 92,984 / 94,704 B` + 128 B tolerance）；RAM+stack：**41,900 / 43,444 / 47,968 / 50,520 B**；距 102,400 B 硬上限最紧余量 **7,568 B**。
- Phase 0/1/2 生成表改造后四树为 **447 文件 / 87,902 LOC**（stategrid 205/44,286，IDIS target 95/17,112，profiles 59/11,590 与 88/14,914），比 D6 收口时 87,572 增 330 行（Phase 0 +26，Phase 1 +149，Phase 2 +155）；`nd_idis_profile_table.c` 521→153、`nd_ic_register.c` 820→737、`nd_ic_data.c` 469→441、`nd_ic_script_table.c` 842→567、`nd_cosem_port.c` 410→424、`nd_idis_capture.c` 202→196、`nd_ic_association.c` 664→671，target 测试 11,388→12,062（+674），生成 OBIS 表 196→287，Phase 0–2 生成 `.inc` 表覆盖 profile/register/data/script/port-rules/association-seeds；D1/D2/D5 门禁保持不变。
- IDIS P2 修复（BUG-P2-1）：local-only/extended-to-register 规则改为按生成计数遍历的 `obis_in_list`（`nd_cosem_port.c` 424→431），`nd_ic_association.c` 增加计数静态断言（671→676），`gen_idis_profile_tables.py` 增加 <=255/registry 上限校验、0 local-only 合法 C11 生成与 C11 编译自检，overlay fixture/checker 增补尾部 local-only（第 6 项 `ND_OBIS_SCRIPT_MBUS_FUNCTION_CONTROL`）与第 3 项 extended_to_register 断言；共享 setup class 查找使 LTO 下 4 lane ROM 净降，四树当前为 **447 文件 / 87,836 LOC**（stategrid 205/44,286，IDIS target 95/17,112，profiles 59/11,512 与 88/14,926）。
- State Grid 对象元数据表零开销切片：5 组手写 `static const` 表（15 标度、27 预付费 OI、23 事件 OAD、8 记录头、16+10 参数行）移入 `components/profiles/stategrid_single/object/generated/meta/`（`hx --object-gen` 只接受其 7 个产物，故生成器产物置于 `generated/` 子目录），由 `stategrid_698_meta.yaml` + `gen_sg698_object_tables.py` 生成；`nd_obj_variable.c` 423→403、`nd_obj_meter_type.c` 32→26、`nd_obj_event.c` 836→831、`nd_obj_record.c` 90→73、`nd_obj_parameter.c` 1012→982（合计 -78），该切片后四树为 **447 文件 / 87,824 LOC**（stategrid target 205/44,286，IDIS target 95/17,112，profiles 59/11,512 与 88/14,914），IDIS P2 修复后当前值见上条；`protocol_size_baseline.txt` 经 `--update` 降为 `object_total 4,238`、`total 9,929`；`nd_obj_row_t`、`nd_obj_record_table.inc`、持久化/板级/D2/D5 契约与 `targets/metering/stategrid_single/**` 零改动。
- stategrid GNU link-check：本基线更新为 ROM **140,399 B**（raw limit `140,271 B` + 128 B tolerance；W0-02 原 `191,736 B` 上限余 **51,337 B**）；static RAM **24,176 B**，worst stack **1,272 B**，RAM+stack **25,448 B**（**77.7%**，距 26,214 B ENDSTATE 上限余 **766 B**）。
- stategrid GNU link-check：ROM **140,399 B**（raw limit `140,271 B` + 128 B tolerance；W0-02 原 `191,736 B` 上限余 **51,337 B**）；static RAM **24,176 B**，worst stack **1,272 B**，RAM+stack **25,448 B**（**77.7%**，距 26,214 B ENDSTATE 上限余 **766 B**）。
- State Grid D2a：采用编译期 `static const` 资源表替换运行期块链表分配器，精简事件/冻结引擎与双层 adapter 胶水，并压缩 698/645、显示、计量、安全、协议与 SoC 路径；本波净降 **-16,723 B**（170,887 B -> **154,164 B**）。当前 stategrid GNU link-check：ROM **154,164 B**（raw limit `154,036 B` + 128 B tolerance）；static RAM **24,176 B**，worst stack **1,296 B**，RAM+stack **25,472 B**（**77.7%**）；`unresolved_indirect_calls` **101**；`protocol_size_baseline.txt` 经 `--update` 为 `protocol_total 5,567`、`object_total 3,879`、`total 9,446`；D2 漂移基线收紧为 **78 文件 / 14,305 逻辑行**；`check_mbase_access.py` 维持 `total access=0 layout=0 files=0`。
- State Grid D2b-1：清理 698/645、dispatch、显示、计量、安全与协议路径的冗余胶水与表，压缩 `record_item`/`k_rec_conv`/general_get4 等纯 C11 表，移除 ESAM 结构的非可移植 packed 假设，并以 noinline 栈屏障隔离 698 report/session/record 的大栈缓冲与 `nd_mb_mbase` 内联；本波净降 **-12,364 B**（154,164 B -> **141,800 B**）。当前 stategrid GNU link-check：ROM **141,800 B**（raw limit `141,672 B` + 128 B tolerance）；static RAM **24,176 B**，worst stack **1,288 B**，RAM+stack **25,464 B**（**77.7%**，距 26,214 B ENDSTATE 上限余 **750 B**）；`unresolved_indirect_calls` **95**；`protocol_size_baseline.txt` 经 `--update` 为 `protocol_total 5,494`、`object_total 3,740`、`total 9,234`；D2 漂移基线收紧为 **78 文件 / 13,470 逻辑行**；`check_mbase_access.py` 维持 `total access=0 layout=0 files=0`。

- State Grid D2b-2a：Q24 定点计量去软浮点（libgcc softfloat 清零）、report/list 复用工作区降低最坏栈、698/645 与对象/协议/显示/引擎表驱动瘦身；实测 ROM **140,399 B**（raw limit `140,271 B` + 128 B tolerance），static RAM **24,176 B**，worst stack **1,272 B**，RAM+stack **25,448 B**（**77.7%**）；`unresolved_indirect_calls` **94**；`protocol_size_baseline.txt` 经 `--update` 为 `protocol_total 5,445`、`object_total 3,663`、`total 9,108`；D2 漂移基线收紧为 **78 文件 / 13,132 逻辑行**；`app/` 非测试 LOC **12,586**。- State Grid D1a：12 个 `map_698_set/action` 文件迁入 profile 统一分发（`nd_sg698_set_action.c`），保留全部既有 OI/属性/方法；按表驱动整理 `general_set4_table`/`set4300_table`、冻结/事件捕获共享辅助，打包 28 B 记录行、裁剪 `init_*_oad` 尾部零并用有界补零校验、移除 dispatch 薄转发 thunk；本波净降 **-3,260 B**。当前 stategrid GNU link-check：ROM **185,576 B**（raw limit `185,448 B` + 128 B tolerance；W0-02 原 `191,736 B` 上限余 **6,160 B**）；static RAM **24,800 B**，worst stack **1,412 B**，RAM+stack **26,212 B**（**80.0%**，距 26,214 B ENDSTATE 上限余 **2 B**）；`unresolved_indirect_calls` **123**；`protocol_size_baseline.txt` 经 `--update` 为 `object_total 4,052`、`total 9,743`；D2 漂移基线收紧为 **79 文件 / 20,051 逻辑行**；新增回归锁 `tests/unit/test_stategrid_698_regression.c` 覆盖 F100 GET/ACTION、4400 GET、general_set4 全部参数、冻结方法 4/5/7/8、F20x/F30x、4300/4000 方法。
- D5 收口：受控复制契约与 D1/D2 门禁保持，stategrid 预算余量仍很紧（RAM+stack 仅余 2 B，ROM 进入 next wave 前不得增长）。
- Formal：brownout delta **251 properties**、pulse header **1863 properties**，目标为 `tools/check_formal.sh --strict` 通过；`status.json` 由 18 镜像预算生成并 `generate_status_report.py --verify` 校验；evidence revisions `adapters-rewrite 47` / `acceptance-matrix 63`。

### 10.3 D3 domain 纯规则与 LOC 前后

- 纯规则 API：`nd_brownout_delta_count_add`、`nd_brownout_delta_count_slot`、`nd_brownout_delta_count_pulse`、`nd_brownout_delta_merge_lanes`；只操作传入状态/参数，不引入 `components/`、`targets/`、`infra/` 或 OS/平台头；128 B 布局、字段偏移、CRC 语义与持久化字节未变。
- D3 时点 LOC 前后（`wc -l`/换行数）：

| 文件 | D3 前 | D3 后 | 变化 |
| --- | ---: | ---: | ---: |
| `targets/metering/idis_single/app/wiring_metering.c` | 273 | 251 | -22 |
| `targets/metering/idis_single/app/wiring_power.c` | 457 | 448 | -9 |
| `targets/metering/idis_single/app/wiring_state.h` | 208 | 206 | -2 |
| `domains/common/brownout_delta.c` | 130 | 181 | +51 |
| `domains/common/brownout_delta.h` | 72 | 90 | +18 |
| `tests/unit/test_brownout_delta.c` | 138 | 287 | +149 |
| `targets/metering/idis_single/tests/unit/test_idis_wiring_power.c` | 681 | 660 | -21 |

- D3 当时四树 **447 文件 / 87,505 LOC**；D4 清理后为 **447 文件 / 87,572 LOC**；Phase 0/1/2 生成表改造后为 **447 文件 / 87,902 LOC**；State Grid 对象表切片后为 **447 文件 / 87,824 LOC**；IDIS P2 修复后当前为 **447 文件 / 87,836 LOC**（`wiring_state.h` 当前 212 行、`test_idis_wiring_power.c` 当前 667 行均为 D4 后值；最终基线以 10.2/3.1 为准）。

### 10.4 遗留与未声称完成项

- **HIL 与 IAR 仍 pending**：没有真实硬件 HIL 测量；未做 IAR 真机/工程生成；stategrid GNU 镜像只是 link-check，运行时时序、保持电容、I2C 最坏耗时/重试与喂狗间隔仍按 `docs/design/timing-budget.md` 保持 HIL pending（不声称 verified）。
- **ESAM/DLMS 端到端**：IDIS `board_esam.c` 已通过 ESAM 驱动与 `nd_crypto_port_t` 实接线；`idis.dlms-end-to-end` 在 `idis_host_runner` 中使用 host ESAM 孪生走 APDU AARQ/AARE、association、AES-GCM 加密封装与篡改/重放拒绝；G3 不再保留该 `deferred`。
- **stategrid `page_write_ms`**：仍走 `board_eeprom.c` 未设置时的 driver 默认 **3 ms**（已登记 D5 intentional diff `storage.eeprom_page_write_ms`；`meter_config.h` 的 5 ms 断言用于 hold-up 约束，两者不一致列入 `timing-budget.md` 待办，D5/D6 未改 board 行为）。
- **stategrid 预算余量仍紧**：ROM 140,399 B（raw limit 140,271 + 128 tolerance）与 RAM+stack 25,448 B（77.7%，ENDSTATE 余 766 B，预算上限余 16 B）已按实测重钉，后续不得增长；增加喂狗点/配置等需先做预算/ADR 决策或等量减重。
- **D5 检查边界**：D5 是静态源码事实抽取与受控复制契约检查，不是通用 C 语义分析器；只覆盖已登记的 pins/clock/storage/startup/page-write/bus/structure 7 维契约。
- **未迁 profiles**：`components/profiles/stategrid_single` 与 `components/profiles/idis_pack3` 仍保留在 `components/`，未迁 `domains/`；未引入统一驱动层、`board_ops`、`device_ops`、设备/板抽象或运行期驱动注册表；整体产品化后续步骤不声称已完成。

### 10.5 D6 收口边界

- D6 基于 `30e27fa3` 仅更新本文档（第 10 节与过时措辞清理）；不改代码、预算、测试语义、持久化字节，不新增可变全局或 exception，不 push。
- 最终收口验证在本文档定稿后重跑完整 `./ci.sh`（Zephyr workspace + 离线 west/PYTHONPATH + cross-compile）以及 D1 覆盖脚本、D2/D5 self-check 与扫描、`check_mutable_globals.py`、`check_doc_evidence.py`、`check_evidence_stale.py`、`generate_status_report.py --verify`、`check_ci_registry.py`。
