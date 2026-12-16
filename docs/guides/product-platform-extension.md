# 产品线平台扩展指南

本文面向产品线和平台组。目录归属和可见性规则见 `ARCHITECTURE.md`；module 与 unit 的形状由 `check:modules`/`check:units` 约束；端口绑定见 `docs/guides/port-binding.md`，验收用例见 `tests/acceptance/README.md`。这里只给步骤和检查清单。

扩展按六条轴组织。SoC、Domain、Target、已有 Domain 演进、Protocol、Board。共同规则是显式选择、新代码只进入 `product.toml` 声明的闭包、不复制 target 目录、不在共享层写产品 `#ifdef`、不建 `infra/boards/`。已有产品的字节和行为是兼容性基线。

## 0. 先选组合

一个产品在 `targets/<line>/<product>/product.toml` 里选择平台、组件和预算。

```toml
name = "meter_electricity_single_phase_idis"
version = "0.1.0"
line = "metering"
target = "idis_single"

[platform]
soc = "v85xxp/v8500"
runtimes = ["baremetal", "freertos"]
transports = ["poll", "irq"]
phases = 1

[selection]
domains = ["domain.common", "domain.metering"]
profiles = ["profiles.idis_pack3"]
components = ["core.types", "protocol.dlms", "soc.v85xxp_v8500", "driver.metering_rn8209"]

[budgets.idis_single_baremetal_poll]
rom_bytes = 87244
ram_bytes = 65536
stack_bytes = 13107
wcet_us = 2000
```

产品目录只放组合根。

```
targets/<product>/
  app/          main、对象创建、端口绑定、entry_<runtime>.c
  board/        产品 board 包，引脚、器件实例、初始化
  config/       产品参数
  build/        IAR/CMake/链接脚本
  tests/        产品单元和验收测试
```

`runtimes` 和 `transports` 是构建开关。一个 target 目录出多个镜像，不复制目录。

## 1. 新增 SoC

适用场景。引入一颗新的计量 MCU。

1. 建目录 `infra/soc/<vendor>/<soc>/`。现有例子是 `infra/soc/v85xxp/v8500`，厂商头放在其 `vendor/` 子目录。
2. 原样放入厂商 HAL、启动文件、链接脚本和 CMSIS 依赖。不要改厂商文件。
3. 在 `nd-hal-<vendor>` 的 `modules/nd-hal-<vendor>/module.cmake` 里声明 unit。

```
hfp_module_unit(soc.<vendor>_<soc> platform)
hfp_module_source(soc.<vendor>_<soc> infra/soc/<vendor>/<soc>/<启动文件>.c)
hfp_module_source(soc.<vendor>_<soc> infra/soc/<vendor>/<soc>/<头文件>.h)
```

   每个源逐文件列出；不编译的厂商源登记到 `tools/module_excludes.txt`。

4. 提供最小启动路径。时钟、看门狗、系统节拍、UART 控制台。
5. 在 `product.toml` 的 `[platform]` 选择 `soc = "<vendor>/<soc>"`，并在 `[selection] components` 列出 `soc.<vendor>_<soc>`。
6. 在 `targets/<product>/app` 和 `board/` 里绑定 `nd_clock_port_t`、`nd_store_t`、`nd_measurement_port_t` 等端口。
7. 加 host 编译冒烟测试。没有硬件的部分用 fake 端口。
8. RISC-V SoC（例如 RNC406）：`build/toolchain` 写
   `riscv64-unknown-elf.cmake`（marker 文件的内容是 `cmake/toolchains/` 下的文件名，
   不是路径），构建环境设置
   `RISCV_TOOLCHAIN_DIR` 指向 `riscv64-unknown-elf` GNU 10.2 工具链。SoC 包用
   `startup.S` 提供 `_start` 和 direct-mode trap entry；芯片相关 ThreadX
   low-level 胶水（mtvec、mtime、trap 包装）放 product target 的 `core0/`，
   上游 `ports/risc-v64/gnu` 的上下文代码不整体复制进仓库；`tx_thread_context_restore.S` 因上游 RV64 的 `240(sp)` 槽位必须在 target 的 `core0/` 提供 RV32 覆盖。ThreadX 变体需要
   `THREADX_KERNEL_DIR` 指向 6.4.3 checkout；RT-Thread 外部内核用
   `RTTHREAD_KERNEL_DIR` 指向 5.1.0 checkout；uC/OS-III 用 `UCOS3_KERNEL_DIR`；
   Zephyr 用 `ZEPHYR_KERNEL_DIR` 指向含 `.west/config` 的 4.3.0 workspace，
   本地实构建还需安装 `west` 与 Zephyr Python 依赖，并设置
   `ZEPHYR_TOOLCHAIN_VARIANT=cross-compile` 和 `CROSS_COMPILE` 指向
   `arm-zephyr-eabi` 工具链前缀（CI 已设置）；
   `product.toml` 的 `runtimes`
   允许 `baremetal`、`freertos`、`threadx`、`zephyr`、`rtems`、`ucos3`、`rtthread`。

不要做。不要把 SoC 头文件暴露给 domain 或 components。不要在 `infra/soc` 里写产品业务。

## 2. 新增或修改 board

适用场景。同一 SoC 换一块板，引脚、器件、电源时序不同。

默认规则是一块 board 对应一个产品，board 放 `targets/<product>/board/`。

1. 建目录 `targets/<product>/board/`。
2. 放板级文件。`board.c`、`pins.c`、`devices.c`、`board.h`。
3. 板级文件只做三件事。配置引脚，实例化 `infra/drivers` 里的器件，按顺序初始化。
4. 产品选择自己的 board。`product.toml` 里不把 board 当组件，board 随产品 target 构建。
5. 多个产品需要同一块 board 时，复制到各自的 `targets/<product>/board/`。不建 `infra/boards/`，也不做共享 board 组件。
6. 同一产品需要多个硬件版本时，保留一个 target 和一个 `app/`，把 PCB 差异（引脚、器件、电源时序、链接内存映射）放 `board/<variant>/`，由 target 的 CMake 选择 board 目录。不要复制出 `targets/<product>_revb/` 这样的孪生 target。
7. 复制后各产品可以独立修改引脚和器件，不需要向后兼容另一块板。

检查。board 不 include 其他 `targets/`。board 不写费率、对象模型、事件规则。新增硬件版本不改 `app/` 业务接线。

## 3. 新增 RTOS

适用场景。从裸机换到 FreeRTOS 或 Zephyr。

`nidavellir` 已删除，不再作为新产品的选项；产品 target 自带主循环。

FreeRTOS 按 `docs/device-model.md` 的 target 边界处理，不做通用 RTOS 适配层。

1. 外部内核 checkout 放 `infra/third_party/freertos/`（目录不提交），或在构建时设置 `FREERTOS_KERNEL_DIR` 指向 FreeRTOS 11.3.3；保留 LICENSE、`portable/GCC/ARM_CM0`、`portable/MemMang`。
2. 保持一个 target 目录和一个 `app/`。在 `product.toml` 的 `[platform] runtimes` 里同时列出 `baremetal` 和 `freertos`；不复制 `targets/<product>_freertos/` 孪生目录。
3. 在 `app/` 放 `FreeRTOSConfig.h` 和 `entry_freertos.c`；入口只做任务、队列、工作队列、ISR 投递和端口接线，`app_core.c` 保持零 OS 头文件。
4. `infra/rtos/` 只保留 README 和可选的 `overrides/`；入口、配置和胶水放 target 的 `app/`。它不是共享抽象层，不定义 `nd_os_port_t`，不提供公共 adapter。
5. target 的 CMake 直接加入内核、CM0 port、heap 和 `FreeRTOSConfig.h`；内核源码不复制到 target。
6. target 直接 include `FreeRTOS.h` 并调用 `xTaskCreateStatic` 等 API；共享层仍不得出现这些头或调用。
7. 换其他 RTOS 沿用同一模式。`entry_<rtos>.c` 进同一 `app/`，`runtimes` 选中，不复制 target，不做通用 OS 端口。

检查。`tools/checks/check_rtos_targets.py` 要求 `app/` 同时有 `entry_baremetal.c`、`entry_freertos.c`、`app_core.c` 和 `FreeRTOSConfig.h`，并拒绝内核被复制进 target。`tools/checks/check_platform_boundary.py` 只检查 domain、components 和 `infra` 非平台实现；target 可以直接调 RTOS API。新代码不要让 domain 出现 `k_thread`、`ndv_tasklet` 或 `xTaskCreate`。

## 4. 新增驱动

适用场景。新增计量芯片、EEPROM、LCD、继电器、M-Bus 收发器。

1. 建目录 `infra/drivers/<class>/<chip>/`。`<class>` 用 `metering`、`storage`、`display`、`io`、`comm`。
2. 驱动只依赖总线和 GPIO 端口，不直接读 board 全局变量。
3. 在 owning module 的 `module.cmake` 里声明 `driver.<class>_<chip>`（`platform` 层），逐文件列 `hfp_module_source`。
4. board 负责实例化驱动并传入引脚和总线配置。
5. 驱动加 host 测试。用 fake 总线验证寄存器序列。

检查。驱动不 include `targets/`。驱动不包含产品校准参数。校准属于 target 的配置。

## 5. 引入第三方库

适用场景。lwIP、mbedTLS、FreeRTOS、CMSIS。

1. 放 `infra/third_party/<vendor>/<library>/`，保留上游目录结构和 LICENSE。
2. 不改上游源码。需要配置时用编译宏或适配层包装。
3. 建 `infra/<domain>/<vendor>_adapter/`，把上游 API 翻译成消费者端口。
4. 只有 `infra` 适配层和 `targets` 可以 include `infra/third_party`。
5. 在适配层 unit 的 `hfp_module_uses` 里记录依赖，不把上游类型写进公开头。

检查。domain 和 components 不得出现 `infra/third_party/` 或厂商头。适配层公开头只暴露值对象和不透明句柄。

## 6. 新增或修改 Domain

新增 Domain。

1. 在 `domains/<context>/<name>/` 建静态不透明公开头、纯 `.c` 和 host 单测；在 `nd-core` 的 `modules/nd-core/module.cmake` 加 `hfp_module_unit(domain.<context>.<name> domain)` 和逐文件的 `hfp_module_source`。
2. 状态用显式状态枚举加 `step(ctx, event) -> effects` 纯函数，或 `const` 描述符表；外部依赖声明成消费者定义的 `void *ctx` 端口。
3. 在 target 的 `product.toml` 的 `[selection] domains` 里选中，并由产品闭包调用；`check_product_callers.py` 拒绝无人调用的组件。

修改已有 Domain 按三档执行。

| 变更档 | 允许 | 规则 | 强制 |
|---|---|---|---|
| Tier 1 修 bug 或内部优化 | 原地改 | 公开头、存储字节数、wire/NVM 格式、不变量都不变；修根因，不留 workaround | 该 domain 的全部产品跑单测、验收、CBMC/TLA replay、ELF 预算和 golden NVM |
| Tier 2 增量扩展 | 原地加 | 只加纯函数、零默认值可选字段、只追加枚举或表行；不改签名、不重编号、不缩小 `*_STORAGE_BYTES` | 现有调用方原样编译，验收和 `check_public_structs.py` 证明零回归 |
| Tier 3 破坏性变更或 NVM 布局变更 | 按规则迁移 | 扩展-收缩：加新 API，单次改完所有仓库内调用方，再删旧 API；产品永久分歧抽成调用方 `const` 策略结构；NVM 变更升版本并保留读迁移器 | `check_legacy_compat.py`、`check_product_callers.py`、形式化门禁和 golden 语料 |

禁止在 `domains/` 里写产品名 `#ifdef`。产品差异用策略结构、描述符表或消费者端口表达。

## 7. 新增 Protocol

1. 在对应 module 的 `modules/<module>/schemas/<proto>.yaml` 声明 wire、register 或 object 表，用 `.local/linux-x86_64/bin/hx schema generate` 生成，`hx schema verify --strict-stale` 守漂移。
2. 建 `components/protocol/<proto>/`，在 `nd-proto-<proto>` 的 `module.cmake` 用 `hfp_module_unit(protocol.<proto> protocol)` 声明，只依赖 core、domain、services 和同层协议 unit；复用 `nd_wire_r_t`/`nd_wire_w_t` 游标、显式会话状态机和 `const` 功能码表；产品数据只经消费者定义的 `nd_<proto>_port_t`（`void *ctx`）。
3. 加 `tests/fuzz/fuzz_<proto>.c` 和 ASan/UBSan 单测；`tools/checks/check_fuzz.sh --strict` 跑 10k。
4. 在 `product.toml` 的 `[selection] components` 选中，在 `app/wiring_comm.c` 绑定端口。

检查。未选中的产品不编译、不链接新协议。不得出现 `nd_get`、`nd_set`、`nd_action` 之类弱类型查找接口。

## 8. 新增产品或 Target

1. 建 `targets/<line>/<product>/product.toml`，声明 `[platform]`（soc、runtimes、transports）、`[selection]` 和 `[budgets.*]`，需要时加 `[modules]`。
2. 建 `targets/<product>/`，只放 `app/`、`config/`、`build/`、`tests/` 和必要的 `board/`。
3. 在 `app/` 里创建对象、绑定端口、启动节拍；`app_core.c` 保持零 OS 头文件。
4. 加 `tests/acceptance/`，至少覆盖启动、端口绑定、一次完整业务链；缺入口时 `ci_matrix.py` 直接失败。
5. 跑 `tools/checks/check-idis-prep.sh` 或对应产品的检查脚本。
6. 确认 `product.toml` 里每个名字都能解析到 `module.cmake` 声明的 unit。

## 9. 定制已有产品

按改动类型选位置。

| 改动 | 放哪里 |
|---|---|
| 引脚、器件、电源时序 | `targets/<product>/board` |
| 计量芯片型号 | `infra/drivers/metering/<chip>` |
| 费率、对象模型、事件规则 | `domain` 或 `components` |
| 协议版本 | `components/protocol/<protocol>` |
| 产品参数默认值 | `targets/<product>/config` |
| 一次性产品差异 | `targets/<product>` |

不要为了一个产品改 `infra/soc` 的厂商文件。不要为了一个产品在 domain 加 `#ifdef`。

## 10. 提交前检查

- `tools/checks/check_layers.py` 通过。
- `tools/checks/check_platform_boundary.py` 通过，baseline 没有新增。
- `tools/checks/check_modules.py` 和 `tools/checks/check_units.py` 通过，`product.toml` 的选择都能解析。
- `tools/checks/check_rtos_targets.py` 通过，`entry_<rtos>.c` 和配置齐全且未复制内核。
- 新目录在 `module.cmake` 里有 unit 声明，`layer` 正确，源逐文件列全。
- domain 和 components 没有平台头。
- `targets` 之外没有 include `targets/`。
- `infra/third_party` 只被 `infra` 适配层和 `targets` include。
- 新驱动有 host 测试，新 board 有冒烟启动测试，新产品有完整业务链测试。
- 新 Domain 有 `check_public_structs.py` 和 `check_mutable_globals.py` 覆盖；新 Protocol 有 hx schema、libFuzzer 目标和 ASan/UBSan 单测。

## 11. 裸机还是 RTOS

先看业务需要的并发度，不要先选内核。

| 条件 | 选择 |
|---|---|
| 所有业务能在一个秒级 tick 里顺序跑完，驱动是轮询或短事务 | 裸机 |
| 有阻塞式驱动、协议栈、持久化后台任务或明确的优先级 | RTOS |
| RAM 余量小于 8 KiB，或 ROM 余量小于 2 KiB | 裸机，先做预算 |

裸机和 RTOS 的参考都是 `targets/metering/idis_single`。同一个 target 同时出
裸机和 FreeRTOS 镜像，共用业务对象，不共用任务模型。

规则。共享层不出现 OS API。domain 和 components 不 include
`FreeRTOS.h`，也不定义 `nd_os_port_t`。target 直接调用内核 API。不做通用
RTOS 抽象层。

## 12. RTOS 下怎么编程

推荐模型。一个业务 task 加一个工作 task，按职责分，不按外设分。

1. 业务 task 周期延迟 10 ms，秒变化时执行一次业务 tick。参考
   `targets/metering/idis_single/app/entry_freertos.c` 的 `app_task`。
2. 慢操作放工作 task。持久化、慢总线、文件写入走队列，请求合并。
3. 跨 task 只传消息或完成信号。队列传请求，二值信号量传完成，不用全局忙等。
4. 对象模型只允许一个 task 修改。写者 task 的优先级要低于修改者，或者写者在
   保存期间暂停修改者。当前 IDIS FreeRTOS target 让持久化 worker 优先级高于
   app task，app task 是唯一对象修改者。
5. ISR 只用 `FromISR` API，投递队列或任务通知。ISR 不调用业务逻辑、不阻塞、
   不写 EEPROM。
6. 掉电保存走队列加有限超时。超时值按 PMU 保持时间定，写在代码注释里。
7. 看门狗在长操作里也要喂。EEPROM 写端口已经在每次写前后清看门狗。
8. 栈按最坏路径测量。`vApplicationStackOverflowHook` 必须保留。
9. 优先级不要全相同。相同优先级的 task 用时间片，行为难复现。

检查。没有在 ISR 里调用阻塞 API。没有无界队列。没有两个 task 同时写同一个
对象或同一路 EEPROM。没有在 domain 出现 `xTaskCreate`、`k_thread`、
`ndv_tasklet`。

## 13. target 的组织和接线

target 是组合根，只做选择、创建和绑定。

```
targets/<product>/
  app/          main、对象创建、端口绑定、任务入口
  board/        引脚、器件实例、上电顺序
  config/       产品参数默认值
  build/        CMake/IAR/链接脚本
  tests/        产品单元和验收测试
```

接线顺序固定，方便对照和排错。

1. 启动 SoC。时钟、看门狗、系统节拍。
2. 初始化 board。GPIO、I2C/SPI/UART、继电器和显示引脚。
3. 打开存储和 flash 端口。
4. 创建对象模型。静态实例或组合根分配的实例。
5. 绑定端口。时钟、存储、计量、继电器、显示、通信，逐个检查非 NULL。
6. 加载持久化状态。
7. 应用产品默认值。
8. 启动节拍或调度器。

端口用编译期结构体或函数指针绑定，不做运行时注册表。target 可以 include
平台头和 RTOS API，共享层不可以。board 放 `targets/<product>/board`，多个产品
共享时复制，不建 `infra/boards/`。

验收。target 自己的外部契约由 `targets/<target>/tests/acceptance/` 覆盖，
共享测试只测共享逻辑。

## 14. 改已有 unit 时怎么保持兼容

产品清单按名字引用 unit，改名就是破坏性改动。

1. unit 改名。同时更新所有 `targets/metering/*/product.toml`、owning module 的
   `module.cmake` 和相关 `hfp_module_uses`，跑 `./ci.sh` 的
   `check:products`。不能只改一边。
2. 公共头。只加新函数、新字段。不改已有签名，不重排已有结构体字段。
3. 持久化布局。字段顺序和偏移是冻结的。`tools/checks/check-persistence.sh` 和
   `tools/legacy_probe.c` 会检查。加字段要版本化记录并写迁移。
4. 端口。端口由消费者定义。给端口加方法会打到所有 target 实现。优先新增
   可选函数指针并判 NULL，或者新增端口。
5. 枚举和 OBIS 常量。只追加，不重编号。脚本表和 profile 会引用编号。
6. 旧 API。先迁移所有调用方，再删除旧实现。不要留长期转发壳。
7. 前向兼容。新字段放尾部，读取方忽略未知尾部字节，默认值取零。
8. 回归门禁。`check-persistence.sh`、`check_idis_audit.py`、target 验收和
   `check:products` 必须一起过。

## 15. 门禁清单

统一入口只有一个。

```sh
FREERTOS_KERNEL_DIR=<FreeRTOS 11.3.3 checkout> ./ci.sh
```

`ci.sh` 调用 `tools/ci_matrix.py`，按 target 发现并执行。

host 验证分四层。`host:test` 用默认优化跑单元测试；`host:strict` 用
`-Wall -Wextra -Werror -Wshadow -Wundef -Wstrict-prototypes
-Wmissing-prototypes -Wvla` 加 AddressSanitizer/UndefinedBehaviorSanitizer
重跑同一批测试；`host:analyzer` 用 GCC `-fanalyzer` 对生产库做路径敏感分析；
`host:sim-san` 用 ASan 和 UBSan 跑整机仿真、stategrid 验收矩阵和两个 IDIS 验收套件。
任何一层失败都算 CI 失败。约束写法、穷举边界和已知盲区见
`docs/guides/verification.md`。

干净检出验证。它把 HEAD 导出到临时目录并在那里跑同一份 `ci.sh`，只依赖 git
跟踪的文件。失败时保留目录，成功后可加 `--keep` 保留。

```sh
FREERTOS_KERNEL_DIR=<FreeRTOS 11.3.3 checkout> \
  python3 tools/clean_clone_check.py
```

共享检查。

- `check:modules`。module descriptor 语法、module DAG、source 归属和覆盖、登记表。
- `check:units`。unit 依赖方向、include 归属和产品选择闭包。
- `check:domain`。domain 契约。
- `check:rtos`。`entry_<rtos>.c` 和配置齐全，内核未被复制。
- `check:ids`。IDIS OBIS 常量表。
- `check:id-docs`。docs/idis 存在时跑 Blue Book、对象缺口和脚本目标校验；
  缺失时明确跳过。
- `check:audit`。IDIS 属性、方法和脚本的失败预算。
- `check:acceptance-matrix`。stategrid 169 行验收矩阵和用例一致性。
- `check:layers`。分层方向。
- `check:target-kernel`。target 里残留的旧 kernel 类型棘轮，当前为 0。
- `check:platform`。平台边界 baseline。
- `check:status-report`。`status.json` 的 schema、gate 证据和 pending 项自洽。
- `check:meter-record`。计量记录生成结果。
- `check:param-tables`。mapper_698 参数表长度不超过编译后的数组大小。
- `check:conversion`。生产库的转换告警不新增类别、不增长计数。
- `check:dead-code`。`#if 0` 死代码块不新增、不增长。
- `check:products`。产品 unit 闭包和依赖环。

target 检查。

- `stategrid_meter`。legacy 编译、ARM 严格编译、持久化偏移、实例边界、
  mbase 访问、固件链接。
- `idis_single`。一个 CMake 目录构建四个镜像（裸机/FreeRTOS × poll/irq）、
  `check_idis_firmware.py`（ELF section RAM/ROM、wired symbols、100 KiB
  预算断言）、17 个 Python 验收用例。
- `host`。共享单元测试，另跑 strict 和 analyzer 两层。
- `msta`。没有 build descriptor，矩阵跳过。

新 target 接入。放 `app/CMakeLists.txt`、`build/CMakeLists.txt` 或 IAR `.ewp`，矩阵会自动发现。
没有构建描述符的目录会被跳过，不会静默当成功。
