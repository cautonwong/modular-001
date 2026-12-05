# stategrid_meter ROM 100 KiB 优化方案（评审稿）

日期：2026-12-03。状态：待评审，未改任何优化代码。

## 1. 硬指标与当前落差

所有产品 ROM load span 必须小于 100 KiB（102,400 B），不砍功能，优先优化设计。
gate 不变，本方案只讨论设计。下文预算统一用 KiB（1 KiB = 1024 B）。

测量方法：`tools/checks/check-firmware-link.py --product
meter_electricity_single_phase_cn --elf <out.elf> --map <out.map>`，再按
`arm-none-eabi-objdump -h` 的 `.vectors + .text + .data + .ARM.exidx` 取
load span；分文件数字来自链接 map 的 `.text*`/`.rodata*` 输入段。

| 项 | 当前 |
|---|---:|
| ROM load span（含 ESAM verify 两次提交） | 212,155 B = 207.2 KiB |
| 100 KiB 上限 | 102,400 B |
| 差额 | 109,755 B = 107.2 KiB |
| `.bss` | 32,740 B（32 KiB RAM 仅余 4 B；本方案不新增 RAM） |

按地图分组的 live `.text + .rodata`（合计 211,857 B = 206.9 KiB）：

| 区域 | 字节 | KiB | 说明 |
|---|---:|---:|---|
| `targets/metering/stategrid_single/app` | 54,808 | 53.5 | 计量、显示、冻结、事件、适配器、入口 |
| `targets/metering/stategrid_single/mapper_698` | 47,948 | 46.8 | 旧 698 对象处理器与表 |
| `targets/metering/stategrid_single/mapper_645` | 31,262 | 30.5 | 旧 645 处理器与 645 ID 表 |
| `components/protocol/dl698` | 17,188 | 16.8 | 新 698 引擎 |
| `libc/libgcc` | 14,206 | 13.9 | 软浮点 7.4 KiB；`asin/sqrt` 1.4 KiB；memcpy/memmove 1.2 KiB |
| `infra/soc/v85xxp` | 9,420 | 9.2 | vendor 库与 SoC 文件 |
| `tools (resource_tool)` | 6,510 | 6.4 | 旧资源管理器 |
| `board` + `security` | 11,779 | 11.5 | 板级、ESAM 命令层 |
| `components/protocol/dl645` | 2,850 | 2.8 | 新 645 引擎 |
| 其余 domains/infra/core/persistence | ~18,000 | ~17.6 | 逐个小于 1 KiB |

结论先说：mapper 层终态不存在，79 KB 的 645/698 旧处理器是**删除**，不是压缩；
SoC 不走原厂 HAL，寄存器访问落到 target。`ARCHITECTURE.md` 规定协议自行定义
对象端口，`ENDSTATE.md` 3.3 要求终态没有通用对象访问 API、target mapper 残留
按清单清零，且不引入按 key 查 handler 的运行时表；生成器只能生成显式
`switch` 并签入。按这个口径，W1–W8 估算合计约 106–115 KiB，落点约
93–101 KiB；第 10 节给出每波数字与保底路径。

## 2. 候选 A：删除 645 mapper 层

现状：`mapper_645/` **31.3 KiB** live = 约 29 KiB 代码 + 2–3 KiB rodata
（链接 map 的合并段计数有 1 KiB 级噪声）。其中最大的
`645id_table.c` 是 7.3 KiB 的 `switch (id)` **代码**，不是数据表；`ctl_11_read05`
7.7 KiB 代码 + 1.4 KiB rodata，`ctl_other` 3.5 KiB，`ctl_14_write` 2.9 KiB
代码 + 0.3 KiB rodata，`ctl_03_SafeAuthen` 2.0 KiB，`upgrade_645_97` 1.6 KiB。
另有 `CommTab`、`GET_record_sel_`、`resource_map_698` 等通用对象访问残留。
一个 ID 一个处理函数的形状把对象语义锁在 target，违反“协议自行定义对象
端口”和“消费者定接口”。

做法（不是压缩，是替换）：
1. 协议组件保留不透明引擎和对象/记录/参数端口；对象语义从 mapper 迁到
   `domains/<context>` 的业务聚合与 `app/` 的端口实现。
2. target 组合根实现对象端口，用生成器产出**签入的显式 `switch`**（按 ID
   分派到 domains/适配器），运行时不建 key→handler 表；数据表保留为数据。
3. 删除 `targets/metering/stategrid_single/mapper_645/` 及只喂它的适配文件；IAR 工程
   与 `product.toml` 同步删除源。
4. 清零判据：仓库内不再有 `CommTab`、`GET_record_sel_`、`resource_map_698`
   引用；目录不存在；`check:dead_code`、`check:layers`、`check:product-callers`
   通过。

新增量：端口实现与生成的显式 switch 约 4–5 KiB（复用现有 `nd645` 引擎、
domain 和适配器）。预计：**节省 26 KiB**；保守口径按 22 KiB 计（ID 表的
描述数据与 switch 代码若原样保留，rodata 和跳转骨架不能全算作删除）。
风险：逐 ID 语义等价；行为基线用 645 语料 oracle 和现有 acceptance 钉住，
按域分批删旧文件，禁止两套实现同时链接。

## 3. 候选 B：删除 698 mapper 层

现状：`mapper_698/` **46.8 KiB** live = **37.6 KiB 代码 + 11.2 KiB rodata**。
rodata 大头：`mapper_698.c` 7.6、`factory_cfg` 1.0、`get_4_Parameter` 0.4、
`set_4_Parameter` 0.4、事件/OAD 表 0.3；其余是各文件的小表。另有
`nd_get/nd_set/nd_action`、`fr_698_comm` 等残留。

做法与 A 相同：对象/记录/参数端口实现放在 target 组合根，按 OI/OAD 生成
签入的显式 `switch`；OAD 只出现在协议端口边界，内部模块用 domain key；
参数、事件、冻结、控制各留通用实现，数据表保留为数据。
预计：46.8 → 6–7 KiB，**节省 40 KiB**；保守口径按 36 KiB 计（11 KiB 表
按原样保留时，只能省代码与重复分发）。风险：OI 数量多（验收矩阵 21 行），
按域分批迁移，用 698 语料 oracle 与现有 acceptance 钉住。

## 4. 候选 C：删除软浮点与超越函数

现状：`libgcc` 双精度 add/sub/mul/div 5.2 KiB，单精度 2.2 KiB，
`asin/asinl` 0.9 + `sqrt` 0.4，合计 **8.7 KiB**。计量、费率、显示里有
double 运算。

做法：电参/费率/显示改定点（Q 格式，按现有精度需求定标），相位/功率因数
改用查表或整数近似；用属性测试对拍旧 double 结果，误差在验收阈值内。
预计：**节省 8–9 KiB**，同时提升执行性能（三大指标之一）。风险：费率与
计量精度必须逐项对拍，显示值需与当前外观一致。

## 5. 候选 D：旧资源管理器退役

现状：`tools/app_resource_tool/resource_tool.c` 6.4 KiB，是旧块/参数/日志
管理器，新的 `core/ports/resource_access` 与 `components/storage/memory` 已存在。

做法：把剩余调用点（`add_block`/`add_device`/`register_*`）迁到资源端口，
删除旧实现。预计：6.4 → 1.5 KiB，**节省约 5 KiB**。风险：初始化顺序、
EEPROM 布局字节不变（持久化验收）。

## 6. 候选 E：应用层旧实现合并（冻结/事件/费率/入口）

现状：`app` 53.5 KiB 中，`gs_freeze.c` 3.0、`gs_record.c` 2.3、事件 legacy
约 1.8、`touFee.c` 1.2、`meter_base_adapter` 2.2、`dl698_report_port` 2.4、
`dl698_record_port` 1.9、`fr_645_report` 2.4。domain 已有对应实现。

做法：逐模块把 legacy 实现收敛到 domains/services，删除重复路径；入口
`stategrid_meter_entry.c` 3.7 与 `driver_entry.c` 3.0 只保留组合根接线。
预计：**节省 10–12 KiB**。风险：事件/冻结记录字节格式与重启保持。

## 7. 候选 F：去掉原厂 HAL，寄存器访问落到 target

现状：`infra/soc/v85xxp` 9.2 KiB，其中 vendor `Lib_Driver`（pmu/gpio/adc/
lcd/iic 等）约 6 KiB，`v8500_for_single.c` 3.0 KiB。产品闭包仍在用原厂 HAL
包装，target 的 board 层再包一层。

做法（按产品线“一块板一个产品、不做 board/device 抽象”的原则）：
1. 产品闭包删除原厂 `Lib_Driver` 与 `v8500_for_single.c`；vendor 头只作
   数据手册参考，不参与编译。
2. `targets/metering/stategrid_single/board/` 增加**最小寄存器定义与访问**：只保留
   产品实际用到的 UART/SPI/IIC/GPIO/ADC/PMU/LCD 位域和时序，寄存器宏与
   访问函数归 target 所有，不上抽象层、不做驱动注册表。
3. `infra/soc/v85xxp/v8500` 只保留启动、向量和链接所需的最小产物（若启动
   也可由 target 持有，评审时一并决定）；`check:platform_boundary`、
   `check:target_kernel` 的 baseline 随迁移机械更新，理由登记，不削弱门禁。

预计：9.2 → 2–3 KiB，**节省 6–7 KiB**，并去掉一层间接调用（性能指标）。
风险：PMU/低功耗/唤醒时序是三大指标，寄存器序列必须对照数据手册和现有
时序验收，没有 HIL 证据前不改掉电安全路径；UART/SPI 的 Errata 行为要有
注释出处。

**W6 前置 ADR（必须先批）**：寄存器定义的归属和现有 `infra/soc` 角色冲突，
W6 不能直接开工。ADR 要裁决：
- 选项 1（推荐）：寄存器**定义**（地址、位域、中断号）以纯头文件留在
  `infra/soc/<vendor>/<soc>`，作为 SoC 事实被同一 SoC 的多个产品复用；
  访问序列、初始化和时序放 `targets/<product>/board/`。删除 vendor
  `Lib_Driver`，不恢复 HAL。
- 选项 2：寄存器定义也进 `targets/<product>/board/`，同 SoC 的多产品复制
  一份；接受的代价是重复和门禁例外。
ADR 通过前 W6 不计入任何落点承诺；同时更新 `ENDSTATE.md` 3.3、
`ARCHITECTURE.md` 平台表与 `docs/platform-layout.md` 的归属规则。三个 SoC
复用同一套 vendor 库的地方要逐项确认不破坏。

## 8. 候选 G：冷 rodata 移外部 flash 或压缩

现状：`.rodata` 共 15.9 KiB，A/B 删除后仍留的冷表（事件目录、显示字符串、
参数默认值）约 4–6 KiB。板上有 4 MB 外部 NOR（MX25L3206E 驱动已在）。

做法（评审选一）：
- 移到外部 flash：冷表按块读入小缓存，热路径表留内部 flash。预计内部
  ROM **节省 4–6 KiB**；代价是冷读延迟与外部 flash 依赖。
- 留在内部但压缩：加约 0.5 KiB 解压器，冷块上电解压到 RAM（RAM 只剩 4 B，
  需先腾出 RAM，不推荐）。
预计：**节省 4–6 KiB**。风险：外部 flash 失效时的降级要定义；掉电一致性
不受影响（只读表）。

## 9. 候选 H：补充杠杆（A–G 不足时启用）

- 显示：`display.c` 5.8 KiB，段码渲染收敛 + 字符串外置，约 2 KiB。
- 升级桩：`upgrade_645_97.c` 1.6 KiB 是桩（ACC-645-007 X），产品决定是否保留。
- newlib：memcpy/memmove/64 位除法约 1.2 KiB，可用项目内实现替换。
- 入口/板级重复：board 与 vendor 去重、入口再收敛，约 1–2 KiB。

## 10. 汇总结算与波次

预期路径（A/B 按删除口径）：

| 波次 | 项 | 预计节省 | 落点 ROM（KiB） |
|---|---|---:|---:|
| W1 | A 删除 645 mapper | 26.0 | 181.2 |
| W2 | B 删除 698 mapper | 40.3 | 140.9 |
| W3 | C 定点化 | 8.7 | 132.2 |
| W4 | D 资源管理器退役 | 4.9 | 127.3 |
| W5 | E 应用层合并 | 10–12 | 115.3–117.3 |
| W6 | F 去原厂 HAL（ADR 后） | 6–7 | 108.3–111.3 |
| W7 | G 冷 rodata | 4–6 | 102.3–107.3 |
| W8 | H 补充杠杆 | 6–10 | 92.3–101.3 |

预期落点 92.3–101.3 KiB，低端仍高于 100 KiB，不能作为承诺。承诺口径走下面
的保底路径：A/B 取保守节省（ID 描述数据与 switch 骨架按保留计），其余项取
低端，并显式计入四个补充项。

| 保底步骤 | 节省 | 落点 ROM（KiB） |
|---|---:|---:|
| A 645（保守：29 KiB 代码 + 2–3 KiB rodata 里保留描述数据） | 22.0 | 185.2 |
| B 698（保守：11 KiB 表保留，只删重复分发） | 36.0 | 149.2 |
| C 定点化 | 8.7 | 140.5 |
| D 资源管理器 | 4.9 | 135.6 |
| E 应用层合并（低端） | 10.0 | 125.6 |
| F 去原厂 HAL（低端，ADR 后） | 6.0 | 119.6 |
| G 冷 rodata 移外部 flash（高端 6 KiB） | 6.0 | 113.6 |
| H 全部杠杆（低端 10 KiB） | 10.0 | 103.6 |
| 保底项 1：显示字符串外置 | 2.0 | 101.6 |
| 保底项 2：升级桩删除（需产品批准） | 1.6 | 100.0 |
| 保底项 3：入口/板级再收敛 | 1.5 | 98.5 |
| 保底项 4：newlib memcpy/64 位除法替换 | 1.2 | 97.3 |

保底落点 **97.3 KiB**，满足 ≤100 KiB 并保留约 2.3% 余量（≤98 KiB）。
保底项 2 需要产品批准；保底项 4 是工程决定。若 W6 被 ADR 推迟，或 A/B 的
保守口径仍高估，必须从 645 ID 描述数据外置、698 表压缩或更多冷 rodata
外移里再找 3–6 KiB，并重新分解一次；W2 完成后按实测更新本表。

W1/W2 是最大且最先做的两项；W2 完成后重新分解一次，估算才会收敛。W5/W8
的区间在 W4 后收紧一次，避免把 101 KiB 的低端当成已达标。

## 11. 非目标与约束

- 不改 100 KiB gate，不改链接脚本容量，不砍功能。
- mapper 层终态不存在：不保留 `mapper_*` 目录，不保留通用对象访问 API。
- 不引入按 key 查 handler 的运行时表；生成器只生成显式 `switch` 并签入；
  数据表保留为数据。
- 不恢复原厂 HAL，不新增 device/board 抽象层；寄存器访问是产品板级代码。
- 不改协议线格式；对象端口实现属于 target 组合根，不是 wire 变更。
- 不为省 ROM 新增可变全局或运行时表；不破坏 `check:user-alloc`、
  `check:unused-result`、`check:mutable-globals` 棘轮。
- RAM 只有 4 B 余量，任何波次不得新增静态 RAM；外部 flash 缓存需从现有
  块或栈预算里出。
- 每波完成必须复测：`check-firmware-link.py` 的 load span、验收
  `verdict=clean`、`host:strict`、语料 0 差异（A/B/E 波）。

## 12. 风险与开放问题

1. A/B 的行为等价是最大风险：旧处理器里混有协议特例，迁移前先把每个
   ID/OI/OAD 的判据写进单元规格，再按域删旧代码；mapper 目录删除与端口
   实现必须在同一产品闭包里完成，禁止两套实现同时链接。
2. 生成器必须签入显式 switch，不能在运行时按 key 查表；生成结果要过
   `check:layers`、`check:dead-code` 和行为语料。
3. 计量/费率定点化的精度阈值需要产品确认；显示值外观需逐屏对照。
4. 去原厂 HAL 的寄存器序列必须对照数据手册、Errata 和现有低功耗时序验收；
   没有 HIL 证据前不改掉电安全路径。
5. 外部 flash 冷表方案引入新的失效模式，需在验收里加“外部 flash 读失败
   仍能计量/通信”的降级用例，否则不采用。
6. 本方案的数字来自当前链接镜像；W2 之后必须重新分解一次，估算才能收敛。
