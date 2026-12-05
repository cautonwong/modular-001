# stategrid_meter target 目录重设计（评审稿）

日期：2026-12-03。状态：待评审，未改目录。

## 1. 问题

`targets/metering/stategrid_single/` 现在把组合根、端口实现、业务实现、旧处理器、
运行时管理器、构建描述混在一起，和 `docs/platform-layout.md` 的“target 只做
组合根 / board 只做引脚、器件实例和初始化”不一致。具体表现：

| 现状 | 规模 | 问题 |
|---|---:|---|
| `app/` | 125 个文件 | 同时有组合根（entry/context）、端口实现、薄适配器，以及 `display.c`、`tariff_lookup*`、`app/metering/`、`app/events/`、`app/freeze/`、`app/tariff/`、`app/apps/` 等业务实现 |
| `security/` | 6 个文件 | 产品端口（`dl698_esam_port.c`）和芯片命令层（`fr_698_esam.c`、`esam_pro.c`）混放；命令层直接摸 `stategrid_context_t` 和 meter status，不能原样进 infra |
| `mapper_645/`、`mapper_698/` | 60 个文件 | 旧对象处理器；按 ROM 方案 A/B 删除，不压缩 |
| `tools/app_resource_tool/` | 8 个文件 | 旧运行时资源管理器；按 ROM 方案 D 退役 |
| `persistence/`、`upgrade/` | 16 个文件 | 归属本身合理，但作为 target 顶层平级目录，组合根边界不清楚 |
| `app/port_header/` | 1 个文件 | 只为 `app/port.h` 建一个组件，人为拆分 |
| `build/`、`firmware/gnu/`、`iar for arm/`、`iar for arm-boot/` | 3 + 5 + 16 个文件 | 构建描述散在三处；`build/instance_stategrid_meter.vcxproj` 没有被任何 `.sln` 引用，疑似陈旧 |
| 目标级 `component.yaml` | 约 90 条显式路径 | 手工列举文件，目录一变就要同步，容易漂移 |

设计目标：target 目录回到“组合根 + 板级 + 测试 + 构建描述”四类；业务规则
进 domains/components，端口实现（含翻译）进 `app/ports`，持久化布局进
`app/persistence`；不再有 mapper、运行时管理器、原厂 HAL 和通用对象访问。

## 2. 终态目录

```
targets/metering/stategrid_single/
  app/                     # 组合根：装配、端口实现、产品上下文
    entry.c                # stategrid_meter_entry.c：创建上下文、绑端口、起节拍
    context.c/.h           # stategrid_context + 资源块/链接状态
    ports/                 # 所有消费者端口的方法表实现，按消费者分组
      protocol/            # dl698/dl645 object/record/report/security/connect/ESAM
      core/                # meter base、platform、timer、record storage、resource access
      services/            # display/freeze/event data、metering 能量/输入、控制/状态
    persistence/           # 产品持久化布局、codec、meter record view（字节布局冻结）
    upgrade/               # 升级状态与信息
  board/                   # 引脚、寄存器访问、器件实例、ISR 入口、初始化顺序
  tests/                   # unit + acceptance
  component.yaml           # 只选目录级包，不再逐文件列举
  build/                   # 工具自有：GNU 链接检查 + VS 描述（清掉陈旧项）
  iar for arm/             # IAR 工程（工具自有）
  iar for arm-boot/
```

约束：`app/` 不写业务规则；`board/` 不写校准、费率表或对象模型；持久化
字节布局不改；一块板一个产品，不做 board/device 抽象。

### 2.1 app 子目录放什么

| 目录 | 放什么 | 不放什么 |
|---|---|---|
| `app/ports/protocol/` | 协议消费者端口的方法表实现：698/645 的 object/record/report/security/connect/ESAM | 业务规则、帧解析、字节布局、驱动 |
| `app/ports/core/` | 核心端口的方法表实现：meter base、platform、timer、record storage、resource access | 业务判断、寄存器访问 |
| `app/ports/services/` | services/domain 端口的方法表实现：display/freeze/event data、metering 能量/输入、display/backlight/relay 控制与状态 | 业务规则（阈值、费率、事件判定）、协议帧构造 |
| `app/persistence/` | 产品持久化字节布局与 codec：`meter_record.h`、`meter_base_view.h`、`legacy_control_block.h`、EC2 能量布局/record/codec/store、费率字节格式 | 业务规则、EEPROM/flash 块驱动、器件初始化、参数默认值策略 |
| `app/upgrade/` | 升级状态与信息（产品决定桩去留） | 升级协议帧（进 components）、flash 驱动（infra） |

**没有单独的 adapters 层。** 端口实现里的取值、换算、状态视图都写在该端口
文件内；业务判断进 domains/services，协议帧构造进 components/protocol。
`fr_645_report.c` 这类构帧代码不留在 target。

一句话边界：`ports` = 所有消费者端口方法表；`persistence` = 冻结字节布局与
codec；`board` = 引脚/寄存器；`infra` = 驱动/HAL；`domain`/`components` =
规则与协议。

## 3. 迁移映射

| 现路径 | 去向 | 波次 | 说明 |
|---|---|---|---|
| `app/*_port.c` | `app/ports/protocol/` | W0 | 机械移动；`component.yaml` 拆分 |
| `app/*_adapter.c`、`app/meter_*`、`app/storage_device.c`、`app/timer_*`、`app/platform_adapter.c`、`app/record_*` | `app/ports/core/` 或 `app/ports/services/` | W0 | 按端口归属分组；翻译留在端口实现内 |
| `app/stategrid_meter_entry.c`、`app/stategrid_context.*` | `app/entry.c`、`app/context.*` | W0 | 机械改名 |
| `app/port.h`、`app/port_header/` | `app/ports/` 或 `app/` | W0 | 删除独立组件，头随端口走 |
| `app/display.c`、`app/display/` | `components/services/display` + `app/ports/services/` | W5 | 渲染规则进 services，LCD 端口由 target 实现 |
| `app/events/`、`app/freeze/`、`app/tariff/`、`app/apps/` | `domains/*` + `components/services/*` + 端口实现 | W5 | 复用 ROM 方案 E 的合并结果 |
| `app/metering/` | `domains/metering` + `components/services/metering` + 端口实现 | W5 | 统一计量入口 |
| `app/adapters/` | 删除目录，内容并入 `app/ports/` | W0 | 不保留 adapter 层 |
| `app/dl698_mapper_compat.*` | 删除 | W2 | 随 698 mapper |
| `mapper_645/`、`mapper_698/` | 删除 | W1/W2 | ROM 方案 A/B；生成式显式 switch 进 `app/ports/protocol/` |
| `tools/app_resource_tool/` | 删除 | W4 | ROM 方案 D；调用点迁资源端口 |
| `security/dl698_esam_port.c` | `app/ports/protocol/` | W5 | 产品端口 |
| `security/fr_698_esam.c`、`esam_pro.c` | `infra/drivers/security/esam/` | W5 | 芯片命令层；把 `stategrid_context_t` 换成不透明 ESAM 命令 ctx + data 缓冲指针（唯一非机械移动） |
| `persistence/` | `app/persistence/` | W5 | 机械移动 |
| `upgrade/` | `app/upgrade/` | W5 | 产品决定桩去留 |
| `firmware/gnu/` | `build/gnu/` | W0 | 同步 `tools/checks/check-firmware-link.py` 的 `GNU_DIR` |
| `build/instance_stategrid_meter.vcxproj` | 审计后删除或移 `build/` | W0 | 不被任何 `.sln` 引用，疑似陈旧 |
| `iar for arm/`、`iar for arm-boot/` | 保留 | W0-W5 | IAR 工具自有；每次移动同步 `.ewp` 源路径 |

## 4. 组件与清单

- 目录级组件：`target.metering.stategrid_single`（entry/context/board/tests 的显式短列表）、
  `target.metering.stategrid_single.ports`、`target.metering.stategrid_single.persistence`、
  `platform.stategrid_upgrade`、`security.esam.esam`（命令层）。
- `product.toml` 按组件选目录；目标级 `component.yaml` 不再出现约 90 条
  逐文件路径。
- `app/port_header`、`target.metering.stategrid_single.adapters`、
  `target.metering.stategrid_single.apps`、`.events`、`.freeze`、`.metering`、`.tariff`、
  `.mapper_645`、`.mapper_698`、`.tools` 这些组件随迁移删除；删除前先确认
  `check:components` 与 `product_manifest --check-all` 的闭包。
- `check:folder-shape`：迁移后同一目录不再有 `x_` 前缀兄弟与 `x/` 子目录并存。

## 5. 门禁与机械同步

每次移动同时更新：`product.toml`、各 `component.yaml`、IAR `.ewp`（56 处
mapper/security 路径）、`tests/CMakeLists.txt`、`tools/checks/check-firmware-link.py`、
`tools/generators/firmware_sim_manifest.py` 的源清单、`tools/ci_matrix.py` 的路径。
门禁不削弱：`check:layers`、`check:components`、`check:dead-code`、
`check:product-callers`、`check:platform-boundary`、`check:target-kernel`
保持原阈值；baseline 变更按现有 `--allow-raise` 流程登记理由。

## 6. 波次与验收

- W0（无 ROM 影响，机械）：build 描述合并、`app/ports/{protocol,core,services}`
  分组、删除 `app/adapters/`、组件清单瘦身、陈旧 vcxproj 审计。
- W1/W2：删 mapper，生成式显式 switch 落 `app/ports/protocol/`。
- W4：删运行时资源管理器。
- W5：业务实现合并 + security/persistence/upgrade 迁移。
- W6：board 接管寄存器访问（ROM 方案 F）。

每波验收：`./ci.sh` 相关 lane、验收 `verdict=clean`、`check:components`、
`check:layers`、`check:folder-shape`、`check:product-callers`、IAR/GNU 链接
同一组源；语料 0 差异（W1/W2/W5）。

## 7. 非目标

- 不动 IDIS 两个 target 的目录。
- 不新增 board/device/driver 抽象层，不恢复原厂 HAL。
- 不改持久化字节布局，不改协议线格式。
- 不为目录整洁新增运行时表或可变全局。
- 不在本设计里改 100 KiB gate。
