# AGENTS.md

本仓库是面向非 Linux 嵌入式产品的 C11 单主干 Monorepo，覆盖 **Cortex-M0 / Cortex-M33 / RV32**
（裸机与 FreeRTOS、ThreadX、uC/OS-III、RT-Thread、Zephyr 薄入口）。架构条款以
[docs/ARCHITECTURE-SPEC-v1.1.md](docs/ARCHITECTURE-SPEC-v1.1.md) 为准，治理与发布规则见
[GOVERNANCE.md](GOVERNANCE.md)，终态与协作细节见 [ENDSTATE.md](ENDSTATE.md) 与
[docs/PROVED-NOT-PROVED.md](docs/PROVED-NOT-PROVED.md)。

## 硬约束

- **四平面依赖单向无环**：`domains/` 不依赖 `components/`、`infra/`、`targets/`；
  `components/` 不依赖 `infra/`、`targets/`；`infra/` 不依赖前两者；`targets/<line>/<product>/`
  只见自己。共享层与 `domains/` 禁止 include 厂商/RTOS 头。
- **三不抽象**：无驱动模型（禁止 `device_ops`/`bus_ops`/驱动注册表/运行期板型探测）、
  无 RTOS 抽象（禁止 `nd_os_port_t`/`nd_rtos_*`）、无 HAL 抽象层；复用只走消费者端口。
- **静态不透明存储**：调用方分配定长 storage，0 `malloc`/`calloc`/`realloc`/`free`，
  0 destroy 语义；共享层（`domains/`、`components/`）0 可变全局，状态归组合根静态 `.bss`。
- **间接调用只降不升**：新增函数指针/回调表不得推高 `unresolved_indirect_calls`
  （当前基线：IDIS 四镜像各 68，国网 `stategrid_gnu_linkcheck` 94）；默认用静态
  `done_event_id`/事件位/状态轮询与组合根静态分发。
- **协议对象表两层静态分发**：常规映射走 C11 `static const` 紧凑表，特殊编排按需启用，
  禁止为文档宣称未实现的机制（`ND_KIND_OP` 当前代码 0 命中，见
  [docs/design/context-map.md](docs/design/context-map.md)）。
- **单主干**：禁止产品线分支与 `#ifdef 客户X`；差异走 overlay → `product.toml` →
  `board/` 数据 → 端口实现 → 新组件。
- **只在本地提交，禁止 push**；只 `git add` 本任务文件，不触碰其他施工方文件；
  使用隔离 worktree，不在共享主干目录创建临时文件。

## 提交前必跑门禁

```sh
python3 tools/checks/check_layers.py
python3 tools/checks/check_units.py
python3 tools/checks/check_modules.py
python3 tools/check_doc_evidence.py
python3 tools/checks/check_ci_registry.py
python3 tools/checks/check_mutable_globals.py
python3 tools/checks/check_public_structs.py
python3 tools/nd.py release tag --self-check
git diff --check
```

按改动面追加：`check_formal.sh --strict`、`check_fuzz.sh --strict`、`check_elf_budgets.py`、
`check_acceptance_matrix.py`、`check_risk_register.py`、`check_idis_firmware.py`、
`check_board_contract_drift.py`、`check_drivers.py`、`check_platform_boundary.py`、
`check_safety_ai_boundary.py`。完整矩阵在 `tools/ci_matrix.py` 与 `.github/workflows/ci.yml`。

## 代码落位

| 要加的东西 | 位置 |
| --- | --- |
| 跨产品业务规则、聚合、状态机 | `domains/<context>/` |
| 协议帧引擎、行业对象表、共享服务、存储、安全、IPC/AI/ABI | `components/` |
| SoC 原语、板外驱动、第三方隔离区 | `infra/soc/`、`infra/drivers/`、`infra/third_party/` |
| 产品装配、板级数据、RTOS 薄入口 | `targets/<line>/<product>/` |

## 文档与条款

- 每个「必须/禁止」条款必须绑定可执行检查器或标注 `PLANNED-M0..M3`；悬空宣称视为缺陷。
- 例外必须登记条款、理由、范围与失效条件，不扩散成惯例。
- 状态与计数类宣称必须可用仓库脚本复现；文档与代码不一致按缺陷处理。
