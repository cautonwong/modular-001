# 排查并重钉 ROM/RAM/栈预算

适用：修改固件、board、生成表或工具链后，需要确认 ELF 预算，或预算净降后更新台账与 `status.json`。预算含义与三项功耗/时间预算见 [timing-budget.md](../design/timing-budget.md)，D1/D2/D6 台账见 [domain-target-boundary.md](../design/domain-target-boundary.md)。

## 1. 读取实测报告

先构建目标，再运行预算检查。全量构建示例：

```sh
./ci.sh
```

CI 末尾的 `check:elf-budgets` lane 调用：

```sh
python3 tools/check_elf_budgets.py --build-root build --json build/elf-budgets.json
```

只检查一个镜像时使用 `--only`。目标名来自 `tools/elf_budgets.toml` 的 `[[target]] name`。

```sh
python3 tools/check_elf_budgets.py --build-root build --only stategrid_gnu_linkcheck
```

需要查看最坏栈调用链时打开 `CHECK_ELF_DEBUG=1`。

```sh
CHECK_ELF_DEBUG=1 python3 tools/check_elf_budgets.py --build-root build --only stategrid_gnu_linkcheck
```

报告字段判读：

- `ROM load span ... / limit ... + tolerance ... (headroom ... B)`：ROM 是已加载 section 的 LMA 跨度，等于 `.bin` 大小。有效上限是 `rom_limit + rom_tolerance`。
- `rom_tolerance`：IDIS 各 lane 使用 `128 B`，只为覆盖 LTO 分区哈希差异。它不是新增功能的增长额度。IDIS 另有 100 KiB 硬上限，见 `tools/checks/check_idis_firmware.py` 的 `ROM_BYTES = 100 * 1024` 与 `targets/metering/idis_single/build/idis.ld` 的链接断言。
- `static RAM` 与 `worst-case stack`：栈来自 `.su` frame 与 `.ci` 调用图的最长路径，另加 ISR 嵌套。`task` 行检查 RTOS 任务栈符号与 `task_context_frame`。
- `unresolved_indirect_calls N`：列出寄存器间接调用点。间接调用会切断静态栈调用边。新增计数或调用者时，先消掉函数指针调用，或给出独立证明。
- `recursion edges`、`unbounded recursion edges`、`unbounded dynamic stack`、`reachable functions without a stack frame`、`writable symbols ... outside targets/baseline` 都会失败。先修根因。
- 缺少 `.ci` 侧车时报 `.su files have no sibling .ci`。重新构建目标，避免复用缺侧车的 ccache 产物。
- 当前 stategrid 实测基线：ROM load span `141,800 B`，`rom_limit = 141,672`，`rom_tolerance = 128`；static RAM `24,176 B`，worst stack `1,288 B`，RAM+stack `25,464 B`，`ram_limit = 25472`，余 `8 B`（ENDSTATE 80% 上限 26,214 B 仍余 750 B）。新增代码不得再增长这两项。
- 完整运行还会检查 `tools/user_alloc_baseline.txt` 的陈旧条目。`--only` 会跳过这项检查。收尾时必须跑全量。

stategrid 新增存储注册或元数据块时，`targets/metering/stategrid_single/app/ram_budget.h` 的 `STG_RAM_METADATA_BLOCKS` 与 `STG_RAM_METADATA_DEVICES` 必须同步。运行 `python3 tools/checks/check_ram_budget_counts.py` 验证。

## 2. 只降不升规则

- `tools/elf_budgets.toml` 的 ceilings 只降不升。需要提高 ceiling 时，先在所属 wave 记录等量减重或批准，再改数字。
- 预算净降时，把 ceiling 降到新的实测值。不要把释放出的空间留作无记录的 remeasure。
- `128 B` LTO tolerance 只吸收 LTO 分区哈希引起的跨 checkout 波动。不要把新功能增长记到 tolerance。
- 100 KiB IDIS 硬上限不变。`tools/checks/check_rom_budget_docs.py` 校验链接脚本与文档中的 `100 KiB` 字样。
- `ram_limit` 是 RAM+stack 的硬上限。`ram_usage_percent = 80` 是 ENDSTATE 80% 目标。stategrid 当前为 `77.7%`（25,464 B），距 ENDSTATE 80% 上限 26,214 B 余 750 B，后续不得增长。

## 3. 预算净降后的联动顺序

按以下顺序改。每一步都保持数字一致，最后再跑全量门禁。

1. `tools/elf_budgets.toml`
   - 把受影响 `[[target]]` 的 `rom_limit` 改为 `实测 ROM - rom_tolerance`。IDIS 保留 `rom_tolerance = 128`。其他架构保持原 tolerance。
   - 把 `ram_limit` 改为新的实测 RAM+stack。`ram_bytes` 是物理 RAM 容量，不变就不要改。
   - 在对应 target 的注释中记录实测值和这次减重来源。
2. `targets/metering/idis_single/product.toml` 与 `targets/metering/stategrid_single/product.toml`
   - 更新对应 `[budgets.<image>]`。`rom_bytes` 必须等于 `tools/elf_budgets.toml` 的 `rom_limit + rom_tolerance`。
   - `ram_bytes` 必须等于 `tools/elf_budgets.toml` 的 `ram_bytes`。`stack_bytes` 与 `wcet_us` 只在产品预算决策变化时改。
   - 运行 `python3 tools/product_manifest.py --check-all`。`rom_bytes`/`ram_bytes` 不一致会失败。
3. `tools/generate_status_report.py`
   - 更新 `DEFAULT_ELF_BUDGETS` 中受影响的 `rom_span`。stategrid 同时更新 `static_ram`、`worst_stack`、`total_ram`、`ram_percent`。
   - G3 证据文本与 ADR-0008 deferred 说明从这里取数。`measurement_digest` 哈希除 `elf_sha256` 外的所有预算数字。改数字后必须重写 `status.json`。
4. `status.json`
   - 不手工编辑。先确保 `build` 是本次新生构建产物，再执行：

     ```sh
     python3 tools/check_elf_budgets.py --build-root build --json build/elf-budgets.json
     python3 tools/generate_status_report.py --write --elf-budgets-json build/elf-budgets.json
     python3 tools/generate_status_report.py --verify --elf-budgets-json build/elf-budgets.json
     ```

   - 预期输出 `wrote status.json` 与 `status.json: hfp-status-v0.8 ok`。
5. `docs/ROADMAP.md`
   - 更新当前基线中的 ROM 账与 IRQ 有效上限。同步 headroom 与 raw limit。
6. `docs/design/domain-target-boundary.md`
   - 更新第 3.3 节包络值、第 10.2 节最终基线与本轮 wave 记录。确认第 3.1 节 LOC 未变或同步更新。
   - 运行 `python3 tools/check_doc_evidence.py`，确保没有旧数字与失效链接。

## 4. 收口校验

```sh
python3 tools/check_elf_budgets.py --build-root build --json build/elf-budgets.json
python3 tools/product_manifest.py --check-all
python3 tools/generate_status_report.py --verify --elf-budgets-json build/elf-budgets.json
python3 tools/checks/check_ram_budget_counts.py
python3 tools/check_doc_evidence.py
./ci.sh
```

常见预算失败：

- `ROM ... > limit ... + tolerance ... by N B`：实测 ROM 超出有效上限。先减重，再按第 3 节重钉。
- `RAM+stack ... > ceiling ... by N B` 或 `is ...% > 80%`：栈或 static RAM 增长。用 `CHECK_ELF_DEBUG=1` 找最坏路径或 RAM breakdown。
- `status.json was not written from this ELF budget file`：`status.json` 与本次 `--json` 文件不同步。重跑第 3 节第 4 步。
- `product_manifest` 报 `rom_bytes ... != elf budget ...`：product.toml 与 `tools/elf_budgets.toml` 不一致。同步第 3 节第 2 步。
