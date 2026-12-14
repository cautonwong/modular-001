# AGENTS.md

> 2026-12-10 ADR-0009 已接受：目标架构为 module-only，`component` 概念退役；开发期仍单仓，物理拆仓按 ADR-0009 的触发条件推进。与下文 component 术语冲突时以 ADR-0009 为准。

本文件只写需要判断力、且暂时无法自动化的约束。能写成检查的，一律进工具和 CI。
规则集中在这里，其他文档只链接，不复制。结构总览先读 `ARCHITECTURE.md`，
本文只写判断规则。

## 投入顺序

按信任金字塔，自下而上投入：

1. 确定性代码约束。编译器告警、`_Static_assert`、检查脚本、依赖方向、链接断言。
2. 验证。运行时验证、有界穷举、不变量检查。
3. 文字规则。只保留需要判断力的部分。

修 agent 的问题时，优先把它变成确定性检查，而不是在这里加一行。确需判断力的
才写下来，并说明为什么无法自动化。

## 元规则

- 规则少而高信号。不为一次性 bug 添加永久规则，agent 会把小修正过度泛化。
- 修复必须消除整类问题，禁止留 workaround。无法根因修复时停下来问人。
- 代码库是 agent 的输入。发现反模式、过时代码或变通写法，先清理再扩展，
  否则会被下一个 agent 当作既定模式复制。
- 验证是审查的对象。没有验证证据不算完成。
- 规则集中在本文件，其他文档只链接，避免规则漂移。

## 规则与执行

能自动化的规则必须列出执行者；没有执行者的只剩判断项。

| 规则 | 执行 |
| --- | --- |
| 不新增可变全局 | `check:mutable-globals` 对比 `tools/mutable_globals_frozen.txt`；增长需在 `tools/mutable_globals_exceptions.txt` 写理由、到期日、批准人，过期即失败 |
| user alloc：全局和静态可写变量只允许在 targets/ 下定义 | `check:user-alloc`：按链接镜像的 SHF_ALLOC+SHF_WRITE 输出段取 OBJECT 符号，用链接 map 的地址区间归属到定义源；gc 丢掉的符号不计，vendor 豁免，baseline 只降 |
| 旧端口绑定 guard | `check:port-bindings-sim` 和 `meter_electricity_single_phase_cn:port-bindings`：表内有行时对比链接 ELF 的直接 `bl`/`call` 边，0 次、多次、调用者不符或仅间接调用即失败；产品无行时扫描 ELF 函数符号，任何 `nd_`、`stategrid_`、`dl698_` 或 `resource_tool_` 前缀的 `*_bind` 符号即失败 |
| 设计记录和计划不引用临时证据 | `check:doc-evidence` 拒绝 charter、`docs/` 和 target README 里的临时或仓库外路径（临时目录、主目录、Windows 路径） |
| 依赖方向、端口与组合根 | `check:layers`、`check:modules`、`check:units`；`check:modules` 校验 module DAG、descriptor、source coverage 和声明边，`check:units` 对解析后的 include 图做 DFS 环检测与传递 BFS 越层检测；例外只能登记 FORBIDDEN 边，未被用到即失败 |
| 协议行数只降 | `check:protocol-size` 对比 `tools/protocol_size_baseline.txt` 的逐文件与 `total` 上限（范围 `components/protocol/dl698` + `dl645`，不含 DLMS）；新文件超过 200 行必须登记；终态上限 <3,000。W6-00 后实测 total 10,008（protocol 5,692 + profile object 4,316；基线 10,008；3 个 generated 文件已 verify），仍高于终态上限；<3,000 需要后续 SoA 统一派发引擎（生成的数据面表替代按对象类手写的 dispatch/编码路径），不得靠删空行、删注释或移出目录达成 |
| 目录形状棘轮 | `check:folder-shape`：同一目录里 `x_` 前缀有 2 个以上兄弟且无 `x/` 子目录即违规；超过 50 个源文件的目录只告警；baseline 只降 |
| 证据与输入同步 | `check:evidence-stale`：输入 digest 变而 revision 不变、revision 变而 digest 不变都失败；`--write` 同 revision 需 `--reason` |
| baseline 更新不得静默抬高 | `check:public-structs`、`check:unused-result`、`check:mutable-globals`、`check:protocol-size`、`check:folder-shape`、`check:user-alloc` 的 `--update` 只允许删条目和降低；新增或抬高需 `--allow-raise "<理由>"`，理由写入 baseline 头注释 |
| 产品选中的组件必须有同一产品闭包 caller | `check:product-callers`：只查固件产品；组件公共函数必须在同一 product 闭包内被 include 可见地调用，跨产品、测试/host 和组件自调用不 credit，基线为空 |
| 公开头不新增可变 struct | `check:public-structs` 棘轮 |
| P0/P1 X 验收行必须有风险记录 | `check:risk-register`：从 `docs/firmware-acceptance-matrix.md` 动态取 P0/P1 X 集合，与 `docs/risk-register.md` 的 id 集合严格相等；`accept` 需批准人，`fix`/`defer` 过期即失败 |
| 存储端口返回值不得静默丢弃 | `check:unused-result`：`ND_MUST_USE` 调用点的丢弃计数冻结在 `tools/unused_result_baseline.txt`，增加失败；`(void)` 也计入 |
| FreeRTOS 线程模型不漂移 | `check:rtos-model` 对比 `docs/design/freertos-thread-model.md` 的配置与任务常量；改值必须同时改文档和 checker |
| ROM 100 KiB | 链接断言、`tools/checks/check_idis_firmware.py`、`check:rom-budget-docs` |
| 形式化文档清单和 TLA 常数与 formal 产物一致 | `check:formal-docs --self-check`：列出所有 TLA/CBMC/replay trace 文件，并对照 EnergyPulse/Snapshot cfg 的常数 |
| 同一根目录同时只跑一个 CI/formal | `ci_matrix.py` 和 `check_formal.sh` 共用 worktree 根 `.ci.lock`；第二实例立即失败并报占用 pid；锁不在 `build/` 下，清 build 不会释放 |
| 验证脚本不得在 pipefail 下用会提前退出的管道读者 | `check:shell-pipes` 拒绝以 `grep -q/-m`、`head`、`sed q`、`awk exit` 结尾的管道；例外需同行理由、到期日、批准人 |
| ISR 向量处理不得给回调传裸 NULL | `check:isr-para` 扫描 target 的 `*_IRQHandler`，发现 `foo(NULL)` 即失败；必须走注册表 para |
| CI 注册表与工具目录不漂移 | `check:ci-registry`：CI 命令不得带 `--self-check`、label 不重复、工具路径存在；`tools/` 顶层 `.py`/`.sh` 入口不超过 10 个，其余在 `tools/checks/`、`tools/generators/`、`tools/lib/` |
| 完成 = 证据 | `./ci.sh`、验收 `verdict=clean`、`check_formal.sh` + `check_formal_negatives.sh`、`tools/checks/check_fuzz.sh --strict`、Renode 严格门禁（工具可用时） |
| dev 在独立 worktree，主工作树留在 main | 无自动检查；合并前由 verifier 核对 |

## 完成定义

完成 = 静态分析通过 + 测试通过 + 运行时验证证据。证据至少一种：

- `./ci.sh` 全绿输出。
- `host:strict`、`host:analyzer`、`host:sim-san` 的 ctest 或告警输出。
- target 验收 `verdict=clean` 和 evidence 目录。
- ELF section 实测数字，以及 IDIS 的 100 KiB 链接断言。
- `[clean-clone] ok`。

没有证据不算完成。验证覆盖用户视角。本项目用验收矩阵当 feature map：

- stategrid 的验收矩阵和 `tools/checks/check_acceptance_matrix.py`。
- IDIS 两个 target 的 Python 验收用例和 `tests/acceptance/runner.py`。

形式化工具已进 CI。`formal/cbmc` 是唯一的 C 源码级有界验证器，覆盖 A-XDR、
698 边界、两个 store、脉冲 header、profile slot、SPSC 环、掉电 delta 和 OTA
头；`tools/check_formal_negatives.sh` 对每个 harness 注入一个具体故障，要求
CBMC 报失败。`formal/tla` 检查六个协议模型，`formal/tla/replay` 用 TLC 导出的
边界 trace 逐步驱动生产 C 并比较状态，每模型有一个必须失败的 C bug mutant。
Frama-C/Eva 与 Lean 算术模型已按 `docs/adr/0007-formal-verification-consolidation.md`
退役。本地缺工具时 `tools/check_formal.sh` 跳过，GitHub workflow 安装 CBMC 和
Java/TLA+ 后按 `--strict` 运行。关键算法仍优先加属性测试或小输入空间穷举。

每个产品 target 必须有一个 `tests/acceptance` 验收入口。入口里的 case 数按矩阵，
不限制为一条。共享用例用 `CASES` 指向同一份目录，不复制。缺入口或 `CASES`
指向不存在的目录时 `ci_matrix.py` 直接失败。

## 验证强度

`/verify` 和 `/interrogate` 按 skill 文本执行，不是斜杠命令：`/verify` 是
`cursor-team-kit` 的 `verify-this`，`/interrogate` 是 `pstack` 的 `interrogate`。

任何“已修好 / 有改善”的声明，先写可证伪命题，跑 baseline（修复前或父提交）与
treatment（修复后）同一命令，比较原始产物，只给 `VERIFIED`、`NOT VERIFIED` 或
`INCONCLUSIVE`，保留工件路径。没有 baseline 按 `INCONCLUSIVE`，不靠日志复述。

- 先写规格再写代码。规格至少包含业务规则、不变量、可观测输出、验收判据和
  非目标，放单元 brief 或 `docs/plans/<unit>-spec.md`。实现、测试和 VERDICT
  引用同一份规格。执行：reviewer 在 brief 里写，verifier 按规格验收。
- 独立测试的预期值来自规格，不从实现或新代码输出反推。verifier 至少独立
  推导一个期望值并保留推导记录；baseline/treatment 只证明差异，不替代规格
  推导。执行：verifier 判断，VERDICT 引用规格条目。

`/interrogate` 按风险分级。每切片必跑：删除、覆盖或迁移用户数据；并发、事件循环、
生命周期或资源所有权；解析器、协议帧或网络输入边界；安全、权限或崩溃恢复；
单次 diff 超过约 500 行或跨模块。可攒到每天或每批一次：纯重命名、移动、格式、
注释；只加测试或文档；单文件小改且无数据、网络、并发影响，已有 focused 测试覆盖。

对抗评审只收能用运行证明的发现（命令、实际输出、按意图应得的输出）。verifier
逐条复跑，只保留可复现且违背意图的发现；风格、命名和需要未来改动才成立的推测
不计。评审发现的缺陷与普通缺陷同规则，在同一次改动里补可执行守卫或正反夹具，
用现有 checker 的 `--self-check` 和 `ci_matrix.py` 执行，不另建登记脚本。

## 研发环境与验证节奏

- 占位符：`<worktree-root>` 是开发 worktree 根目录，`<main-worktree>` 是主工作树，
  `<scratch>` 是本地临时目录（重启即失），`<freertos-checkout>` 是 FreeRTOS
  11.3.3 检出，`<test-platform>` 是外部验收平台。跟踪文本不写具体主机路径。
- dev worktree 放 `<worktree-root>`。源码和证据都在这里，不再往
  `<main-worktree>` 新建任何东西。
- 9p 上的 worktree 内不构建。构建产物的实际目录放 `<scratch>`，worktree 里用
  `build -> <scratch>/<name>/build` 符号链接；语料的 run 目录也放 `<scratch>`。
  原因：9p 的写入和编译读取比 overlayfs 慢一个数量级以上（实测 226 个
  run 的语料：overlayfs 23s，9p 1246s）。
- 语料原始工件不落 9p。9p 上只回写摘要证据（jsonl、diff 摘要、exit 码、
  耗时表）到 ``<worktree-root>/modular-001-dev/``；原始工件留在
  `<scratch>`，报告里写路径和清理时间。
- 全量 `./ci.sh` 和全量语料每 6 小时最多一次；每个切片只跑 focused 单测和
  触及类的语料。发起验收请求前必须有一次全量。
- 跟踪文本（代码、脚本、文档、提交信息）不得包含个人绝对路径（形如 用户主目录下的用户名路径）、
  tailnet 主机名、凭证或真实会话 ID。执行：文档由
  `check:doc-evidence` 覆盖；代码、脚本和提交信息目前是评审项，后续再加
  `check:tracked-paths`（待办，不现在实现）。

## 架构约束

- 依赖方向按层：core → domain → components（protocol/services）→
  infra/platform → targets。`domain` 不依赖平台；`components/services` 可依赖
  core/domains/services，`components/protocol` 可依赖 core/domains/services/
  protocol；`infra` 放 SoC、驱动、板级和 RTOS；`targets` 是产品组合根。
  `application/` 层已删除（用例编排在 `components/services`，协议适配在
  `components/protocol`）；`check:units` 与 `check:layers` 对
  `application/`、`application/ports`、`application/adapters` 的路径和 include
  直接失败。门禁是 `check:layers`、`check:modules` 和 `check:units`。
- 限界上下文之间通过消费者定义的端口交互。端口用 `void *ctx` 不透明上下文，
  在组合根绑定一次。没有设备驱动模型、`device_ops` 表或驱动注册表。
- 目录结构表达边界。能用依赖图、include 方向、命名和清单检查强制的，不在本文
  重复。见 `docs/platform-layout.md`、`docs/guides/module-standard.md`、
  `docs/guides/port-binding.md`。
- 产品构建的源列表从 `targets/<line>/<product>/module.cmake` 经
  `tools/product_manifest.py --cmake` 解析，CMake 不再 GLOB 目录。清单里没有的
  unit 不会进固件；加 unit 先改对应 module/product descriptor。
- 不新增可变全局。端口和聚合通过构造注入。public 头必须独立可编译。
- 协议行为以 698 规范和现有语料为准，645 以语料和验收矩阵为准。实现与规范或
  语料不一致时，在代码注释给条款号或语料用例位置；有意偏离写理由。执行：评审项
  （无法自动判定“是否偏离规范”）。
- 有模式或相位的逻辑用显式状态机：一个状态枚举，一个
  `step(State, Event) -> Effects` 形式的转移函数，效果由调用方执行。禁止用 bool
  组合、计数器、时间戳或高水位标记编码状态；定时器和异步完成作为事件进入。
  新代码必须这样写；改动重写了该逻辑时顺手转换，不为转换而扩大改动。执行：
  评审项；block transfer 的 TLA+ 模型可作参照。

## 项目约束

- C11，Cortex-M0，裸机和 FreeRTOS 两种构建。domain 和 components 必须能按
  Cortex-M0 严格编译，不能引入 host libc。
- IDIS 两个 target 的 ROM 必须小于 100 KiB，链接脚本有断言。余量以
  `tools/checks/check_idis_firmware.py` 的 ELF section 输出和 CI 日志为准，本文不重复
  数字；任何固件功能先做 ROM 账。
- 代码执行性能、功耗与唤醒、掉电安全是三大优先指标。掉电安全路径的改动需要
  真机或 HIL 证据；没有硬件时不要盲改。
- `test-platform` 验收是 must。新功能同时补验收用例或说明为什么不能补。
- 本地提交，不 push 远端。

## 迁移清单

代码落地、自动化就位后删除对应条目。

- [x] include 边界与分层方向。`tools/checks/check_layers.py`、`tools/checks/check_units.py`。
- [x] 模块命名、层和路径。`tools/checks/check_modules.py`（13 个 module descriptor、unit 层与 source coverage）。
- [x] 函数原型、Cortex-M0 严格编译。`tools/checks/check-arm.sh`。
- [x] 禁用可变全局和跨层内核类型。`tools/checks/check_target_kernel.py`、
  `tools/checks/check_platform_boundary.py`。
- [x] 参数表长度与数组大小。`tools/checks/check_param_tables.py`。
- [x] 转换告警棘轮。`tools/checks/check_conversion.py` 和 `host:conversion`。
- [x] 死代码棘轮。`tools/checks/check_dead_code.py`。
- [x] 运行时验证。`host:strict`（ASan/UBSan）、`host:sim-san`（整机仿真和 IDIS
  host runner）、两个 target 的验收套件（条数见验收矩阵和 runner 输出）、
  EEPROM 损坏采样。
- [x] 形式化检查。`tools/check_formal.sh`（CBMC 十六个 harness、TLA+ 六个模型、
  trace replay）、`tools/check_formal_negatives.sh`（每个 CBMC harness 一条变异
  负例）。GitHub workflow 安装 CBMC 和 Java/TLA+ 后按 `--strict` 跑。
- [ ] 并发与性能预算的自动阈值。当前只有 ROM/RAM 断言和验收，没有调度时序预算。
- [ ] IAR 实编译和 HIL。环境不具备。

## 链接

- 终态与完成判据。`ENDSTATE.md`。
- 架构蓝图（图 1-3）。`docs/architecture/diagrams/`（`hfp_3_0_*_editable.svg`）。
- 分层、端口与归属。`ARCHITECTURE.md`。
- 验证分层与盲区。`docs/guides/verification.md`。
- 平台布局与门禁。`docs/platform-layout.md`。
- module 与 unit 标准。`docs/guides/module-standard.md`。
- 基础层。`docs/guides/foundation.md`。
- 端口写法。`docs/guides/port-binding.md`。
- 验收用例。`docs/guides/acceptance-case.md`。
- block transfer 设计。`docs/idis-block-transfer.md`。
- 记录检索策略与门禁。`docs/design/record-retrieval.md`。

## 角色与分工

假如你是`reviewer`或`verifier`,负责派活 调度 验证(以/verify和/interrogate验证) 验收 合并 和清理。同时维护信任金字塔：每条规则要有执行者，能自动化的进工具和 CI，判断项留在本文。

假如你是`dev`,commit 前不强制跑 ocr;收工时对当日全部改动跑一次 `ocr review --audience agent`,其使用方法见 `<ocr-usage-note>`（仓库外）

## 收工流程

当用户说"收工"时,你要按照以下步骤做:
- 该合并的合并
- 跑一遍本地CI
- 对当日的所有改动跑一次 `ocr review --audience agent`(一次看全天 diff,不逐 commit 跑,成本高)
- 该清理的清理
- 编写详细的交接文档到/home/edge目录下 文件名带有项目名+日期
- 制作相对于远端最新的.patch 要求别人apply你的patch之后能跟你本地一模一样
