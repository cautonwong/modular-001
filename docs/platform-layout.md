# 平台层目录与可见性规范

状态：2026-11-13 提案。适用于 `modular-001` monorepo 的多 SoC、多 board、多 RTOS 产品线。

本文只回答三件事。平台代码放在哪。谁能 include 谁。产品线如何扩展和定制。扩展步骤见 `docs/guides/product-platform-extension.md`。

## 1. 结论

平台不是一层，而是四类资产加一个第三方区。

```
platform = soc + drivers + board + rtos
infra/third_party = 原样引入的上游代码
```

产品只做装配，不实现平台细节。

```
product = domain profile + protocol adapters + platform(soc + board + rtos)
```

平台差异只允许出现在 `infra/soc`、`infra/drivers`、`infra/rtos/overrides` 和 `targets/<product>`。domain 和 components 不出现具体 SoC、board、RTOS 的头文件或条件编译。

共享基础层是 `components/core`（`core.types`、`core.utils`、`core.buf`、`core.bus`、`core.fifo`、`core.ports`），
不依赖任何组件，规则和新增步骤见 `docs/guides/foundation.md`。

`nidavellir` 已在 Wave 6 删除。目录、include 路径、组件清单和检查器例外一起移除；调度循环归 product target。

## 2. 目录布局

```
infra/
  soc/
    <vendor>/<soc>/            # 厂商 HAL、启动文件、链接脚本、SoC 外设
  drivers/
    <class>/<chip>/            # 可复用器件驱动，例如 metering/rn8209
  rtos/
    <rtos>/                    # 具体 RTOS 实现/胶水；不做共享抽象
  third_party/
    <vendor>/<library>/        # 上游原样代码，附 LICENSE 和版本
    arm/cmsis/                 # CMSIS core
    freertos/                  # 外部 RTOS checkout，原样引入；内核目录不提交
    zephyr/                    # 外部 RTOS 内核，原样引入
  boot/
    <boot>/                    # 独立 boot 镜像和升级工具
  security/                    # 自研安全适配层
  kernel/                      # 旧 kernel，legacy
  memory/                      # 旧 infra，legacy

targets/
  <product>/                   # 组合根
    app/                       # main、任务创建、端口绑定
    board/                     # 产品默认 board 包：引脚、器件实例、初始化
    config/                    # 产品参数
    build/                     # IAR/CMake/链接脚本
    tests/                     # 产品级测试

targets/
  <line>/
    <product>/
      product.toml               # 选择 components 和 platform 组件

```

多 SoC 用 `infra/soc/<vendor>/<soc>` 区分。RTOS 入口与配置放 `targets/<product>/`，需要内核源码补丁时放 `infra/rtos/overrides/<rtos>/`。board 放 `targets/<product>/board`，因为一块 board 对应一个产品。多个产品共享时复制，不设 `infra/boards`。第三方库统一放 `infra/third_party/<vendor>/<library>`，不改上游目录结构。

### 2.1 当前 SoC 包

| 包 | 内核 | 工具链 | 说明 |
| --- | --- | --- | --- |
| `infra/soc/v85xxp/v8500` | Cortex-M0 | `arm-none-eabi-gcc` | 存量计量镜像，厂商头在 `vendor/` |
| `infra/soc/st/stm32u5` | Cortex-M33 | `arm-none-eabi-gcc` | 寄存器级包，板级时钟留在 target |
| `infra/soc/nxp/mcxn947` | Cortex-M33 | `arm-none-eabi-gcc` | 双核 AMP 参考目标的 SoC 包 |
| `infra/soc/renergy/rn8615` | RV32IMA（Nuclei N200/N300） | `riscv64-unknown-elf-gcc` | RN831x/RN861x 双核，Core 0/1 用 `ND_RN8615_CORE1` 区分核内别名 |

`targets/energy_control/rn8615_dualcore` 是 RN8615 V2 100pin 参考组合根：
`build/toolchain` 固定 RISC-V 工具链，`board/` 存引脚、时钟、链接脚本与共享
SRAM，`core0/` 与 `core1/` 各自链接独立 ELF。该工具链不带 libc，两镜像共用
target 内的 freestanding shim；ThreadX 6.4.3 用上游 `ports/risc-v64/gnu`
端口在 RV32 下编译，target 只补 trap/timer 胶水。RN8615 使用 target 自带
`core0/entry_threadx.c`（静态 `TX_THREAD`，与共享入口相同的静态创建契约）；
共享 `infra/rtos/threadx` 组件还带 ThreadX Modules 胶水，而 6.4.3 没有
RV32 GNU 的 Modules 端口，所以不整包选择。内核源码由 `THREADX_KERNEL_DIR`
指向仓库外 checkout，不伪造内核。

## 3. 归属规则

判断归属只看两个问题。这段代码是否被多个产品复用。它是否直接依赖具体硬件或 RTOS。

| 资产 | 目录 | 归属 | 复用边界 |
|---|---|---|---|
| 厂商 SoC HAL、启动、链接 | `infra/soc/<vendor>/<soc>` | 平台组 | 同一 SoC 的所有 board |
| 器件驱动 | `infra/drivers/<class>/<chip>` | 平台组 | 同一器件的所有 board |
| 产品 board 包 | `targets/<product>/board` | 产品线 | 一块 board 对应一个产品，共享时复制 |
| RTOS 入口、配置与胶水 | `targets/<product>/` | 产品线 | 只被该 target 构建；不形成共享抽象 |
| RTOS 源码覆盖/补丁 | `infra/rtos/overrides/<rtos>/` | 平台组 | 可选；注明来源和适用内核版本 |
| 产品组合根 | `targets/<product>` | 产品线 | 不对外复用 |
| 产品独有板级覆盖 | `targets/<product>/board` | 产品线 | 只服务该产品 |
| 上游库 | `infra/third_party/<vendor>/<library>` | 平台组 | 只允许 infra 适配层 include |
| 业务能力 | `domains/`、`components/` | 领域组 | 所有产品 |

三个容易放错的点。

- **一块 board 对应一个产品**。board 放 `targets/<product>/board`。多个产品需要同一块板时复制一份到各自的 target，不建 `infra/boards`。
- **driver 不放在 board 里**。RN8209、EEPROM、LCD 这类器件驱动放 `infra/drivers`，board 只提供引脚和设备实例。
- **RTOS 内核、配置和产品胶水分开**。外部内核放 `infra/third_party` 或环境 checkout。`FreeRTOSConfig.h`、任务创建和端口接线放选中的 product target；`infra/rtos/` 只保留 README 和可选的 `overrides/`，不定义共享 `nd_os_port_t`，也不要求 domains/components 走统一 OS 抽象。

## 3.1 RTOS 选择规则（2026-11-13 修订）

RTOS 不做通用适配层。具体 RTOS 的选择、配置和绑定只发生在 product target。

- 外部内核原样放 `infra/third_party/freertos/`（或对应 RTOS 目录），保留 LICENSE 和版本。
- `FreeRTOSConfig.h`、`freertos.c`、任务/队列/工作队列和端口接线放 `targets/<product>_freertos/app/`。
- `infra/rtos/` 不放入口、配置或 glue；需要覆盖 RTOS 源码时放 `overrides/<rtos>/`，注明来源、适用内核版本和理由。它不是共享抽象层，不暴露 `nd_os_port_t`，也不强制 domains/components 使用统一 OS API。
- 需要换 RTOS 时，复制 product target 和构建配置，改具体依赖；共享 layer 仍不得出现 `FreeRTOS.h`、`xTaskCreate`、RTOS 句柄。
- target 可以直接 include 具体 RTOS 头并调用其 API；`tools/checks/check_platform_boundary.py` 只禁止 domain 和 components 这样做。

## 4. 可见性矩阵

行是消费者，列是提供者。`Y` 表示允许 include，`-` 表示禁止。

| 消费者 \ 提供者 | domain | components | infra/soc | infra/drivers | infra/rtos | infra/third_party | targets |
|---|---|---|---|---|---|---|---|
| domain | Y | - | - | - | - | - | - |
| components | Y | Y | - | - | - | - | - |
| infra/soc | - | - | Y | - | - | Y | - |
| infra/drivers | - | - | Y | Y | - | Y | - |
| infra/rtos | - | - | Y | - | Y | Y | - |
| components/security | - | - | Y | - | Y | Y | - |
| targets/<product> | Y | Y | Y | Y | Y | Y | Y |

`application/`、`application/ports`、`application/adapters` 是禁用路径，矩阵里没有该层；
`check:layers`、`check:units` 与 `check:modules` 对目录和 include 都直接失败。

补充规则。

- `infra/third_party` 只能被 `infra` 适配层和 `targets` include。domain 和 components 一律禁止。
- `targets` 是唯一同时看见全部层的目录。其他 target 不允许互相 include。
- `targets/<line>/<product>/product.toml` 只做选择，不写代码，不 include 任何头。
- `infra/drivers` 只依赖总线回调和自己的头，不 include board 引脚或产品配置。
- RTOS API 只允许在 target 的 RTOS 入口和 `tests` 的契约编译里直接调用；`infra/rtos/overrides/` 只放 RTOS 源码补丁。共享业务代码只使用消费者定义的端口。

## 5. 组合与构建

产品描述是唯一的平台选择点。

```yaml
# targets/metering/idis_single/product.toml
name: meter_electricity_single_phase_idis
components:
  - domain.metering
  - services.mbus
  - protocol.dlms
  - soc.v85xxp_v8530
  - driver.rn8209
  # RTOS 由 target 具体选择和绑定，不在 product.toml 里做通用抽象
```

规则如下。

- 每个 SoC、driver 目录都对应一个 `platform` 层 unit，在拥有该目录的 module 的 `module.cmake` 里用 `hfp_module_unit`/`hfp_module_source` 声明，`name` 使用 `<类别>.<名字>`。RTOS 不做通用组件选择，由 target 直接绑定。
- 产品 board 在 `targets/<product>/board`，不进入 `product.toml` 的 unit 选择。多个产品共享时复制到各自 target，不设 `board.<名字>` unit。
- `product.toml` 的 `components` 列表选择业务 unit、协议 unit 和平台 unit；RTOS 由 target 直接选择和绑定。`tools/checks/check_units.py` 校验名字存在且依赖闭包选满。
- `product.toml` 可用 `selection options:` 把某个选中组件收窄到具体 `.c`（仓库相对路径，必须属于该组件）；没有条目的组件贡献全部源。两个 IDIS 产品以此只选固件实际链接的 `core.types/utils.c` 和 `protocol.dlms/src/nd_axdr.c`。
- `targets/<product>/app` 只写组合根。创建对象、绑定端口、启动节拍，不写业务规则。
- `product.toml` 是选择描述；IDIS 的 CMake 从 `product_manifest.py --cmake` 生成 `PRODUCT_SOURCES`，按层过滤后再显式补 target、协议和维护源，`check:product-link` 逐源核对链接输入与解析清单。IAR 工程和 CMake 目标都不应出现两套互相矛盾的平台清单。
- 同一产品可以选多个 board 变体，但一次构建只选一个。变体差异放在 `targets/<product>/board`。

## 6. 强制检查

新增目录后同步扩展三个检查器。否则规范只是一段文字。

| 检查器 | 需要的改动 |
|---|---|
| `tools/checks/check_layers.py` | `ALLOWED` 允许 `infra` 和 `targets` include `infra/third_party`，其余层禁止 |
| `tools/checks/check_platform_boundary.py` | `PLATFORM_PREFIXES` 增加 `infra/drivers/`、`infra/third_party/`；`PLATFORM_IMPLEMENTATION` 增加 `infra/drivers`、`infra/third_party` |
| `tools/checks/check_modules.py` | 第三方库默认不进入产品选择；需要选择时把 `infra/third_party` 的源登记到 `nd-third-party` 的 unit，并在 `module.cmake` 声明 |
| `tools/checks/check_rtos_targets.py` | `targets/*_freertos` 必须有 `app/freertos.c` 和 `app/FreeRTOSConfig.h`，内核不得复制到 target，不能 include 其他 target |

当前已经生效的规则保持不变。

- domain 不得 include `infra`、`targets`、`infra/third_party`。
- 共享层不得出现 `cpu_surport.h`、`target.h`、`lib_uart.h`、`zephyr.h` 等平台头。
- `tools/platform_boundary_baseline.txt` 只减不增。

## 7. 当前代码的迁移映射

| 现在 | 目标 | 说明 |
|---|---|---|
| `infra/soc/v85xxp` | `infra/soc/v85xxp/v8500` | 已完成。厂商头文件在 `vendor/`，源码在 SoC 目录，在 `nd-hal-v85xxp/module.cmake` 声明 unit |
| `infra/soc/cm0` | `infra/third_party/arm/cmsis` | 已完成。CMSIS 是上游代码 |
| `infra/soc/cpu_surport.h` | `infra/soc/v85xxp/v8500/cpu_surport.h` | 已完成。SoC 头随 SoC 走 |
| 厂商 crypto 上游库 | 已删除 | 无产品引用，厂商 crypto 上游库整体移除 |
| `infra/os/baremetal` | 已删除 | 第二个 main 不在任何 product；裸机循环在 target |
| `infra/boards/stategrid_single_phase` | `targets/<product>/board` | 已按复制拆分到 stategrid 和两个 IDIS target，`infra/boards` 删除 |
| `targets/metering/stategrid_single/app/rtos` | 已删除 | 内容迁到 `stategrid_context` 和 target 主循环 |
| `targets/metering/stategrid_single/board/cpu_v85xxp_isr.c` | 已从 target `soc/` 移到 `board/` | 板级中断入口归 target board；SoC 入口在 infra/soc |
| `infra/boot` | `infra/boot/vg8530` | boot 是独立镜像 |
| `nidavellir/` | 已删除 | 需要的调度能力由 target 主循环或外部 RTOS 提供 |

迁移按此顺序完成：先建目录并在 owning module 的 `module.cmake` 声明 unit，再搬 driver/RTOS 胶水，最后改 `product.toml`、构建并删除旧位置。board 默认留在产品 target，只有第二个产品复用时才提升。

## 8. 边界

- 平台层不实现业务规则。计量、费率、事件、冻结的语义只在 domain 和 components/services。
- board 文件只描述引脚、器件实例和初始化顺序。校准参数、费率表、对象模型不属于 board。
- 第三方库暴露的原生类型不穿透到 domain。适配层把它翻译成消费者端口的值对象。
- 产品线不修改 `infra/soc` 的厂商文件。需要改行为时在 `targets/<product>` 做覆盖。

## 9. 多 SoC / 多 RTOS 矩阵

矩阵由 `tools/checks/check_multi_soc_matrix.py`（静态包形状）和
`tests/platform`（ARM live 镜像）共同守住；架构、寄存器与 pin 事实见各 SoC
目录 README。`infra/soc` 的每个包只提供寄存器级原语，board 和产品组合根负责
板级选择。

| SoC 包 | 内核 | 已链接 runtime | 产品 target | 证据边界 |
| --- | --- | --- | --- | --- |
| `infra/soc/v85xxp/v8500` | Cortex-M0 | 裸机、FreeRTOS | `targets/metering/{stategrid_single,idis_single}` | ARM 交叉编译 + 链接断言；无 HIL |
| `infra/soc/st/stm32u5` | Cortex-M33 | 裸机、ThreadX、uC/OS-III | `tests/platform` | 编译/链接；Renode 模型缺失时 SKIP |
| `infra/soc/nxp/mcxn947` | Cortex-M33 | 裸机、FreeRTOS | `targets/{energy_control/bms_pcs_dualcore,edge_ai/arc_diag_node}` | 编译/链接；无板无 HIL |
| `infra/soc/renergy/rnc406` | RV32I 双核 N320 | 裸机、FreeRTOS、ThreadX | `targets/edge_ai/rnc406_ref` | RV32 交叉编译/链接 + 静态验收；无板、无 Renode 模型，HIL 全 pending |

RISC-V 产品在 `build/toolchain` 指定 `cmake/toolchains/riscv64-unknown-elf.cmake`（与 RN8615 共用），
构建环境用 `RISCV_TOOLCHAIN_DIR` 指向 `riscv64-unknown-elf` GNU 工具链；
ThreadX 变体用 `THREADX_KERNEL_DIR` 指向 6.4.3 上游 checkout。内核源码不进
target，芯片相关 low-level 胶水留在 product target 的 `core0/`。
