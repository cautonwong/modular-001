# 端口绑定模板

端口表达业务需要的一个动作。它不是设备驱动模型。仓库里没有 device ops、驱动注册表或运行期设备工厂，也不为"一个版本服务多个产品"设计抽象。一个 board 服务一个产品，产品在构建期选定，组合根直接调用具体实现。

## 1. 什么时候需要端口

domain、application 或 components 需要一项平台能力，但不能 include 具体实现时。

例子。背光开关、继电器反馈、参数读写、存储读写、上报发送。

不需要端口的情况。能力只在一个 target 内部使用。那就直接调用，不要为单次使用造接口。

## 2. 生成器

```sh
python3 tools/new_port.py --capability backlight \
  --action "set(bool enable)" --action "read(uint8_t *buffer, uint16_t length)"
```

生成 `application/ports/backlight.h`，只包含能力结构体和动作函数指针。动作按 `name(type arg, ...)` 传入，返回值固定为 `int`。生成后写 target 适配表、在组合根把表传给消费者的构造函数、补假端口测试。生成器不产生 `.c`、绑定函数或全局 `bound`。

## 3. 端口头文件

位置 `application/ports/<能力>.h`。

```c
#ifndef ND_APPLICATION_PORTS_EXAMPLE_H
#define ND_APPLICATION_PORTS_EXAMPLE_H

#include <stdbool.h>
#include <stdint.h>

/* 业务需要的动作，不出现设备类型、寄存器名或厂商头。 */
typedef struct nd_example_port {
    void *ctx;
    int (*read)(void *ctx, uint8_t *buffer, uint16_t length);
    int (*write)(void *ctx, const uint8_t *buffer, uint16_t length);
} nd_example_port_t;

#endif
```

消费者在构造函数里接收 `const nd_example_port_t *`，存进自己的不透明结构体，调用 `port->read(port->ctx, ...)`。没有绑定函数，也没有文件级可变指针。头文件不声明包装函数。

规则。

- `ctx` 不透明。头文件不解释它指向什么。
- 函数按业务动作命名。不要 `dev_ops`、`ioctl`、`board_ops`。
- 返回值用 `int`，0 表示成功，负数表示失败。
- 头文件不 include `targets/` 或 `infra/soc`。
- 端口按业务能力增长，不按板子数量增长。

## 4. target 侧适配

位置 `targets/<t>/app/<能力>_adapter.c`。

```c
#include "application/ports/example.h"
#include "targets/<t>/board/board_io.h"

static int example_read(void *ctx, uint8_t *buffer, uint16_t length)
{
    (void)ctx;
    return board_example_read(buffer, length) == 0 ? 0 : -1;
}

static int example_write(void *ctx, const uint8_t *buffer, uint16_t length)
{
    (void)ctx;
    return board_example_write(buffer, length) == 0 ? 0 : -1;
}

const nd_example_port_t *target_example_port(void)
{
    static const nd_example_port_t port = {
        .ctx = NULL,
        .read = example_read,
        .write = example_write,
    };
    return &port;
}
```

适配函数只做参数转换和错误码转换。业务判断留在 domain。

## 5. 组合根

组合根把适配表传给消费者的构造函数，消费者自己保存指针。

```c
consumer_t *consumer = consumer_create(alloc, target_example_port());
```

端口在构造时注入，先于第一次使用。host 测试构造时传假端口即可，不需要运行期注入框架。

## 6. 测试

- 端口消费者把假端口传给构造函数做单元测试，放在 `tests/unit/test_<模块>.c`。
- 适配层由 target 验收覆盖，见 `docs/guides/acceptance-case.md`。
- 断言可观察的返回值，不断言内部调用顺序。

## 7. 检查清单

- [ ] 端口只表达业务动作，没有设备类型或厂商头。
- [ ] `ctx` 不透明，头文件独立可编译。
- [ ] 端口由组合根构造注入，先于第一次使用，没有绑定全局。
- [ ] 适配函数不含业务判断。
- [ ] 有假端口的单元测试。

## 8. 绑定现状与 exactly-once 检查设计（2026-11-23）

第 2 节起的新端口用构造注入，没有绑定函数。platform 和 record_storage 已
迁移为构造注入；仓库里只剩 resource_access 一个旧端口用文件级 `bound` 指针
+ `*_bind()`，它违反第 7 节清单，是 P0-2 可变全局的最后剩余项：

| 端口 | 全局 | 绑定函数 | 调用者 | 使用点（不含 bind） |
| --- | --- | --- | --- | --- |
| `application/ports/resource_access.c` | `resource_access.c:bound` | `nd_resource_bind` | `targets/stategrid_meter/tools/app_resource_tool/resource_tool.c:1553`（固件内，函数 `resource_tool_bind`） | 同文件与单元测试，数量大 |

stategrid 固件 ELF 绑剩余这一个端口；IDIS 不绑这些端口。record_storage 的
10 个使用点（`fr_645.c`、`fr_698_connect.c`、`fr_axdr.c`，3 文件）已改为在
调用点经 `nd_fr698_record_storage(instance)` / `nd_fr645_record_storage(instance)`
取端口，`nd_record_storage_bind` 与两处可变全局（`record_storage.c:bound`、
`record_storage_adapter.c:port`）已删除。

### 8.1 exactly-once 检查

目标：在 DI 迁移完成前，让“漏绑/多绑”在 CI 失败。数据来源是链接后的
stategrid 固件 ELF，不是源码文本：

1. `tools/check_port_bindings.py` 对每个固件 ELF 用 `objdump -d` 取直接
   `bl`（ARM）/ `call`（host）边，统计指向每个 `nd_*_bind` 的调用数。
2. 冻结表 `tools/port_bindings.txt` 写 product → port → 允许的调用者函数
   （组合根或它调用的适配初始化），以及期望次数 1。
3. 0 次、>1 次、或调用者不在允许列表，都失败并打印实际调用者。
4. 间接调用（函数指针）不在计数内；今天没有这种写法。若将来出现，检查器
   报 0 次并要求更新冻结表。
5. 测试里的 bind 不在固件 ELF 里，天然不参与。

已落地：`check:port-bindings-sim` 检查 host `firmware_sim`，
`meter_electricity_single_phase_cn:port-bindings` 在 `./ci.sh` 里检查 stategrid
的 ARM ELF（由 `tools/check-firmware-link.py --elf` 保留），冻结表是
`tools/port_bindings.txt`。`--self-check` 覆盖 0 次、多次、调用者不符、
scratch 重复绑定和仅间接调用五种负例。冻结表里只剩一条边
（`nd_resource_bind`），在 ARM ELF 上实测 1 次。

这个检查只覆盖旧绑定端口；新端口没有绑定函数，`exactly-once` 由构造注入
在类型上成立（消费者只收到一个指针），不需要运行期检查。

### 8.2 最小 DI seam（P0-2 第一批）

做法按端口逐个迁移，顺序 platform → record_storage → resource_access。
platform 和 record_storage 已迁移；resource_access 是最后一个：

- 消费者函数接收 `const nd_<能力>_port_t *`，存进自己的不透明结构体；
  删除 `bound` 和 `*_bind()`。
- platform 已迁移：`stategrid_context_t` 持有 `nd_platform_port_t` 值，组合根
  `stategrid_platform_bind` 填表，目标侧用 `stategrid_platform_port(ctx)` 取
  端口。698 适配栈经 `fr_698_env.h` 的 `nd_fr698_platform(instance)` 在调用点
  取端口，不改 698 调用链。11 个调用点已改，`nd_platform_bind` 与两处可变
  全局已删除，冻结表删掉 platform 行。
- record_storage 已迁移：`stategrid_context_t` 持有 `nd_record_storage_port_t`
  值，`stategrid_record_storage_bind` 只填实例字段，目标侧用
  `stategrid_record_storage_port(ctx)` 取端口；698 栈经
  `nd_fr698_record_storage(instance)`、645 栈经
  `nd_fr645_record_storage(instance)` 在调用点取端口。10 个调用点已改，
  `nd_record_storage_bind` 与两处可变全局已删除，冻结表只剩 resource_access 行。
- resource_access 是 legacy 内核接口（accessor 已带 `void *ctx`），迁移最大，
  最后做。R0 已落地：`stategrid_context_t` 持有 `nd_resource_port_t` 值，
  `resource_tool_bind` 填 `ctx->resource` 后再调用 `nd_resource_bind`；目标侧
  用 `stategrid_resource_port(ctx)` 取端口，`nd_fr698_resource_access(instance)` /
  `nd_fr645_resource_access(instance)` 两个 accessor 由 R0 提供；698 侧在
  R0/R1 尚未被引用（ARM GC 丢弃，host sim 保留符号）。
- R1 已落地：mapper_645 的 120 个调用点（12 文件、65 个函数）在函数入口提升
  一次 `const nd_resource_port_t *port = nd_fr645_resource_access(instance);`，
  每个调用点改用 `resource_access.h` 新增的端口优先入口
  `nd_<动作>_port(port, ...)`。入口先查空端口和空回调（返回 -1），再调
  `port->fn(port->ctx, ...)`。旧 `nd_<动作>` 包装、`nd_resource_bind` 和
  `bound` 留到 R4，继续服务 mapper_645 以外的调用点；ARM ELF 上
  `nd_resource_bind` 仍恰好 1 次（调用者 `resource_tool_bind`）。ARM 账：
  text +560 B（ELF 保留的 7 个入口 190 B、65 次 hoist 调 accessor 约 260 B、
  链接 accessor 12 B，其余为寄存器压力与对齐；逐个调用点取 accessor 的写法
  更贵），data 和 bss 不变。未绑定 instance 的调用现在返回 -1，不再回落到
  旧全局 `bound`；组合根在调用前填 `ctx->resource`。
- R2 已落地：mapper_698 的 193 处文本调用点（19 文件、49 个函数，其中 2 处
  是注释里的旧示例）在函数入口提升一次
  `const nd_resource_port_t *port = nd_fr698_resource_access(instance);`，每个
  调用点改用端口优先入口。mapper_698 只用 6 个动作（get_index、set_index、
  set_offset、log_output、get_index_e2p、set_index_e2p），R1 已全部提供，R2
  没有新增入口。旧 `nd_<动作>` 包装、`nd_resource_bind` 和 `bound` 留到 R4；
  ARM ELF 上 `nd_resource_bind` 仍恰好 1 次（调用者 `resource_tool_bind`）。
  ARM 账：text 207,072 → 207,656 B（+584 B，其中 accessor 12 B、49 次 hoist
  约 570 B；调用点首参替换不增加指令，余量为对齐），data 584 B 和 bss
  30,212 B 不变。
- R3 批次 1 已落地：app 层 11 文件、61 个函数、138 个活动调用点改为在函数入口
  提升一次 `const nd_resource_port_t *port = nd_fr698_resource_access(instance);`
  后调用端口优先入口。文件：`metering/electrical_measurement.c`（15 函数）、
  `freeze/legacy/gs_freeze.c`（11）、`events/legacy/gs_record.c`（8）、
  `adapters/fr_645_report.c`（8）、`metering/legacy/energy.c`（5）、
  `apps/app_meter_base_entry.c`（3）、`events/legacy/gs_meter_program_event.c`
  （4）、`events/legacy/gs_rtc_err_event.c`（3）、`stategrid_meter_entry.c`（2）、
  `tariff/legacy/touFee.c`（1）、`application/adapters/dl698/fr_axdr.c`（1）。
  批次 1 的实际调用点需要 R1 曾以“无调用者”删掉的 4 个入口
  （`log_clean`、`log_append`、`log_append_revise`、`get_offset`），本次按真实
  调用者补回，入口仍是先查空端口和空回调再 `port->fn(port->ctx, ...)`；没有
  新增无调用者的入口。旧 `nd_<动作>` 包装、`nd_resource_bind` 和 `bound` 留到
  R4。ARM 账：text 207,656 → 207,936 B（+280 B，含 61 次 hoist 与 4 个入口），
  data 584 B 和 bss 30,212 B 不变；ELF 335,956 字节、233 个对象；
  `nd_resource_bind` 仍恰好 1 次（调用者 `resource_tool_bind`）。
- app 层剩余到批次 2：5 个普通文件共 7 个活动调用点、7 个函数（`display.c` 2、
  `meter_base_adapter.c` 2、`relay_control_adapter.c` 1、
  `esam_status_adapter.c` 1、`fr_645.c` 1）。另有 3 个回调适配文件、5 个
  仅拿 `ctx` 的函数：`dl698_parameter_adapter.c` 的 `read_parameter` /
  `write_parameter`、`metering_energy_adapter.c` 的 `parameter_read`、
  `tariff_lookup_eeprom.c` 的 `eeprom_read` / `eeprom_write`。
- 仅拿 `ctx` 的 5 个函数，分析结论：三处注册代码都把 stategrid 产品上下文
  指针写进不透明 `ctx`（`dl698_parameter_bind` 的 `port.ctx = instance`、
  `metering_energy_ledger_from_instance` 的 `parameter_store.ctx = instance`、
  `tariff_lookup_reload` 构造 store 时传 `instance`），所以调用时的 `ctx` 就是
  目标 accessor 会转成 `stategrid_context_t` 的同一个指针；今天直接传它给
  `nd_fr698_resource_access` 不构成未定义行为（有注册点证据），但依赖隐式
  约定。批次 2 的安全改法是在这三个适配器自己的注册行把 `ctx` 槽改成
  `&instance->resource`（`tariff_lookup_reload` 在构造 store 处做一次
  `stategrid_context_t` 转换），回调里把 `ctx` 当 `const nd_resource_port_t *`
  调端口优先入口。这是注册侧（调用方）的一行改动，不需要全局、service
  locator，也不改消费者接口。
- 批次 1 之后，产品代码里旧 `nd_<动作>` 文本调用剩 16 处：12 个活动点分布在
  上述 8 个文件，4 处注释示例留在已迁移的 `gs_freeze.c`、`gs_record.c`、
  `fr_645_report.c`。单测夹具另有两处 `nd_log_output` 调用，
  `test_rn8209c_get` 的夹具经 `nd_fr698_resource_access` 提供假端口（入口进
  链接后与夹具里旧的 `nd_get_index`/`nd_set_index` 定义冲突，已改夹具）；
  `fr_698_comm.c` 的 `WIN32_U_TEST` 也定义 `nd_get_index`/`nd_set_index`；
  IDIS 的两个 `legacy_stubs.c` 各定义一个 `nd_get_index`，都归 R4 处理。全部
  迁移后由 R4 删除旧包装、`nd_resource_bind` 和 `bound`。
- 每迁移一个端口，`check:mutable-globals` 的基线下降该文件集合占用的条目数；
  禁止用例外文件保留它们。
- 迁移前先落 8.1 的检查，保证旧绑定在过渡期不漂移。
