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

结论先说：差额 107 KiB 是**整机结构量级**，不是链接参数或小函数优化能覆盖的。
100 KiB 只能靠“旧处理器代码 → 数据驱动对象表”的迁移，把 79 KB 的 645/698
mapper 压到约 24 KB，再叠加软浮点、旧资源管理器和冷 rodata 的处理。下表
逐项给出可删、可合并、可共享的候选与预计节省，合计 95–104 KB，落点
约 108–117 KB；最后 6–15 KB 用第 9 节的补充杠杆关闭。**这是估算，评审后
按波次改代码并每波复测。**

## 2. 候选 A：645 旧处理器改为数据驱动（最大单项之一）

现状：`mapper_645/ctl_11_read05.c` 7,728 + `645id_table.c` 7,488 +
`ctl_other.c` 3,450 + `ctl_14_write.c` 3,166 + `ctl_03_SafeAuthen.c` 2,002 +
`upgrade_645_97.c` 1,616 + 少量 read04 ≈ **31.3 KB**。新 `nd645` 引擎只有
2.85 KB，缺的是对象语义。

做法：把 645 的读/写/控制项改成“ID 表 + 通用编解码 + 少量特例钩子”，
复用 `components/protocol/dl645` 的帧与请求层；`645id_table.c` 的 7.5 KB
（含 `.rodata`）按“ID、类型、长度、访问器索引”压缩并生成。
预计：31.3 → 8 KB，**节省约 23 KB**。风险：行为等价需 645 语料 oracle；
`ctl_11_read05` 的冻结/曲线分支要逐条对照验收矩阵。

## 3. 候选 B：698 旧处理器改为数据驱动（最大单项之二）

现状：`mapper_698.c` 14.5 KB（其中 `.rodata` 7.7 KB 的表）+ `set_4_Parameter`
5.1 + `action_f_Other` 4.2 + `get_4_Parameter` 3.7 + `get_3_Event` 3.3 +
`get_f_Other` 2.4 + `action_5_Frozen` 1.9 + `get_2_Variable` 1.7 +
`action_8_Control` 1.5 + `factory_cfg` 2.0 + 其余 ≈ **47.9 KB**。新引擎的
对象端口已就位（`dl698_object_port.c` 1.5 KB），对象语义仍在旧处理器里。

做法：把 GET/SET/ACTION 的 OI/属性分发改成描述符表（数据源、类型、访问器、
权限位），事件/冻结/参数/控制各留一个通用实现；`mapper_698.c` 的 7.7 KB
表与组件侧参数表合并去重。
预计：47.9 → 16 KB，**节省约 32 KB**。风险：OI 数量多（验收矩阵 21 行），
按域分批迁移并用 698 语料 oracle 与现有 acceptance 钉住。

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

现状：`.rodata` 共 15.9 KB，其中 `mapper_698` 7.7、`factory_cfg` 2.0、
645 表 1.7、事件目录约 1 KB。板上有 4 MB 外部 NOR（MX25L3206E 驱动已在）。

做法（评审选一）：
- 移到外部 flash：冷表按块读入小缓存，热路径表留内部 flash。预计内部
  ROM **节省 6–8 KB**；代价是冷读延迟与外部 flash 依赖。
- 留在内部但压缩：加约 0.5 KB 解压器，冷块上电解压到 RAM（RAM 只剩 4 B，
  需先腾出 RAM，不推荐）。
预计：**节省 6–8 KB**。风险：外部 flash 失效时的降级要定义；掉电一致性
不受影响（只读表）。

## 9. 候选 H：补充杠杆（A–G 不足时启用）

- 显示：`display.c` 5.9 KB，段码渲染收敛 + 字符串外置，约 2 KB。
- 升级桩：`upgrade_645_97.c` 1.6 KB 是桩（ACC-645-007 X），产品决定是否保留。
- newlib：memcpy/memmove/64 位除法约 1.2 KB，可用项目内实现替换。
- `645id_table.c` 的 7.5 KB 若未在 A 中完全消化，按 ID 表压缩再省 2–3 KB。
- 入口/板级重复：`board` 6.3 KB 与 vendor 库有重叠，去重约 1–2 KB。

## 10. 汇总结算与波次

| 波次 | 项 | 预计节省 | 落点 ROM |
|---|---|---:|---:|
| W1 | A 645 数据驱动 | 23 KB | ~189 KB |
| W2 | B 698 数据驱动 | 32 KB | ~157 KB |
| W3 | C 定点化 | 9 KB | ~148 KB |
| W4 | D 资源管理器 | 5 KB | ~143 KB |
| W5 | E 应用层合并 | 11 KB | ~132 KB |
| W6 | F SoC 瘦身 | 4.5 KB | ~128 KB |
| W7 | G 冷 rodata | 7 KB | ~121 KB |
| W8 | H 补充杠杆 | 6–10 KB | ~111–115 KB |

估算合计 97.5–101.5 KB。要压到 100 KiB 以内，W1–W8 全部完成仍可能差
6–15 KB；评审时优先确认 A/B 的落点（是 24 KB 还是 30 KB），再决定是否
把 G 的“外部 flash”与 H 的显示/ID 表压缩并入同一波。

## 11. 非目标与约束

- 不改 100 KiB gate，不改链接脚本容量，不砍功能。
- 不改协议线格式；对象表迁移是 target/端口实现，不是 wire 变更。
- 不为省 ROM 新增可变全局或运行时表；不破坏 `check:user-alloc`、
  `check:unused-result`、`check:mutable-globals` 棘轮。
- RAM 只有 4 B 余量，任何波次不得新增静态 RAM；外部 flash 缓存需从现有
  块或栈预算里出。
- 每波完成必须复测：`check-firmware-link.py` 的 load span、验收
  `verdict=clean`、`host:strict`、语料 0 差异（A/B/E 波）。

## 12. 风险与开放问题

1. A/B 的行为等价是最大风险：旧处理器里混有协议特例，迁移前先把每个
   OI/ID 的判据写进单元规格，再按域删旧代码。
2. 计量/费率定点化的精度阈值需要产品确认；显示值外观需逐屏对照。
3. 外部 flash 冷表方案引入新的失效模式，需在验收里加“外部 flash 读失败
   仍能计量/通信”的降级用例，否则不采用。
4. SoC/低功耗改动没有 HIL 前不应合并到掉电安全路径。
5. 本方案的数字来自当前链接镜像；W1 之后必须重新分解一次，估算才能收敛。
