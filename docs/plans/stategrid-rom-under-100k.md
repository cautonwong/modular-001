# stategrid_meter ROM 100 KiB 优化方案（评审稿）

日期：2026-12-03。状态：待评审，未改任何优化代码。

## 1. 硬指标与当前落差

所有产品 ROM load span 必须小于 100 KiB（102,400 B），不砍功能，优先优化设计。
gate 不变，本方案只讨论设计。

测量方法：`tools/check-firmware-link.py --product
meter_electricity_single_phase_cn --elf <out.elf> --map <out.map>`，再按
`arm-none-eabi-objdump -h` 的 `.vectors + .text + .data + .ARM.exidx` 取
load span；分文件数字来自链接 map 的 `.text*`/`.rodata*` 输入段。

| 项 | 当前 |
|---|---:|
| ROM load span（含 ESAM verify 两次提交） | 212,155 B |
| 100 KiB 上限 | 102,400 B |
| 差额 | 109,755 B |
| `.bss` | 32,740 B（32 KiB RAM 仅余 4 B；本方案不新增 RAM） |

按地图分组的 live `.text + .rodata`（合计 211,857 B）：

| 区域 | 字节 | 说明 |
|---|---:|---|
| `targets/stategrid_meter/app` | 54,808 | 计量、显示、冻结、事件、适配器、入口 |
| `targets/stategrid_meter/mapper_698` | 47,948 | 旧 698 对象处理器与表 |
| `targets/stategrid_meter/mapper_645` | 31,262 | 旧 645 处理器与 645 ID 表 |
| `components/protocol/dl698` | 17,188 | 新 698 引擎 |
| `libc/libgcc` | 14,206 | 软浮点 7,554；`asin/sqrt` 1,404；memcpy/memmove 1,208 |
| `infra/soc/v85xxp` | 9,420 | vendor 库与 SoC 文件 |
| `tools (resource_tool)` | 6,510 | 旧资源管理器 |
| `board` + `security` | 11,779 | 板级、ESAM 命令层 |
| `components/protocol/dl645` | 2,850 | 新 645 引擎 |
| 其余 domain/infra/core/persistence | ~18,000 | 逐个小于 1 KB |

结论先说：mapper 层终态不存在，79 KB 的 645/698 旧处理器是**删除**，不是压缩。
`ARCHITECTURE.md` 规定协议自行定义对象端口，`ENDSTATE.md` 3.3 要求终态没有
通用对象访问 API、target mapper 残留按清单清零，且不引入按 key 查 handler 的
运行时表；生成器只能生成显式 `switch` 并签入。按这个口径，W1–W8 估算合计
104–116 KB，落点约 96–108 KB（100 KiB = 102,400 B）；第 10 节给出每波数字与
保底路径。

## 2. 候选 A：删除 645 mapper 层

现状：`mapper_645/` **31.3 KB** live，另有 `CommTab`、`GET_record_sel_`、
`resource_map_698` 等通用对象访问残留。一个 ID 一个处理函数的形状把对象语义
锁在 target，违反“协议自行定义对象端口”和“消费者定接口”。

做法（不是压缩，是替换）：
1. 协议组件保留不透明引擎和对象/记录/参数端口；对象语义从 mapper 迁到
   `domain/<context>` 的业务聚合与 `app/` 的端口实现。
2. target 组合根实现对象端口，用生成器产出**签入的显式 `switch`**（按 ID
   分派到 domain/适配器），运行时不建 key→handler 表；数据表保留为数据。
3. 删除 `targets/stategrid_meter/mapper_645/` 及只喂它的适配文件；IAR 工程
   与 `product.yaml` 同步删除源。
4. 清零判据：仓库内不再有 `CommTab`、`GET_record_sel_`、`resource_map_698`
   引用；目录不存在；`check:dead_code`、`check:layers`、`check:product-callers`
   通过。

新增量：端口实现与生成的显式 switch 约 4–5 KB（复用现有 `nd645` 引擎、
domain 和适配器），替换 31.3 KB。预计：**节省 26–27 KB**。风险：逐 ID
语义等价；行为基线用 645 语料 oracle 和现有 acceptance 钉住，按域分批删旧
文件，禁止两套实现同时链接。

## 3. 候选 B：删除 698 mapper 层

现状：`mapper_698/` **47.9 KB** live（其中 `.rodata` 约 11.4 KB：
`mapper_698.c` 7.7、`factory_cfg` 2.0、645/事件表 1.7），另有
`nd_get/nd_set/nd_action`、`fr_698_comm` 等残留。

做法与 A 相同：对象/记录/参数端口实现放在 target 组合根，按 OI/OAD 生成
签入的显式 `switch`；OAD 只出现在协议端口边界，内部模块用 domain key；
参数、事件、冻结、控制各留通用实现，数据表保留为数据。
预计：47.9 → 6–7 KB，**节省 41–42 KB**。风险：OI 数量多（验收矩阵 21 行），
按域分批迁移，用 698 语料 oracle 与现有 acceptance 钉住。

## 4. 候选 C：删除软浮点与超越函数

现状：`libgcc` 双精度 add/sub/mul/div 5,280 B，单精度 2,248 B，
`asin/asinl` 956 + `sqrt` 448，合计 **8.9 KB**。计量、费率、显示里有
double 运算。

做法：电参/费率/显示改定点（Q 格式，按现有精度需求定标），相位/功率因数
改用查表或整数近似；用属性测试对拍旧 double 结果，误差在验收阈值内。
预计：**节省 8–9 KB**，同时提升执行性能（三大指标之一）。风险：费率与
计量精度必须逐项对拍，显示值需与当前外观一致。

## 5. 候选 D：旧资源管理器退役

现状：`tools/app_resource_tool/resource_tool.c` 6.5 KB，是旧块/参数/日志
管理器，新的 `core/ports/resource_access` 与 `infra/memory` 已存在。

做法：把剩余调用点（`add_block`/`add_device`/`register_*`）迁到资源端口，
删除旧实现。预计：6.5 → 1.5 KB，**节省约 5 KB**。风险：初始化顺序、
EEPROM 布局字节不变（持久化验收）。

## 6. 候选 E：应用层旧实现合并（冻结/事件/费率/入口）

现状：`app` 54.8 KB 中，`gs_freeze.c` 3.1、`gs_record.c` 2.4、事件 legacy
约 1.8、`touFee.c` 1.2、`meter_base_adapter` 2.2、`dl698_report_port` 2.4、
`dl698_record_port` 2.0、`fr_645_report` 2.5。domain 已有对应实现。

做法：逐模块把 legacy 实现收敛到 domain/services，删除重复路径；入口
`stategrid_meter_entry.c` 3.8 与 `driver_entry.c` 3.0 只保留组合根接线。
预计：**节省 10–12 KB**。风险：事件/冻结记录字节格式与重启保持。

## 7. 候选 F：SoC vendor 库瘦身

现状：`infra/soc/v85xxp` 9.4 KB（`v8500_for_single.c` 3.0，`lib_pmu`
2.9、`lib_gpio` 2.2、`lib_adc` 2.1 等）。部分函数只被 legacy driver 调用。

做法：按实际用到的寄存器操作收敛为小型驱动端口，删除未用的 vendor 包装；
iic/display 等按现有 `infra/drivers` 模式重写。
预计：9.4 → 5 KB，**节省约 4–5 KB**。风险：低功耗/唤醒时序属于三大指标，
必须有 HIL 或现有验收覆盖后才动。

## 8. 候选 G：冷 rodata 移外部 flash 或压缩

现状：`.rodata` 共 15.9 KB，A/B 删除后仍留的冷表（事件目录、显示字符串、
参数默认值）约 4–6 KB。板上有 4 MB 外部 NOR（MX25L3206E 驱动已在）。

做法（评审选一）：
- 移到外部 flash：冷表按块读入小缓存，热路径表留内部 flash。预计内部
  ROM **节省 4–6 KB**；代价是冷读延迟与外部 flash 依赖。
- 留在内部但压缩：加约 0.5 KB 解压器，冷块上电解压到 RAM（RAM 只剩 4 B，
  需先腾出 RAM，不推荐）。
预计：**节省 4–6 KB**。风险：外部 flash 失效时的降级要定义；掉电一致性
不受影响（只读表）。

## 9. 候选 H：补充杠杆（A–G 不足时启用）

- 显示：`display.c` 5.9 KB，段码渲染收敛 + 字符串外置，约 2 KB。
- 升级桩：`upgrade_645_97.c` 1.6 KB 是桩（ACC-645-007 X），产品决定是否保留。
- newlib：memcpy/memmove/64 位除法约 1.2 KB，可用项目内实现替换。
- 入口/板级重复：`board` 6.3 KB 与 vendor 库有重叠，去重约 1–2 KB。

## 10. 汇总结算与波次

| 波次 | 项 | 预计节省 | 落点 ROM |
|---|---|---:|---:|
| W1 | A 删除 645 mapper | 26–27 KB | 185–186 KB |
| W2 | B 删除 698 mapper | 41–42 KB | 143–145 KB |
| W3 | C 定点化 | 8–9 KB | 134–137 KB |
| W4 | D 资源管理器退役 | 5 KB | 129–132 KB |
| W5 | E 应用层合并 | 10–12 KB | 117–122 KB |
| W6 | F SoC 瘦身 | 4–5 KB | 112–118 KB |
| W7 | G 冷 rodata | 4–6 KB | 106–114 KB |
| W8 | H 补充杠杆 | 6–10 KB | 96–108 KB |

合计 104–116 KB。W1/W2 是最大且最先做的两项；W2 完成后重新分解一次，估算
才会收敛。保底路径：W8 全部落地仍差时，优先把事件目录等冷表移外部 flash
（G 的高端），并确认显示字符串外置；仍不足 100 KiB 时，产品决定升级桩去留
（1.6 KB）与 board/vendor 去重。

## 11. 非目标与约束

- 不改 100 KiB gate，不改链接脚本容量，不砍功能。
- mapper 层终态不存在：不保留 `mapper_*` 目录，不保留通用对象访问 API。
- 不引入按 key 查 handler 的运行时表；生成器只生成显式 `switch` 并签入；
  数据表保留为数据。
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
4. 外部 flash 冷表方案引入新的失效模式，需在验收里加“外部 flash 读失败
   仍能计量/通信”的降级用例，否则不采用。
5. SoC/低功耗改动没有 HIL 前不应合并到掉电安全路径。
6. 本方案的数字来自当前链接镜像；W2 之后必须重新分解一次，估算才能收敛。
