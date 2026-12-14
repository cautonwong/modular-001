# P0/P1 验收风险登记

日期：2026-11-27
矩阵：`docs/firmware-acceptance-matrix.md`
门禁：`tools/checks/check_risk_register.py`，CI 标签 `check:risk-register`

## 1. 用途

矩阵里每条 P0/P1 的 `X` 行在这里有一条记录。记录回答四个问题：谁负责、
为什么还是 `X`、现在决定怎么处理、什么时候必须重新决定。`A` 行不登记。
矩阵新增 P0/P1 `X` 行而这里没有记录时 CI 失败；矩阵行转为 `A` 后登记残留
也失败。

## 2. 字段

- `ID` 与矩阵行一一对应。
- `优先级` 复制矩阵该行的优先级，只收 P0/P1。
- `Owner` 是负责关闭该行的角色。
  - `firmware`：产品固件路径，包括 domain、application 和 target 代码。
  - `firmware_sim`：整机孪生的观测面或激励模型，见矩阵第 7 节。
  - `hil`：真机或 HIL，见 `docs/ROADMAP.md` 第 6 节。
  - `product`：产品范围或配置，见矩阵阻塞列的产品配置或排除说明。
- `原因` 复制矩阵阻塞列的原文，不在这里重新解释。
- `决定` 取 `fix`、`accept` 或 `defer`。`accept` 必须写批准人。仓库没有
  这些行的产品批准记录，所以本表没有 `accept` 行；产品要接受风险时先补
  批准人再改决定。
- `到期日` 是下次审查日。登记日 2026-11-27 起，P0 取 30 天，P1 取 60 天，
  对应 `docs/ROADMAP.md` 第 4 节的 P0 近期和第 5 节的 P1 中期。ROADMAP
  只有分档，没有日历日期；这两个日期是登记时定的审查点。`fix` 或 `defer`
  到期未处理时 `check:risk-register` 失败。
- `批准人` 只对 `accept` 有意义，其余写 `-`。
- `证据` 是仓库相对路径，指向该行排除理由的出处。

## 3. 登记表

| ID | 优先级 | Owner | 原因 | 决定 | 到期日 | 批准人 | 证据 |
|---|---|---|---|---|---|---|---|
| ACC-WDG-001 | P1 | hil | 看门狗属于板级/SoC 驱动（`driver_entry.c`、`infra/boot`），孪生以桩替代，由 HIL 验证 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-TMR-001 | P1 | firmware_sim | 定时器服务属于基础设施，业务动作由负荷控制/显示用例观察 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-MET-008 | P1 | firmware | 保存阈值半边已覆盖；月结只写 10 字节头，结算电能/需量载荷没有持久化或解码路径 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-MET-010 | P1 | firmware | 在 0xFFFFFFF0 预置后注入 32 脉冲，EEPROM 能量仍为 0xFFFFFFF0，脉冲被 32 位上限保护丢弃；总加/分费率同时进位不成立 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-TAR-004 | P1 | product | 产品路径未进固件：legacy 阶梯账单源（`gs_step_bill.c`）在 module-only 迁移中已从树中删除，`domains/power_control/tariff` 只有时段/日历模型，没有阶梯结算实现 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-TAR-008 | P1 | product | 阶梯结算/切换冻结依赖的 legacy 源（`gs_step_bill.c`）已从树中删除，固件没有产品路径 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-TAR-005 | P0 | product | 结算电能未实现：legacy 月结算源（`gs_month_bill.c`）已从树中删除，没有产品路径实现月结；结算冻结记录只有 10 字节头，不持久化电能；需量无产品路径。冻结半边已由 ACC-FRZ-005 覆盖 | defer | 2026-12-27 | - | docs/firmware-acceptance-matrix.md |
| ACC-FRZ-010 | P1 | firmware_sim | 存储选择由 `gs_freeze.c:51` 的 `cal_record_size_sectors` 按 MinFrez_Sectors 计算；两方案分钟探针只留下一个可读记录，管理器到区域的映射没有外部观测 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-EVT-010 | P1 | firmware | 真实 698 配置后开盖事件驱动 PLC REPORT_Notification：通道正确、每 10 s 重试、共 3 帧（重试由 ACC-RPT-003 覆盖）；但 3320 出厂默认含幻影 OAD（ACC-698-004）进入每帧负载，且 REPORT-Response（0x08）无生产派发：`nd698_engine.c:536` 对 service 8 直接返回，`nd698_report_response` 只有单测调用，PLC 注入 ACK 后重试仍到 3 帧、3320 列表不清空；test_active_report.py ACC-EVT-010-BLOCKED 钉住 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-EVT-013 | P1 | firmware | 698 编程列表插入要求已连接状态（`mapper_698.c:2937`），CONNECT 依赖 ESAM；645 列表只在认证超时路径插入，普通写 04000402/04000406 返回 D4 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-EVT-017 | P1 | firmware | 供电异常只由 AC 掉电 GPIO 路径的 PowerAbnormalS_status 置位（`driver_entry.c:1079-1125`）；`gs_power_abnormal_event.c` 没有电压/缺相逻辑，孪生没有电参模型 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-LC-003 | P0 | product | 产品配置未启用预付费：没有预付费跳闸/允许的业务路径，只有 698 映射字段（与 ACC-LC-009 同一产品缺口） | defer | 2026-12-27 | - | docs/firmware-acceptance-matrix.md |
| ACC-LC-009 | P1 | product | 产品未启用预付费，仅保留映射字段，无业务路径 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-698-004 | P0 | firmware | 74eefdb7 后出厂 3320 列表校验有效、开盖事件经真实 698 配置后产生 PLC REPORT_Notification 帧（`uart_plc_tx`，含重试），但列表非空：id 1521..1525 落在生成器 direct-init 区间 1400..1999，`para_init` 直接拷贝 `row->len`（161/241）字节而 `init_Report3320_empty[] = { 1, 0x00 }` 只有 2 字节，越界读 .rodata，记录首字节 0x01 成了 count=1 并带一个幻影 OAD（host 构建为 0x00020000）；GET 0x33200200 事件前返回 1 项而非空数组 `01 00`，事件后与每帧上报列表都含该幻影 OAD。根因修复需完整长度零默认（或把 1521..1525 移出 direct-copy 区间）；test_active_report.py ACC-698-004-BLOCKED 钉住当前行为 | defer | 2026-12-27 | - | docs/firmware-acceptance-matrix.md |
| ACC-698-007 | P0 | firmware | 连接状态未实现：`components/protocol/dl698/fr_698_connect.c:143-181` 的 NullSecurity CONNECT 写入结果 255 并返回 `DL698_SEC_OTHERS_ERR`，没有已连接态可超时；PasswordSecurity 比较未填充的 APDU 缓存，对称/签名路径依赖 ESAM；也没有释放通知或链路空闲超时缝隙 | defer | 2026-12-27 | - | docs/firmware-acceptance-matrix.md |
| ACC-RPT-001 | P1 | firmware | 698 SET/GET 0x43000800/0x43000A00/0x301B0B00/0x301B0800/0x301B0300 均正确回读；flag=0 抑制入队与上报，通道配 PLC 才上报（RS485-1 时无 PLC 帧）且只在 PLC 发帧；但选中对象列表含出厂幻影 OAD（ACC-698-004），不是正确对象集；test_active_report.py ACC-RPT-001-BLOCKED 钉住 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-RPT-002 | P1 | firmware | 74eefdb7 后 GET 0x33200200 不再 DAR 255，可读回事件入队结果；仍无 3320 SET 处理器（不能配置列表），REPORT-Response 确认路径无生产调用（不能清空），且出厂默认含幻影 OAD（ACC-698-004） | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-RPT-005 | P1 | firmware | 3320 支路已能发帧但负载含出厂幻影 OAD（ACC-698-004）；3011 掉电上报需掉电/上电序列，2015 跟随块需 `nd_mb_report_2015_state[channel]` 与上报模式，开盖探针未产生 3011/2015 变体；变体判据没有外部观测 | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-RPT-006 | P1 | firmware_sim | 没有 PLC 连接/超时模型，通信中断/恢复的补报没有可观测帧；3320 帧负载还含出厂幻影 OAD（ACC-698-004） | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-RPT-007 | P1 | firmware_sim | 重试次数/间隔已由 ACC-RPT-003 证明；但重发不重复计数与顺序判据未验证（同事件重发受开盖/合盖事件对影响，且 3320 列表含出厂幻影 OAD，ACC-698-004） | defer | 2027-01-26 | - | docs/firmware-acceptance-matrix.md |
| ACC-RN8615-HIL | P0 | firmware | 无 HIL 台架，RN8615 V2 板级电源、串口、LVD 与继电器极性未实测 | defer | 2027-01-31 | - | targets/energy_control/rn8615_dualcore/README.md |
| ACC-RN8615-RENODE | P1 | firmware_sim | 无 RN8615/Nuclei Renode 平台模型，无法做指令级仿真 | defer | 2027-01-31 | - | targets/energy_control/rn8615_dualcore/README.md |
| ACC-RN8615-THREADX | P1 | firmware | core0 ThreadX ELF 已用 GNU RISC-V 端口链接，但任务运行、tick 漂移与 trap 时序无 HIL/Renode 证据 | defer | 2027-01-31 | - | targets/energy_control/rn8615_dualcore/README.md |
| ACC-RNC406-HIL | P0 | firmware | 无 HIL 台架，RNC406 参考板供电、时钟、串口与调试接口未实测 | defer | 2027-01-31 | - | targets/edge_ai/rnc406_ref/README.md |
| ACC-RNC406-RENODE | P1 | firmware_sim | 无 RNC406/Nuclei Renode 平台模型，无法做指令级仿真 | defer | 2027-01-31 | - | targets/edge_ai/rnc406_ref/README.md |
| ACC-RNC406-THREADX | P1 | firmware | core0 ThreadX ELF 已用 GNU RISC-V 端口链接（6,380 B），但任务运行、tick 漂移与 trap 时序无 HIL/Renode 证据 | defer | 2027-01-31 | - | targets/edge_ai/rnc406_ref/README.md |
