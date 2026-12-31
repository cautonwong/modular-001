# 下一阶段路线图

日期：2026-12-21
基线：2026-12-21 当前 `main`（`ENDSTATE.md v0.8` 与 `ADR-0011`）。数字以 `./ci.sh` 和各 checker 的实测输出为准。

## 1. 目标

按 [ENDSTATE.md](../ENDSTATE.md)（v0.8）与 [ADR-0011](adr/0011-endstate-v08-100k-c11-tables.md)，将 `modular-001` 收敛到零妥协的计量平台终态：

- **守住 100 KiB 硬红线**：国网单相表从当前 `132,050 B` 系统性拆解并打进 `< 100 KiB`（`102,400 B`），IDIS 4 条镜像继续守住 `< 100 KiB`。
- **业务语义等价取代文件冻结**：退役 D2 91 文件静态冻结墙，以 169 行验收矩阵（143 `@case`）与 172 B EEPROM 字节兼容作为唯一语义契约，自由删除并重写遗留代码。
- **两层静态 C11 分发并退役 `hx`**：80% 常规对象映射直接写 C11 `static const` 紧凑表或 X-宏并由 C 单测锁死有序与边界；20% 特殊协议 ID 通过 `op_id` 静态 `switch` 调用 `components/services/` 共享领域编排函数，退役外部 Rust `hx` 工具链。
- **聚焦真实生产验证**：移除 RTEMS 与 Renode 占位项，闭合 IDIS ESAM/DLMS 端到端接线与 `app <= 1,500 LOC`，清零 `status.json` 中全部 `deferred` 与 `pending_tool` 条目。

硬约束：只做本地提交，不 push 远端。

## 2. 当前基线（2026-12-21）

- 13 个 module（`modules/*/module.cmake`）、74 个 unit；6 个固件产品（`targets/*/*/product.toml`）；186 个 `test_*.c` 单测文件。
- `./ci.sh`：192 个 host ctest（190 单测 + 2 仿真）、strict 189；IDIS 验收 17/17；stategrid 验收矩阵 169 行（A=139、X=30，143 个 `@case`）。
- 形式化：16 到 17 个 CBMC 证明入口、18 个变异负例、6 个 TLA+ 模型、6 个 trace replay、13 个 libFuzzer 目标（各 10,000 runs），`formal: ok`。
- 棘轮：可变全局 `domains/` 与 `components/` 均为 `0`，全仓基线 86 条（`infra/` 43、`targets/` 35、`tests/` 8）；转换告警 0；unused-result 丢弃 0；product-link 源例外 0；reachability 例外 0。
- IDIS ROM（pinned Zephyr SDK 1.0.1 arm-zephyr-eabi GCC 14.3.0，100 KiB / 102,400 B 硬上限）：裸机 POLL `90,480`、裸机 IRQ `92,072`、FreeRTOS POLL `95,200`、FreeRTOS IRQ `97,048 B`，最紧余量 `5,352 B`；`app/` 装配代码物理 `1,887` 行（去注释与纯大括号逻辑行 `1,378` 行，P10-M2-4a 接入 M2 调度/看门狗/异步队列后）。
- State Grid ROM（`stategrid_gnu_linkcheck`）：实测 `132,050 B`（较 `170,887 B` 净降 `38,837 B`；其中干净架构层加双协议帧引擎与运行库约 `50 KiB`，含 P10-M0-1 安全修复 `108 B` 与 P10-M0-4 掉电 EEPROM `16 B`；间接调用降至 `55`，0 递归边）；RAM 加最坏栈 `25,400 B`（`77.5%`）；`app/` 占 `12,586 LOC`。
- `check_layers`、`check_modules`、`check_units`、`check_platform_boundary` 全绿。

## 3. 已完成

- 四平面分层、模块归属、严格 ARM/RV32 编译与 18 镜像 ELF/栈预算门禁。
- 5 个主流 RTOS（FreeRTOS、ThreadX、uC/OS-III、RT-Thread、Zephyr）加裸机实构建与共享源一致性验证。
- IDIS P0 到 P2 紧凑只读表改造（4 镜像 ROM 累计净降 `1,768` 到 `3,032 B`，6 个核心文件 `ND_OBIS_*` 清零）。
- State Grid 5 组对象元数据表外置（`0 B` ROM 增长，`protocol_size` 净降 `-79` 行）。
- SDK 全套手写文档、离线 API 文档生成器、测试报告生成器与 5 份任务指南。

## 4. 终态 v0.8 六轨作战计划（详见 [主执行规格](design/endstate-v08-master-execution-spec.md)）

1. **Track A — 退役 RTEMS 与 Renode**：移除 RTEMS 契约桩、Renode 脚手架与门禁，升级 `status.json` 到 `hfp-status-v0.8`（清零全部 `pending_tool`）。
2. **Track B — 退役外部 `hx` 编译器，迁至原生 C11 `static const` / X-宏表**：将 `hx` 产出的 10 个 C 文件及 YAML 生成表转为直接 C11 常量表加 C 单元测试校验有序、唯一、偏移与 golden，移除 `.local/.../hx`、`bootstrap_hx.sh`、`hx_release.txt` 与 `schema.lock`。
3. **Track C — 改造 D2 门禁为语义等价加单调减重**：移除 91 文件静态冻结约束，改为遗留行数只降不升、169 行验收与 172 B EEPROM 字节兼容硬锁定。
4. **Track D — 国网单相表 `132,050 B -> < 100 KiB` 三波拆除**：
   - Wave D1（`<= 150 KiB`）：两层静态分发合并 645 与 698 后端，拆除 `dl645_object_port.c`、`ctl_11_read05.c`、`map_698_set/`、`map_698_action/` 与重复常量表。
   - Wave D2（`<= 122 KiB`）：用 `domains/` 与 `components/storage/` 替换 `app/` 遗留事件、冻结、计量、费率与资源工具引擎，拆除 `mbase_control_block_t` 适配层，保持 172 B EEPROM 字节兼容。
   - Wave D3（`< 102,400 B`，目标 `<= 98,000 B`）：替换 `stategrid_meter_entry.c`、`display.c`、`esam_pro.c` 为零 OS `app_core.c` 加薄 `wiring_*.c`（`<= 1,500 LOC`），链接脚本加 `100K` 硬断言，退役 ADR-0008 `deferred`。
5. **Track E — IDIS 终态收口**：将 `targets/metering/idis_single/app/` 从 `1,859 LOC` 压至 `<= 1,500 LOC`；打通真实 ESAM 端口与 DLMS APDU 安全/MAC 端到端接线，退役 `board_esam` `deferred`；按需收口 `nd_ic_single_action.c` 与 `nd_ic_disconnect.c`。
6. **Track F — 工程债清零与终态总验**：收敛 `infra/` 与 `targets/` 可变全局，全量复跑 `./ci.sh`、formal、fuzz、SDK 文档与 `clean_clone_check.py`，达到 `G1` 到 `G4` 全绿、0 `deferred`、0 `pending_tool`。

## 5. 硬件台架门禁（G5 HIL）

- 接入真实 V8500 与双核样板后，完成 `status.json` G5 全部 6 项物理实测：掉电保持窗毫秒数、深睡微安电流、LSE/CSS 时钟失振回退、真 ESAM 硅片时序、STM32U5/MCXN947 真片外设与计量台架精度校准。

## 6. 验证入口

- `./ci.sh`、`tools/check_formal.sh --strict`、`tools/check_formal_negatives.sh --strict`、`tools/checks/check_fuzz.sh --strict --runs 10000`。
- 架构终态与执行规格见 [ENDSTATE.md](../ENDSTATE.md)、[ADR-0011](adr/0011-endstate-v08-100k-c11-tables.md) 与 [endstate-v08-master-execution-spec.md](design/endstate-v08-master-execution-spec.md)。
