# mbase 访问器与 Linux 外设文件模拟方案

日期：2026-11-12
基线：`94bc0da3`
状态：方案待确认，未开工

## 1. 目标

1. `struct mbase_control_block_t` 的布局只被持久化层看到。其余 target 代码通过不透明句柄和领域方法访问。
2. Linux 主机用文件模拟 EEPROM 和 NOR flash，持久化路径可以真实运行、可以回归。

## 2. 硬约束

- 结构体不拆。`sizeof` 1368，`persistent_section_start` 849，`active_p` 852，`active_n` 904 不变。
- 只做本地提交，不 push。
- IAR 仍是权威固件构建。主机验证行为，不替代真机。
- 迁移业务规则时先补 domain 测试，再删旧实现。

## 3. 现状数字

- 79 个文件引用结构体，约 1460 处箭头访问，其中约 68 个文件参与构建。
- 结构体 213 个字段，179 个被真实访问；489 次读，616 次写，250 次取地址，48 次数组索引。
- 布局操作：112 处 `offsetof` 分布在 24 个文件，70 处 `nd_set_offset`，29 处 `sizeof(字段)`，62 处 `memcpy/memset`。
- 分域统计：适配器 6 个文件约 117 处；mapper_645 13 个文件 324 处；mapper_698 24 个文件 404 处；legacy 功能 21 个文件 352 处；组装入口 4 个文件约 92 处。
- 已有三种访问器模式：
  - `application/adapters/dl698/meter_base_view.h` 加 `targets/stategrid_meter/meter_base_adapter.c`，30 个指针 getter，231 次调用。
  - `fr_645_env` 加 `targets/stategrid_meter/fr_645_env_adapter.c`，12 个指针 getter，104 次调用。
  - `fr_698_env` 加 `targets/stategrid_meter/fr_698_env_adapter.c`，管 instance 和 pipeline，不碰 mbase 字段。
- `domain/metering/metering_energy_port.h` 已把电能账本变成不透明 `nd_energy_ledger_t`。
- 3 个只出现在 `#if 0` 死代码里的字段引用不存在，位于 `targets/stategrid_meter/mapper_698/map_698_action/action_f_Other.c:640-691`：`alarm_threshold1`、`alarm_threshold2`、`prepay_para_update`。生成访问器之前先删除。
- 文件模拟已有先例：`targets/stategrid_meter/board/eeprom_win.c` 用固定大小、`0xFF` 填充的磁盘文件实现 EEPROM 和 flash 驱动，但整文件包在 `#ifdef WIN32` 内。
- `tests/legacy/app_resource_tool_test_resource.c` 已经装配过文件设备，但没有接入 CMake/CTest。

## 4. 领域设计

### 4.1 mbase 的定位

`mbase_control_block_t` 不是领域聚合，而是一条遗留持久化记录。它把九个限界上下文的字段混在一个 1368 字节的布局里。DDD 的处理不是拆结构体，而是把它降级为 `target.stategrid_meter.persistence` 的私有存储格式，对外按上下文提供聚合句柄。

### 4.2 上下文地图

| 上下文 | 代表字段 | 消费者 | 接口位置 | target 实现 |
|---|---|---|---|---|
| 计量与电能 | `active_p/n[_dec]`、`MonthEnegery`、`UseEnergy`、`Energy_chksum`、`meter_const`、`power_dir` | domain.metering | `domain/metering/metering_energy_port.h`（已有） | `metering_energy_adapter.c` |
| 需量、费率、阶梯 | `TOUNo`、`STEPNo`、`StepSeason`、`Price`、`TOUPrice`、`STEPPrice`、`StepNum`、`Fee` | domain.tariff、645/698 mapper | `domain/tariff/tariff_state_port.h`（新增） | `tariff_state_adapter.c`（新增） |
| 事件与记录 | `*_status`、`*_duration`、`*_acc_time`、`active_flag`、`record_flag`、事件参数 | domain.events、698 mapper | `domain/events/event_state_port.h`（新增） | `event_state_adapter.c`（新增） |
| 冻结 | `minute_freeze_seq`、`frz_*`、`trigger_insfreeze_delay_sec` | domain.freeze | `domain/freeze/freeze_state_port.h`（新增） | `freeze_state_adapter.c`（新增） |
| 安全与 ESAM | 连接、认证超时、`rand8_645`、`AuthOn`、`key_state`、MAC 与密码计数 | domain.security、dl645/dl698 | `domain/security/security_state_port.h`（新增） | `security_state_adapter.c`（新增） |
| 通信与上报 | `Baut_*`、`clientaddr`、上报模式字、`report_2015state`、`report_piid`、645 上报状态 | domain.report、dl645/dl698 | `domain/report/report_state_port.h`（新增） | `report_state_adapter.c`（新增） |
| 显示 | LCD 时长、`AutoPtr`、`BackLightTmr`、`Page_ID`、`commdisp_*` | target display | `application/ports/display_state.h`（新增） | `display_state_adapter.c`（新增） |
| 负荷控制与继电器 | `relay_ctl_mode`、`cmd/mode/sta`、`alarmmin`、`relay_do`、`switch_*_succees` | domain.load_control、relay 适配器 | `domain/load_control/relay_state_port.h`（新增） | `relay_state_adapter.c`（新增） |
| 运行与测量 | 电压电流功率、温度、电池、`meter_start_cnt`、`metertype`、`run_state` | 计量输入、显示 | `application/ports/metering_input.h`（已有，补全） | `metering_input_adapter.c` |
| 持久化布局 | `static_*`、`dyn_*`、chksum、空白区、`id`、`os_fields` | 无外部消费者 | 仅 `targets/stategrid_meter/persistence/` | `legacy_energy_store.c` 等 |

### 4.3 两层接口

第一层是 target 内部的底座。一个不透明记录句柄加生成的分字段访问器。

```c
typedef struct nd_meter_record nd_meter_record_t;

nd_meter_record_t *nd_meter_record_from_instance(struct instance_t *instance);
uint32_t *nd_meter_record_active_p(nd_meter_record_t *record);
uint16_t *nd_meter_record_month_energy_dec(nd_meter_record_t *record);
```

生成器从结构体定义读取字段名和类型，产出 `targets/stategrid_meter/meter_record.h` 与 `.c`，所以约 1460 处访问可以机械替换，且不会漏字段。句柄藏在 `.c` 的结构体前向声明后面，调用方看不到布局。

访问形态决定 API 形态：

- 616 次写和 250 次取地址，所以 getter 必须返回可写指针，不返回值。
- 16 个数组字段按原维度返回，嵌套数组保留 `type (*)[N]` 形状。
- 112 处 `offsetof`、70 处 `nd_set_offset`、62 处整块拷贝无法用单字段指针表达。生成器额外产出按字段分组的偏移和大小访问器，或者把整块操作收进命名的 load/save 函数，由持久化适配器实现。
- 生成前先删除 3 个死字段引用。

第二层是消费者端口。每个跨层消费者只声明它需要的领域方法，由 target 适配器实现，内部再调第一层。

```c
/* domain/tariff/tariff_state_port.h，消费者是 domain.tariff */
struct nd_tariff_state;
struct nd_tariff_state *tariff_state_from_instance(struct instance_t *);
uint32_t nd_tariff_current_price(struct nd_tariff_state *);
uint8_t nd_tariff_switch_period(struct nd_tariff_state *, uint8_t slot);
```

原则：

- 有业务行为的地方给领域方法，不给 getter。例如事件状态用 `nd_event_begin/end/accumulate`，不用逐字段读写。
- 只有数组、缓存和纯数据表保留类型化 getter。
- 跨层消费者（domain/application）的接口头放在消费者自己的组件里。target 内部文件的接口头放在 target 对应目录。
- 持久化适配器是唯一允许 `offsetof`、`sizeof`、整块 memcpy 和校验和计算的地方。

### 4.4 组件与复用

- 领域方法模块留在 `domain/<context>/`，继续做纯函数和主机测试。
- 端口头归消费者组件。`component.yaml` 的 dependencies 由 `check_components.py` 按真实 include 强制。
- 文件模拟驱动作为可复用测试支持放 `tests/support/`，实现现有 `nd_store_t`。如果以后 Windows 仿真也要用，再提升到 `components/services/block_store`。

## 5. 迁移阶段

每个阶段独立提交，并以 `./tools/ci.sh` 全绿加专项检查结束。

- P0 脚手架。`nd_store_t` 的文件实现、`backupfiles/` 持久化回归、`tools/check_mbase_access.py` 加 allowlist。predicate：新 ctest 通过，checker 报出基线约 1460 处。
- P1 持久化收口。115 个 `offsetof`/`nd_set_offset` 点分布在 24 个文件，比预想大。先按能源、表底、上报状态三组分批收进 persistence 适配器。predicate：偏移探针不变，IAR 基线 205/205。
- P2 适配器收口。6 个 adapter 文件约 117 处访问改为上下文端口。predicate：adapter 目录 `mbase_cb->` 为 0。
- P3 上下文迁移。按事件、冻结、费率、安全、上报、显示、继电器、运行状态的顺序，每组先补 domain 测试，再迁移该组文件。predicate：每组文件数按 allowlist 递减，测试数递增。
- P4 mapper 迁移。先 645 后 698，机械替换为记录句柄访问器，行为由既有主机测试和样本回放保护。predicate：mapper 目录 `mbase_cb->` 为 0。
- P5 归零。allowlist 只剩结构体定义和 persistence。predicate：`check_mbase_access.py` 0 违规。

## 6. Linux 文件模拟

探查结论：主机侧已有 `nd_store_t` 存储缝，`targets/host/composition.c` 已经用它做电能 load/save。直接走固件资源管理器和 `dev_info_t` 不划算，`resource_tool` 把地址存进 `uint32_t`，在 64 位 Linux 上会截断，`pid_t` 也会和 glibc 冲突。

- 新增 `tests/support/file_store.c`，实现 `nd_store_t`：open/pread/pwrite/ftruncate，固定大小，`0xFF` 初始化，越界检查照 `infra/memory/byte_store.c`。不新增产品组件，避免清单改动。
- `backupfiles/` 放两个文件。`eeprom.bin` 按 EEPROM 设备大小初始化，持久化回归使用 1368 字节的 mbase 镜像。`flash.bin` 按 256K 和 4K 扇区初始化，提供擦除、写、读。
- 新增 `tests/unit/test_file_persistence.c`，被 CTest 的 glob 自动收录：
  1. 打开 `backupfiles/eeprom.bin`，把 mbase persistent 段映射到 offset 849。
  2. 执行计量累加、`legacy_energy_save`，关闭并重开文件，`legacy_energy_load` 到新的计量状态，断言电能值。
  3. 断言 `sizeof(struct mbase_control_block_t) == 1368`、`persistent_section_start == 849`、`active_p == 852`，并检查 852 起 172 字节记录。
  4. 对 `flash.bin` 做擦除、写、读、重开回读。当前产品没有 flash 消费者，先做存储层回归。
- 路径默认相对当前目录的 `backupfiles/`，可用参数或环境变量覆盖；CTest 在 `build/` 下运行，所以文件落在 `build/backupfiles/`。
- 不在本期：完整固件 main、资源管理器、调度器、UART/PLC/IRQ/看门狗、真机驱动。避免把主机回归当成真机验证。

## 7. 验证

- `tools/check_mbase_access.py`：统计每个文件直接字段访问，allowlist 只减不增；新增访问直接失败。
- `tests/` 增加每组上下文的 Unity 测试，覆盖领域方法的边界值。
- `./tools/ci.sh` 增加文件持久化回归和访问器检查。
- 每次提交后核对 `legacy_baseline` 205/205、偏移探针、`ctest`、固件链接。

## 8. 风险与取舍

- mapper 是最大风险面。第一层生成访问器让替换机械化，但 645/698 表驱动代码的读写语义仍要靠主机测试和样本回放兜底。
- 写入和取地址占多数（616 加 250），访问器必须返回可写指针，不能做成只读值接口。
- 112 处 `offsetof` 和整块拷贝是隐藏布局的真正难点。单字段访问器解决不了，必须配命名 load/save 函数或生成的布局元数据。
- 未参与构建的 legacy 文件仍 include 结构体头。生成器照常覆盖 213 个字段，但迁移分期只处理构建内的 68 个文件。
- Linux 上不要走固件设备路径。`resource_tool` 用 `uint32_t` 存指针，64 位会截断；定义 `WIN32` 会拉进 `windows.h`；`pid_t` 与 `time.h` 冲突。文件模拟统一走 `nd_store_t`。
- 跳过 architect 多模型竞技：用户已给定 DDD 原则，仓库已有 view 端口先例，形态已具体；代价是没有第二套独立设计对比。
