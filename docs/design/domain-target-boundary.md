# Domain vs Target 边界台账（D1）

- 基线 HEAD：`972d0b13`（`git log -1 --oneline`）；采样日期：2026-12-17。
- 范围：`targets/metering/stategrid_single`、`targets/metering/idis_single`、`components/profiles/stategrid_single`、`components/profiles/idis_pack3` 四棵树内全部 `.c` / `.h`；不改变代码、预算、测试和构建脚本。
- 本轮已确认原则：不加统一 infra 驱动层/`device_ops`/驱动注册表/bus 抽象；`components/profiles/{stategrid_single,idis_pack3}` 保留为产品 profile 组件，不启动迁移；stategrid 冻结 legacy 目录禁止新增协议/业务功能，不做大搬迁；第 1/2 步不得新增可变全局或 `mutable_globals_exceptions`，且必须保持持久化字节兼容。
- 词表：`keep`（源留原 owner，正常维护但受门禁约束）、`freeze`（stategrid legacy target-owned 冻结目录）、`extract`（D3 从 target 抽纯业务规则到 `domains/`）、`controlled-copy`（两 target 各自保有 board 文件，按 D5 契约检查漂移）。

## 1. 依赖规则（逐行引用）

- `R-C`（components profile）：只可 include `domains/*`、`components/*` 和本 profile 头文件；禁止 `targets/*`、`infra/soc/*`、OS 头；端口由消费者定义；本轮 profiles 留在 `components/profiles/`，不迁 domains。
- `R-T`（target runtime/board）：只可 include `domains/*`、`components/*`、`infra/*` 和本 target 内头文件；禁止引用其他 target；board 只通过本 target 的 pins/driver/board_state；禁止统一 `device_ops`/驱动注册表/bus 抽象；新增状态进组合根静态不透明实例，不新增可变全局或 exception。
- `R-TF`（stategrid 冻结 legacy target 目录）：依赖方向同 `R-T`，但行为冻结；禁止新增协议/业务功能或顺手重构；必要修复只能走 D2 allowlist（理由 + 日期 + 文件清单/LOC 不增长）；第 1 步允许的运行时/存储/电源修复需逐项记录并复核，本次 D1 基线冻结目录无第 1 步代码修改。
- `R-TG`（generated）：遵循所属 plane 规则；由 schema/generator 生成，禁止手改；由 `check_protocol_size.py`、`hx schema verify`、`test_schema_generated.c`/`test_param_table_check.c` 把关。
- `R-B`（board controlled-copy）：依赖方向同 `R-T`；两计量 target 的同名 board 文件是受控副本，不共享驱动框架；D5 用静态/契约漂移检查覆盖引脚、时钟、存储布局、启动行为、EEPROM 页参数和总线模式，并输出 intentional-diff 清单。
- `R-TT`（target tests）：仅测试构建，不进入产品固件源；可调用被测 target/profile/domain 接口；由 `tools/module_test_owners.txt` 登记测试归属；替身不得进入产品源。


## 2. stategrid 冻结 legacy target-owned 目录与第 1 步允许项

冻结目录清单（位于 `targets/metering/stategrid_single/`，与已确认基线一致）：

`protocol645/`、`protocol698/`、`app/apps/`、`app/events/`、`app/freeze/`、`app/metering/`、`app/protocol/`、`app/tariff/`、`app/adapters/`、`security/`、`tools/`。

冻结规则：

1. 禁止新增协议/业务功能、顺手重构或扩大依赖；文件集合与逻辑行数不得增长。
2. 任何必要修改必须走 D2 的 allowlist（路径、理由、日期；必要时附测试与预算证据），且不得破坏持久化字节兼容。
3. `ctl_11_read03.c` 仍在冻结目录内，但已被 `tools/module_excludes.txt` 标为 `not-in-shipping-image`，不在当前产品链接源中。
4. 未列入冻结清单的 stategrid target 目录（`app/` 根、`app/display/`、`app/wiring/`、`board/`、`firmware/gnu/`、`tests/unit/`、`upgrade/`）按表中 `keep`/`controlled-copy`/`R-TT` 管理，不属于可自由扩 scope 的协议业务区。
5. 第 1 步已允许的运行时/存储/电源修复范围仅指运行时状态机、掉电保存/恢复、存储所有权与看门狗相关、逐项记录的修复；本 D1 基线的冻结目录没有第 1 步修改（第 1 步 stategrid 落盘只有 `docs/design/timing-budget.md` 与 `board/meter_config.h` 注释，后者不在冻结目录）。后续若在冻结目录做此类修复，仍按逐项记录或 allowlist 处理。

## 3. 基线指标（当前树；D1 在 972d0b13 采样，D3/D4 后更新 LOC）

### 3.1 四棵树文件数、LOC、可变全局与测试

| 树 | `.c/.h` 文件数 | LOC（`wc -l`/换行数） | mutable globals（entries / files） | 树内 `test_*.c` |
| --- | ---: | ---: | ---: | ---: |
| `targets/metering/stategrid_single` | 205 | 44,286 | 2 / 1 | 17 |
| `targets/metering/idis_single` | 95 | 16,143 | 9 / 2 | 40 |
| `components/profiles/stategrid_single` | 59 | 11,590 | 0 / 0 | 0 |
| `components/profiles/idis_pack3` | 88 | 15,553 | 0 / 0 | 0 |
| **合计** | **447** | **87,572** | **11 / 3** | **57** |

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
- IDIS 实测/有效 ROM 上限（含 128 B LTO tolerance）：裸机 POLL `90,120 B`、裸机 IRQ `91,708 B`、FreeRTOS POLL `96,144 B`、FreeRTOS IRQ `96,696 B`；对应 raw limit `89,992 / 91,580 / 96,016 / 96,568 B`。RAM+stack：`41,900 / 43,444 / 47,968 / 50,520 B`；最紧余量 `5,704 B`（距 `102,400 B` 硬上限）。
- stategrid GNU link-check：ROM load span `191,652 B`（limit `191,524 B` + `128 B` tolerance，0 B 余量；仍在 W0-02 原 191,736 B 上限内，余 84 B）；静态 RAM `24,800 B`，最坏栈 `1,412 B`，RAM+stack `26,212 B`（80.0%，距 26,214 B ENDSTATE 上限 2 B）。
- 状态绑定：`status.json` 的 `elf_budgets_sha256` 由 18 镜像 `tools/check_elf_budgets.py --build-root ... --json` 生成并 `generate_status_report.py --verify` 校验；本轮 D1 不改这些文件。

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

### 4.2 `targets/metering/idis_single`（95 files / 16,143 LOC）

| 目录 | 文件清单 | files / LOC | plane | owner | 处置 | 依赖规则 | 测试归属 |
| --- | --- | ---: | --- | --- | --- | --- | --- |
| `targets/metering/idis_single/app` | FreeRTOSConfig.h, app_core.c, app_core.h, board_ports.c, board_ports.h, entry_baremetal.c, entry_freertos.c, image_stub.c, startup.c, time_link_instance.c, wiring_comm.c, wiring_idis.h, wiring_power.c, wiring_state.c, wiring_state.h, wiring_storage.c | 16 / 2000 | targets | target.metering.idis_single | keep | R-T | `tests/unit/test_idis_app_core.c`、`test_brownout_delta.c`、`test_power_timebase.c`、`test_power_failure.c`、`test_async_storage.c`；target `tests/unit/test_idis_*.c`；IDIS acceptance |
| `targets/metering/idis_single/app` | wiring_metering.c | 1 / 251 | targets | target.metering.idis_single | keep（D3 已完成纯规则下沉；本文件保留测量/存储绑定） | R-T | `tests/unit/test_brownout_delta.c`（domain 纯规则）、`test_idis_energy_pulse_rate.c`、`test_idis_energy_commit.c`、`test_idis_wiring_power.c` |
| `targets/metering/idis_single/board` | board_eeprom.c, board_eeprom.h, board_esam.c, board_esam.h, board_flash.c, board_flash.h, board_io.c, board_io.h, board_rn8209.c, board_rn8209.h, board_state.h, board_transport.c, board_transport.h, board_transport_soc.c, esam_pins.c, esam_pins.h, iic_driver.c, iic_driver.h, iic_pins.c, iic_pins.h, meter_config.h, meter_status.h, pin_ops.h, relay.c, relay_config.h, relay_pins.c, relay_pins.h, rn8209_pins.c, rn8209_pins.h, spi_driver.c, spi_driver.h, spi_pins.c, spi_pins.h, time_link_instance.h, uart_driver.c, uart_driver.h, uart_pins.c, uart_pins.h | 38 / 2799 | targets | target.metering.idis_single | controlled-copy | R-B | `tests/unit/test_idis_board_eeprom_state.c`、`test_idis_board_esam_state.c`、`test_idis_board_flash_state.c`、`test_idis_board_transport_context.c`、`test_idis_uart_descriptor.c`；共享 `test_eeprom.c`、`test_nor_flash.c`、`test_rn8209.c`、`test_board_transport.c`；D5 契约 |
| `targets/metering/idis_single/tests/unit` | test_alarm_state.c, test_event_desc.c, test_idis_access.c, test_idis_association.c, test_idis_calendar.c, test_idis_calibration.c, test_idis_clock.c, test_idis_demand.c, test_idis_disconnect.c, test_idis_dlms_wiring.c, test_idis_energy_commit.c, test_idis_energy_pulse_rate.c, test_idis_energy_store.c, test_idis_event_path.c, test_idis_extended.c, test_idis_function.c, test_idis_image.c, test_idis_limiter.c, test_idis_mbus.c, test_idis_monitor.c, test_idis_pq.c, test_idis_pq_params.c, test_idis_profile_path.c, test_idis_profile_table.c, test_idis_profile_window.c, test_idis_push.c, test_idis_register.c, test_idis_registry.c, test_idis_scheduler.c, test_idis_script_table.c, test_idis_setup.c, test_idis_single_action.c, test_idis_special_days.c, test_idis_wiring_power.c, test_profile_power_loss.c, test_profile_ring_property.c, test_profile_store.c, test_profile_store_read_count.c, test_profile_wear.c, test_sector_store_window.c | 40 / 11093 | tests | nd-profiles-idis（module_test_owners） | keep | R-TT | 自持：40 个 `test_*.c`；由 `tests/host/idis_host_main.c` 与 `targets/metering/idis_single/tests/acceptance/` 组成 host/验收 lane |

### 4.3 `components/profiles/stategrid_single`（59 files / 11,590 LOC）

| 目录 | 文件清单 | files / LOC | plane | owner | 处置 | 依赖规则 | 测试归属 |
| --- | --- | ---: | --- | --- | --- | --- | --- |
| `components/profiles/stategrid_single/include` | app_config.h, context_view.h, demand_adapter.h, display_applications.h, dl698_report_adapter.h, dl698_report_port.h, event_data_port.h, fr_645_report.h, freeze_applications.h, freeze_data_port.h, gs_record.h, message.h, meter_flags.h, meter_wire_status.h, nd_sg_generated.h, port.h, resource_blocks.h, resource_ids.h, tariff_applications.h | 19 / 1326 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-C | stategrid target tests + 共享 `test_freeze_*.c`、`test_event_*.c`、`test_display_*.c`、`test_meter_base_port.c`、`test_nd698_*.c`、`test_nd645_*.c`、`test_host_composition.c` |
| `components/profiles/stategrid_single/object` | nd_obj_capture.c, nd_obj_control.c, nd_obj_demand.c, nd_obj_energy.c, nd_obj_event.c, nd_obj_freeze.c, nd_obj_freeze.h, nd_obj_freeze_key.c, nd_obj_meter_type.c, nd_obj_meter_type.h, nd_obj_model.h, nd_obj_monitor.c, nd_obj_other.c, nd_obj_parameter.c, nd_obj_record.c, nd_obj_record.h, nd_obj_variable.c, nd_obj_variable_set.c | 18 / 4525 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-C | `test_nd698_*.c`、`test_dl645_*.c`、`test_event_*.c`、`test_freeze_*.c`、`test_parameter_store.c`、`test_param_table_check.c`、`test_schema_generated.c` |
| `components/profiles/stategrid_single/object/generated` | nd_obj_catalog_ids.h, nd_obj_dispatch.c, nd_persist_layout.h, nd_persist_migrate.c, nd_schema_compliance.h, nd_sg645_table.c | 6 / 2514 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-TG | `test_schema_generated.c`、`test_param_table_check.c`、`tools/checks/check_protocol_size.py` |
| `components/profiles/stategrid_single/object/param_generated/item` | stategrid_parameter_item_param_table.h | 1 / 818 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-TG | `test_param_table_check.c`、`test_schema_generated.c`；stategrid parameters acceptance |
| `components/profiles/stategrid_single/object/param_generated/item_1` | stategrid_parameter_item_1_param_table.h | 1 / 210 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-TG | `test_param_table_check.c`、`test_schema_generated.c`；stategrid parameters acceptance |
| `components/profiles/stategrid_single/persistence` | legacy_control_block.h, legacy_energy_codec.c, legacy_energy_codec.h, legacy_energy_layout.h, legacy_energy_record.h, legacy_energy_store.c, legacy_energy_store.h, legacy_tariff_ids.h, legacy_tariff_parser.c, legacy_tariff_parser.h, meter_base_view.h, meter_record.h | 12 / 2098 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-C | `test_legacy_energy_codec.c`、`test_legacy_energy_store.c`、`test_legacy_tariff_parser.c`、`test_file_persistence.c`、`test_energy_snapshot_adoption.c`、`test_metering_energy_*.c`、`test_pulse_store_*.c` |
| `components/profiles/stategrid_single/protocol698` | factory_cfg.h, nd698_legacy.h | 2 / 99 | components | profiles.stategrid_single（module nd-profiles-stategrid） | keep | R-C | `test_nd698_*.c`、`test_dl698_*.c`、`test_param_table_check.c`、`test_composition_metering.c` |

### 4.4 `components/profiles/idis_pack3`（88 files / 15,553 LOC）

| 目录 | 文件清单 | files / LOC | plane | owner | 处置 | 依赖规则 | 测试归属 |
| --- | --- | ---: | --- | --- | --- | --- | --- |
| `components/profiles/idis_pack3/cosem` | nd_alarm_state.c, nd_alarm_state.h, nd_clock_port.h, nd_cosem_classes.h, nd_cosem_port.c, nd_cosem_port.h, nd_idis_average.c, nd_idis_average.h, nd_idis_calibration.c, nd_idis_calibration.h, nd_idis_capture.c, nd_idis_capture.h, nd_idis_dlms.c, nd_idis_dlms.h, nd_idis_energy_store.c, nd_idis_energy_store.h, nd_idis_event.c, nd_idis_event.h, nd_idis_event_desc.c, nd_idis_event_desc.h, nd_idis_event_map.c, nd_idis_event_map.h, nd_idis_mbus.c, nd_idis_mbus.h, nd_idis_objects.h, nd_idis_pq.c, nd_idis_pq.h, nd_idis_profile.c, nd_idis_profile.h, nd_idis_profile_table.c, nd_idis_profile_table.h, nd_idis_profiles.c, nd_idis_profiles.h, nd_idis_registry.c, nd_idis_registry.h, nd_idis_scheduler.c, nd_idis_scheduler.h, nd_measurement_port.h, nd_profile_store.c, nd_profile_store.h | 40 / 4985 | components | profiles.idis_pack3（module nd-profiles-idis） | keep | R-C | target `tests/unit/test_idis_*.c`、共享 `test_profile_*.c`、`test_pulse_store_*.c`、`test_alarm_state.c`、`test_event_desc.c`、`test_energy_set.c` |
| `components/profiles/idis_pack3/cosem/classes` | nd_ic_association.c, nd_ic_association.h, nd_ic_calendar.c, nd_ic_calendar.h, nd_ic_clock.c, nd_ic_clock.h, nd_ic_data.c, nd_ic_data.h, nd_ic_demand.c, nd_ic_demand.h, nd_ic_disconnect.c, nd_ic_disconnect.h, nd_ic_extended_register.c, nd_ic_extended_register.h, nd_ic_function_control.c, nd_ic_function_control.h, nd_ic_image_transfer.c, nd_ic_image_transfer.h, nd_ic_limiter.c, nd_ic_limiter.h, nd_ic_mbus_client.c, nd_ic_mbus_client.h, nd_ic_mbus_port_setup.c, nd_ic_mbus_port_setup.h, nd_ic_mbus_value.c, nd_ic_mbus_value.h, nd_ic_profile_generic.c, nd_ic_profile_generic.h, nd_ic_push.c, nd_ic_push.h, nd_ic_register.c, nd_ic_register.h, nd_ic_register_activation.c, nd_ic_register_activation.h, nd_ic_register_monitor.c, nd_ic_register_monitor.h, nd_ic_script_table.c, nd_ic_script_table.h, nd_ic_setup.c, nd_ic_setup.h, nd_ic_single_action.c, nd_ic_single_action.h, nd_idis_setup_table.h | 43 / 9989 | components | profiles.idis_pack3（module nd-profiles-idis） | keep | R-C | target `tests/unit/test_idis_*.c`（COSEM class 覆盖）、共享 `test_dlms_*.c`、`test_profile_generic.c`、`test_profile_status.c`、`test_axdr.c` |
| `components/profiles/idis_pack3/mapper_idis` | nd_idis_energy.c, nd_idis_energy.h, nd_idis_ids.c, nd_idis_ids.h | 4 / 383 | components | profiles.idis_pack3（module nd-profiles-idis） | keep | R-C | `test_idis_dlms_wiring.c`、`test_idis_access.c`、`test_idis_event_path.c`、`test_schema_generated.c`；IDIS acceptance |
| `components/profiles/idis_pack3/mapper_idis/generated` | nd_idis_obis_table.h | 1 / 196 | components | profiles.idis_pack3（module nd-profiles-idis） | keep | R-TG | `test_schema_generated.c`、`tools/checks/check_protocol_size.py` |

<!-- D1_FILE_TABLE_END -->

## 5. D3 / D4 / D5 出口

- **D3 纯规则下沉出口**：从 `targets/metering/idis_single/app/wiring_metering.c` 抽出 brownout delta 计数/饱和加法（以及 `brownout_count_pulse` 的槽位 fold 纯规则）到 `domains/common/brownout_delta`；target 只保留测量、pulse store、能量账与硬件存储绑定；不得引入平台/OS 头或改变持久化字节；目标文件 LOC 下降，domain 单测 + IDIS unit/acceptance/ELF 预算全部通过。D3 已完成，见第 7 节。
- **D4 可变全局清理出口**：以第 3.2 节 32 条 / 10 文件为输入，逐文件分类为“可消除”与“必要静态（RTOS 内核/任务栈/TCB 或组合根静态根存储）”；按文件小批次清理，每批 `mutable_globals_baseline` 净减少、无新增 exception、`domains/` 与 `components/` 保持 0，必要静态条目在台账逐条写理由且总数非增，全量门禁通过。D4 已完成，见第 8 节。
- **D5 板级受控复制一致性出口**：保留两 target 各自 `board/`、不共享驱动框架；新增静态/契约漂移检查（引脚、时钟、存储布局、启动行为、EEPROM `page_write_ms`/页参数、总线模式），输出 intentional-diff 清单；检查器自检负例通过；两产品构建、验收和 ELF 预算通过，且无 `board_ops` 或运行期分发。
- D1 只落台账与可复核脚本/命令，不改代码/预算/测试；D2 冻结/漂移门禁已接入，见第 6 节。

## 6. D2 冻结与漂移门禁（已接入）

- 工具与基线：`tools/checks/check_domain_target_drift.py` 读取 D1 冻结基线 `tools/checks/domain_target_drift_baseline.txt` 和 allowlist `tools/checks/domain_target_drift_allowlist.txt`（当前 1 条例外：D4 将 `protocol645/upgrade_645_97.c` 的 `image_read_id_proc` 行指针改为 const，文件集合与逻辑行未变）；CI 共享检查 lane 为 `tools/ci_matrix.py` 的 `check:domain-target-drift`，已由 `tools/checks/check_ci_registry.py` 校验注册。
- 逻辑行定义（D2 口径）：去掉 C 注释（`/*...*/`、`//...`）并拼接反斜杠续行后的非空行数；D1 表使用物理 LOC/`.c/.h` 计数，两者口径不同。冻结目录共 **91 个文件**（90 个 `.c/.h` + 生成的 `protocol645/generated/nd_sg645_record_table.inc`）/ **24,671 逻辑行**：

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

- 冻结规则执行：文件集合必须与基线完全一致（新增或删除失败）；每个文件逻辑行不得超过基线；内容 SHA-256 改变必须有合法 allowlist 条目（`path<TAB>reason<TAB>YYYY-MM-DD`，路径必须存在于冻结基线、理由非空、日期合法），且 allowlist 不改变文件集合/LOC 上限。
- Profiles 规则执行：`components/profiles/stategrid_single` 与 `components/profiles/idis_pack3` 必须仍为真实目录；基线 147 个 `.c/.h`（59 + 88）必须留在原处且不得为 symlink；`domains/` 不得出现 `profiles`/`stategrid_single`/`idis_pack3`/`nd-profiles-*` 路径、profile symlink 别名或 include 重定向。
- 可变全局执行：复用 `tools/checks/check_mutable_globals.py` 的实际扫描（`names()`），四树上限 stategrid `2/1`、idis `9/2`、profiles `0/0` 与 `0/0`（entries/files）；`tools/mutable_globals_exceptions.txt` 不得出现任何计量树条目（当前 0）。
- 自检（每次运行内嵌，CI 不传 `--self-check`）：干净 fixture 通过；负例覆盖冻结目录新增文件、冻结逻辑行增长、未登记 allowlist 修改、合法 allowlist 正例、profile 目录迁移、`domains` profile 别名、可变全局条目增长、可变全局文件数增长、profile 可变全局增长和计量树 exception 条目。当前实跑：`domain-target drift self-check ok`；仓库扫描输出 `domain-target drift ok (frozen 91 files / 24671 logical lines; stategrid 2/1, idis 9/2, profiles 0/0 and 0/0)`。
- 范围约束：D2 不改 D3/D4/D5 代码、ELF 预算或测试语义；D3/D4/D5 仍未开始。

## 7. D3 纯规则下沉落地状态（已完成）

- 已从 `targets/metering/idis_single/app/wiring_metering.c` 删除 `brownout_count_add` / `brownout_count_pulse` 实现；新纯规则 API 位于 `domains/common/brownout_delta.h/.c`：
  - `nd_brownout_delta_count_add(uint16_t current, uint32_t add)`：饱和到 `0xFFFF`（含 `UINT32_MAX` 不 32-bit 回绕）。
  - `nd_brownout_delta_count_slot(delta, direction, slot, count)`：`direction` 为 0（FWD）/非 0（REV）；越界 slot（`>= ND_BROWNOUT_PULSE_SLOTS`）忽略并返回 0，否则按方向分槽饱和累加并返回 1。
  - `nd_brownout_delta_count_pulse(delta, direction, tariff, count)`：tariff 0（total）或 `>= ND_BROWNOUT_PULSE_SLOTS` 折到 slot 1（与 `nd_energy_pulse_tariff` 一致），再调用 slot 规则。
  - `nd_brownout_delta_merge_lanes(delta, counts[ND_BROWNOUT_DELTA_PULSE_LANES])`：按 `lane = (tariff - 1) * 2 + (reverse ? 1 : 0)` 逐 lane 合并 replay 增量并饱和累加。
- 依赖说明：`brownout_delta.h` 不 include `pulse_lane.h`/`energy.h`；虽然允许引用 domain 头，但 `check_units` 禁止 `domain.common -> domain.metering` 环（`domain.metering -> domain.common` 已经由 `demand_history.h -> calendar.h` 建立）。API 因此用 `uint8_t direction/tariff` 与固定 24 lane 参数，tariff/lane 映射在 `brownout_delta.c` 内镜像实现，并由 domain 测试对 `pulse_lane.h` 的 `nd_energy_pulse_tariff` 全 256 个 tariff 与全 24 lane 逐项交叉校验；`wiring_power.c` 用 `_Static_assert` 绑定 `ND_PULSE_LANES == ND_BROWNOUT_DELTA_PULSE_LANES`。没有引入 `components/`、`targets/`、`infra/` 或 OS 头；所有函数只操作传入 `nd_brownout_delta_t *`/参数，不访问 `idis_storage()` 或任何 target 全局；128 B 布局、字段偏移、CRC 语义未变。
- 调用方：`wiring_metering.c` 调用 `nd_brownout_delta_count_pulse(..., direction == ND_ENERGY_REVERSE ? 1u : 0u, tariff, 1u)`；`wiring_power.c` 的 `brownout_seed_live` 调用 `nd_brownout_delta_merge_lanes`，`brownout_recover` 的 energy/journal 绑定保持不变；`wiring_state.h` 删除两条 target 私有规则声明；`test_idis_wiring_power.c` 的替身改为调用 domain API，原 9 用例保留。
- LOC 变化：`wiring_metering.c` 273 → 251（-22）；`wiring_power.c` 457 → 448（-9）；`wiring_state.h` 208 → 206（-2）；`domains/common/brownout_delta.c` 130 → 181（+51）；`domains/common/brownout_delta.h` 72 → 90（+18）；`tests/unit/test_brownout_delta.c` 138 → 287（+149，新增 4 组 domain 纯规则用例）；`test_idis_wiring_power.c` 681 → 660（-21）。当时四树 447 files / 87,505 LOC（当前值见 3.1）；D2 冻结基线 91 files / 24,671 logical lines 与 profiles 147 files 未变，D2 门禁仍通过。
- 实测证据：`test_brownout_delta` 新增饱和边界、FWD/REV slot、tariff 映射与越界忽略、多次累加与 replay 合并用例；`test_idis_wiring_power` 原 9 用例通过；host ctest 188/188、strict 186/186、IDIS 验收 17/17；IDIS ROM 重新绑定 89,540 / 91,164 / 95,424 / 96,016 B（RAM+stack 41,804 / 43,348 / 47,892 / 50,444 B）；formal brownout delta 251 properties、pulse header 1863 properties，`tools/check_formal.sh --strict` 通过。D3 未改 D4/D5 代码；D4/D5 未开始。

## 8. D4 可变全局清理落地状态（已完成）

- 批次与数字（entries/files）：

| 时点 | IDIS | stategrid | 四树合计 | 全仓 |
| --- | ---: | ---: | ---: | ---: |
| D4 输入（D1 3.2） | 21 / 6 | 11 / 4 | 32 / 10 | 107 / 45 |
| 第 1 批（`78f7a522`，IDIS） | 9 / 2 | 11 / 4 | 20 / 6 | 95 / 41 |
| 第 2 批（`2ea7aeaa`，stategrid） | 9 / 2 | 2 / 1 | 11 / 3 | 86 / 38 |

- `domains/` 与 `components/` 保持 0；`tools/mutable_globals_exceptions.txt` 无新增计量树条目；`tools/mutable_globals_baseline.txt` 全程只有移除和行号漂移。
- D2 漂移门禁 `MUTABLE_LIMITS` 与自检 fixture 已同步为 stategrid `2/1`、idis `9/2`、profiles `0/0` and `0/0`；`protocol645/upgrade_645_97.c` 的 const 化通过 `domain_target_drift_allowlist.txt` 登记（文件集合/逻辑行未变），D2 扫描输出 `stategrid 2/1, idis 9/2, profiles 0/0 and 0/0`。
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
- 持久化字节/布局与 D5 板级行为未改；未迁 profiles、未引入统一驱动模型；D5 未开始。
- 最终门禁与预算证据：`./ci.sh` 全绿（`== all targets ok ==`；环境：Zephyr workspace + 离线 west/PYTHONPATH + cross-compile 工具链）；host ctest 188/188、strict ASan/UBSan 186/186、IDIS 验收 17/17；IDIS 4 固件 ROM 90,120 / 91,708 / 96,144 / 96,696 B 与 RAM+stack 41,900 / 43,444 / 47,968 / 50,520 B；stategrid ROM 191,652 B（raw limit 191,524 + 128 tolerance）/ static RAM 24,800 B / stack 1,412 B / RAM+stack 26,212 B = 80.0%（2 B ENDSTATE 余量）；`check_elf_budgets.py` 全 18 镜像与 `generate_status_report.py --verify` 通过；`FORMAL_JOBS=2 tools/check_formal.sh --strict` → `formal: ok`（brownout delta 251、pulse header 1863 properties）；evidence revisions `adapters-rewrite 47` / `acceptance-matrix 60`；`user_alloc_baseline.txt` 因 `legacy_energy_store.c energy` 符号消失而清空并同步（0 entries）；`mutable globals ok (86 entries in 38 files, 28 in headers)`；D2 drift 扫描通过（frozen 91 / 24,671；stategrid 2/1、idis 9/2、profiles 0/0 ×2）。首次 `./ci.sh` 仅因上述 `user_alloc_baseline` 旧条目与随之未生成的 `elf-budgets.json` 失败，更新后第二次全量通过。
