# IDIS Pack3 后续路线图

状态：2026-11-13。依据：`idis-pack3-plan.md`、`design-readiness.md`、`preparation-tracker.md`、`obis_status.csv` 与当前代码和测试的逐项对照。

## 1. 结论

当前已经不是“阶段 0 只做文档”的状态。104 单相 IDIS 固件能构建，22 个 profile、domain、COSEM 类和主循环已经接线。真正缺的是协议栈、安全实现、IP 与 M-Bus 传输、105 三相和六产品装配，这些在文档里本来就依赖外部输入。

本轮按“软件可做、不依赖协议栈、不依赖新硬件”的范围推进。协议栈仍遵守之前的决定，不在本轮展开。

## 2. 验收谓词

本轮完成时必须同时满足：

1. `./tools/check-idis-prep.sh <host-build> <fw-build>` 退出 0，host 测试和固件同时构建。
2. `idis_host_runner --audit` 的失败只来自 4 个非法 OBIS，没有其他失败；方法失败只来自 4 个非法 OBIS 和 3 个 crypto 方法。
3. `check_idis_firmware.py` 通过，固件 RAM 不超过 64 KiB，ROM 不超过 100 KiB。
4. 本文件每个阶段都有状态、证据和下一步，不出现没有证据的“done”。
5. `preparation-tracker.md`、`design-readiness.md`、`resource-budget.md` 的数字与当前构建一致。

## 3. 当前基线

- 固件：`idis.bin` 96304 B，`text=96993 rodata=192 data=40 bss=32761`，含 8 KiB 栈共 40993 B RAM，ROM 97225 B。
- FreeRTOS 变体：`idis_freertos.bin` 100040 B，`text=100627 rodata=192 data=44 bss=45285`，含 8 KiB 栈共 53521 B RAM，ROM 100863 B。
- Host：122 个 ctest 全绿；每个 IDIS target 另跑 4 个 target acceptance。
- 固件符号检查：49 个服务，13 个 IRQ handler。
- Host 审计：属性 1570/1590，20 个失败全部是非法 OBIS `0-1:24.2.5..8.256`；方法 334/341，7 个 other 为 4 个非法 OBIS 加 3 个 crypto 方法；脚本 47/47。
- 产品：`meter_electricity_single_phase_idis` 104 单相裸机；新增 `targets/idis_ip_meter_freertos` 作为 device-model 的 FreeRTOS target 副本。

## 4. 阶段对照

| 阶段 | 文档要求 | 当前状态 | 证据 | 下一步 |
|---|---|---|---|---|
| 0 | 文档、CSV、生成器、抽查 | 部分 | 362 OBIS、1979 成员、67 脚本动作均在；`tools/gen_idis_ids.py` 不存在，20 对象抽查无产物 | 决定保留手工头文件并加校验，或补生成器；补抽查记录 |
| 1 | A-XDR 全部类型和测试 | 部分 | `nd_axdr.c` 支持 tag、长度、u8/u16/u32/i16、skip；新增 `test_axdr.c` 6 个测试 | 只补 COSEM 真正使用的类型，不追求全类型 |
| 2A | domain 状态和契约 | 完成 | `energy_set`、`demand_history`、`activity_calendar`、`disconnect`、`clock_value` 均有测试 | `capture` 校验目前在 target，文档改为 target 职责 |
| 2 | COSEM 类和 port | 基本完成 | 21 个类文件、38 个 class_id 分派，358 个有效 OBIS 有 handler；SAP 中心门禁和头文件校验已加 | 对象级 SAP 权限矩阵仍需逐项 |
| 3 | APDU、关联、HDLC | 部分，协议栈暂缓 | AARQ/AARE 和关联状态机有测试；无 GET/SET/ACTION APDU、无 HDLC、无 RLRQ/RLRE | 等协议栈重新立项 |
| 4 | 安全 | 阻塞 | `nd_dlms_security.c` 只有帧计数器；HLS 依赖 fake crypto port | Q1/Q2/Q3 关闭后再做 |
| 5 | Profile 和日志 | 基本完成 | 22 profile，13/960/240/1152 容量，回绕、CRC、selective、压缩均有测试 | 补 flash 擦写寿命和写入放大策略 |
| 6a | 计量、需量、费率、时钟、PQ | 基本完成 | 104 相数裁剪、System Title/LDN 默认值已加 | CTI 仍缺模板 |
| 6b | 告警、事件、通信监视 | 部分 | 事件/告警/22 个日志 profile 已接线 | 补事件 26..29、AR→AD→Monitor→Push 顺序、15 步用例 |
| 6c | Push、功能控制、拉闸 | 部分 | IC40、IC122、IC70 可执行；功能控制测试和远程执行拒绝已加 | 补 push 触发点和 DataNotification |
| 7 | IP 传输 | 阻塞 | 只有 `nd_ip_port.h`，无 wrapper/HDLC/网络栈 | 先做 wrapper 和 fake loopback，再等硬件 |
| 8 | 六产品装配、一致性 | 部分/阻塞 | 只有 104 单相 manifest；无 105、Ethernet/G3/GPRS | 先补 104/105 配置模型，再等硬件和一致性套件 |
| 9 | M-Bus 扩展 M | 部分/阻塞 | IC72/74、4×8 值、4 个 load profile、事件对象已实现 | 补 VIF/VIFE 解码和脚本数量；帧、加密、无线等标准/硬件 |

## 5. 路线图

### P0 本轮执行：文档真实性和验证门禁

| ID | 工作 | 验收 |
|---|---|---|
| P0.1 | 生成本路线图 | 本文件每个阶段有状态和证据 |
| P0.2 | 修正 `nd_idis_ids.h` 的 include guard 和过期注释 | 头文件尾部常量在 guard 内，重复 include 可编译 |
| P0.3 | 补 `test_axdr.c` | 长度、标量、嵌套 skip、截断、溢出 6 个测试通过 |
| P0.4 | 移除 host 中人为的 PQ 平均值重置，让审计在正常平均路径上运行 | 审计失败只剩 20 个非法 OBIS |
| P0.5 | 更新 `preparation-tracker.md` 和 `design-readiness.md` 的旧数字 | 92 个测试、104 固件、RAM/ROM 数字一致 |
| P0.6 | 运行完整门禁并提交 | host 122/122 + target acceptance 4/4，固件符号检查通过 |

### P1 需要产品输入或硬件，但代码可先做

| ID | 工作 | 状态 | 证据 |
|---|---|---|---|
| P1.1 | 104/105 相数裁剪，L2/L3 在 104 返回 object undefined | 完成 | `nd_idis_register.phases`、`IDIS_PHASES=1`、单相测试；105 只留编译开关 |
| P1.2 | System Title、LDN、CTI 的产品参数和生成器 | 部分 | 已定 HXE1040000000001、System Title `HXE\x68\0\0\0\1`；CTI 无格式/模板，未生成 |
| P1.3 | 集中 SAP 访问门禁 | 完成中心门禁 | SAP 1 全权、16 只读、102 Set/Action、103 无请求；对象级矩阵未逐项 |
| P1.4 | 事件 26..29、AR→AD→Monitor→Push 触发链 | 阻塞 | 需要 DataNotification APDU，协议栈暂缓 |
| P1.5 | 费率脚本补齐第 3 个 control-state 动作 | 阻塞 | PDF 只给 `[1..2]` 范围和脚本 1..4，没有每脚本取值 |
| P1.6 | profile flash 写入放大和擦写寿命策略 | 完成第一阶段 | 记录合并写、metadata 每 128 次一写、空白 slot 直接写、每 32 slot 批量擦除；PQ 从约 17 天升到约 2.6 年，slot 0 扇区仍逐条擦除 |
| P1.7 | 功能控制、拉闸远程执行拒绝的测试 | 完成 | `test_idis_function.c`、`test_idis_access.c`、远程客户端拒绝本地脚本表 |
| P1.8 | M-Bus VIF/VIFE 到 scaler_unit 的解码 | 阻塞 | 本地文档只有 COSEM 单位表，没有 EN 13757-3 VIF/VIFE 码表 |
| P1.9 | `nd_idis_ids.h` 校验器，补 20 个对象的 PDF 抽查 | 完成 | `check_idis_ids.py`、`object-spot-check.md` |
| P1.10 | 主循环 WFI、掉电关键状态先于 profile metadata、掉电重启 acceptance | 完成 | `targets/idis_ip_meter/tests/acceptance/power_loss.sh`，跳过最终保存后 PQ/profile 记录仍可恢复 |
| P1.11 | 主继电器反馈监督、拉闸事件、billing 默认调度、无效时钟默认 tariff、EC-2 | 完成 | 反馈 2 s 后事件 68；60..64/69 写事件；billing 默认每月 1 日 00:00；时钟无效执行 tariff 脚本 1 |
| P1.12 | 事件 26..29 接口和默认 tariff 日历 | 完成接口 | `nd_idis_event_communication()` 覆盖 remote/local start/end；默认日历每天 00:00 选 tariff 脚本 1；真实网络/本地接口触发仍等传输层 |
| P1.13 | FreeRTOS target 副本、baremetal/RTOS 入口拆分、内核 third_party 和门禁 | 完成 | `targets/idis_ip_meter_freertos`，`baremetal.c`，`check_rtos_targets.py`；ROM 100863 B |

SAP 1 的全权访问目前没有 APDU/关联层认证，门禁只保证 SAP 到服务的粗粒度映射。`remote_client` 由未来的传输层设置，当前固件默认本地。

### P2 阻塞，不在本轮

| ID | 工作 | 阻塞 |
|---|---|---|
| P2.1 | GET/SET/ACTION APDU、RLRQ/RLRE、HDLC | 协议栈暂缓 |
| P2.2 | HLS GMAC/SHA-256/ECDSA、AES-GCM、密钥持久化 | Q1/Q2/Q3 |
| P2.3 | DataNotification、IP wrapper、Ethernet/G3/GPRS | 协议栈和模块 |
| P2.4 | 105 三相 board 和校准 | Q5 |
| P2.5 | M-Bus 帧、加密、无线、SITP | EN 13757 标准和收发器 |
| P2.6 | IDIS 一致性测试套件、CTI 验收 | 供应商/IDIS |

## 6. 文档需要修正的断言

| 文档 | 断言 | 实际 |
|---|---|---|
| `design-readiness.md` | 74/74 测试 | 122 ctest + 4 target acceptance |
| `design-readiness.md` | 30 个 IC 类、持久化 4 个 profile | 38 个 class_id 分派、22 个 profile |
| `preparation-tracker.md` | 脚本 67 条全部编码 | 代码 45 条动作加 12 个空动作占位，部分表缺动作 |
| `preparation-tracker.md` | push 完成 | 对象完成，传输、DataNotification 和触发点未接 |
| `obis_status.csv` | 网络/G3/IPv6 对象 done | 只是 setup 参数 blob，无连接状态机 |
| `obis_status.csv` | 3 个 fuse supervision OBIS done | 实现存在，但 IC21/5 冲突仍在 Q8 阻塞 |
| `obis_status.csv` | HLS/security/image 对象 done | COSEM 方法存在，HLS、签名和 crypto port 未接 |
| `obis_status.csv` | 平均电压/电流寄存器 done | host 曾人为在 PQ capture 后重置平均，导致审计假失败；该测试夹具已移除 |
| `resource-budget.md` | 结构体大小表 | 多个旧值已按当前 `sizeof` 修正 |
| `target_matrix.md` | board 在 `targets/stategrid_meter/board` | 实际是 `infra/boards/stategrid_single_phase` |
| `nd_idis_ids.h` | walking-skeleton，生成器以后扩展 | 170 个常量已存在，手工维护 |
| `idis-pack3-plan.md` | 阶段 0/1 暂缓 | 阶段 0 大部分完成，阶段 1 部分完成，阶段 2 到 6 已实现 |
| `tools/check-idis-prep.sh` | 只跑 host 测试 | 每次构建 host、104 裸机固件、FreeRTOS target 三个版本，并运行 audit 和 firmware 检查 |

## 7. 本轮退出条件

P0.1 到 P0.6 全部完成，并且第 2 节的 5 条谓词全部满足。

## 8. 整机视角缺口

协议和安全之外，整机还有以下工作面。它们不属于第一线，也不应该被“COSEM 对象 done”掩盖。

| 域 | 当前状态 | 缺口 | 类型 |
|---|---|---|---|
| Boot 和升级 | `infra/boot` 仍是 legacy IAR 工程；`nd_ic_image_transfer` 只改状态 | 双分区 flash 布局、镜像签名、写 flash、bootloader 切换、失败回滚 | 软件加硬件 |
| 计量和校准 | RN8209 用默认比例系数，EEPROM 校准记录可读但没有工厂写入路径；`nd_get_index` 仍是桩 | 工厂校准、温度/自热补偿、误差测试、脉冲输出 | 软件加计量工装 |
| 存储寿命 | 记录合并写、metadata 每 128 次一写、每 32 slot 批量擦除；PQ 写满后约 0.074 次擦除/capture，约 943 天 | slot 0 扇区批量擦除、寿命目标 | 软件 |
| 掉电和电源 | 有心跳、看门狗和 power failure 计数 | 掉电前保存顺序、RTC 备份、欠压复位原因、电池/超级电容策略 | 软件加硬件 |
| 设备身份 | LDN 和 Device ID 固定为 `HXE1040000000001` / `00000001` | 每台表唯一序列号、工装写入、CTI、厂商码注册 | 产品加工装 |
| 继电器和负载控制 | 主继电器反馈 2 s 校验、拉闸事件 60..64/68/69 已接；load control 1/2 只有状态 | 第二路继电器、M-Bus 阀控、继电器寿命计数 | 硬件加软件 |
| 时钟和计费 | RTC 已接，DST 计算已有；billing 默认每月 1 日 00:00 由 single action 触发，EC-2 计数；时钟无效按 IDIS 执行 tariff 脚本 1 | RTC 精度、时区产品配置、异步 billing 事件 | 软件加产品配置 |
| 事件和 push 触发 | 事件对象、日志、拉闸事件、26..29 接口、默认 billing/日历存在 | 真实 26..29 接口触发、AR→AD→Monitor→Push | 软件加协议 |
| 测试和验收 | host 单测、固件构建、host audit、掉电重启 acceptance | test-platform 扩展、HIL、计量误差台、EMC、IDIS 一致性套件 | 测试加认证 |
| 产品变体 | 104 单相裸机和 FreeRTOS target 副本 | 105 三相、Ethernet、G3、GPRS、M-Bus wired/wireless | 硬件加标准 |

### 建议顺序

1. 存储寿命和掉电保存。它们影响现场可靠性，且没有外部依赖。
2. Boot 和镜像签名。没有这一层，现场升级不可用。
3. 计量校准和工装。没有校准，整机精度不成立。
4. 设备身份和 CTI。没有唯一身份，产品不能出厂。
5. 继电器、时钟/计费、事件/默认配置。
6. test-platform、HIL、EMC 和一致性验收。
7. 105 和网络/M-Bus 变体。
