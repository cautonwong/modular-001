# module 与 unit 标准写法

ADR-0009 取消了 `component` 概念。本文规定 module 和 unit 的目录、描述符、归属
和测试形状，目标是新代码照抄模板就能接入，已有目录不会因为个人习惯各写各的。

两个词分工如下：

- **module** 是交付、ownership、版本和发布单位。全仓固定 12 个逻辑 module，每个
  在 `modules/<module>/` 下有一份 `hfp-module.yml` 和一份 `module.cmake`。module
  之间用 `build.depends` 组成 DAG。
- **unit** 是 module 内部的源码归属单位，改名前叫 component。unit 名和 layer
  不变；一个 unit 拥有若干显式 `.c/.h` 路径，并可声明它对其他 unit 的依赖。
  产品组合根在 `targets/<line>/<product>/module.cmake` 里拥有自己的 unit，没有
  独立 manifest，所以 module 数量保持 12。

目录和 include 可见性见 `docs/platform-layout.md`，module DAG 与演进路线见
`docs/adr/0009-module-only-architecture.md`，端口写法见
`docs/guides/port-binding.md`。

## 1. unit 目录和命名

目录决定 unit 名和层，不要手起名。unit 声明写在拥有该目录的
`modules/<module>/module.cmake`（产品目录写 `targets/<line>/<product>/module.cmake`）。

| 目录 | unit 名 | layer |
|---|---|---|
| `domains/<x>` | `domain.<x>` | `domain` |
| `components/protocol/<x>` | `protocol.<x>` | `protocol` |
| `components/profiles/<x>` | `profiles.<x>` | `profiles` |
| `components/ipc/<x>` | `ipc.<x>` | `ipc` |
| `components/ai/<x>` | `ai.<x>` | `ai` |
| `components/mod_abi` | `mod_abi` | `mod_abi` |
| `components/<类别>/<x>` | `<类别>.<x>` | 该类别 |
| `infra/<x>` | `infra.<x>` | `infra` |
| `infra/soc/<vendor>/<soc>` | `soc.<vendor>_<soc>` | `platform` |
| `infra/drivers/<class>/<chip>` | `driver.<class>_<chip>` | `platform` |
| `infra/third_party/<vendor>/<lib>` | `third_party.<vendor>_<lib>` | `platform` |
| `targets/<t>` | `target.<t>` | `product` |
| `targets/<t>/<子目录>` | `target.<t>.<子目录>`（跳过 `app/`） | `product` |

旧的 `nd_*` 组件名已在 2026-11-15 统一迁移到上表规则，现在没有例外。unit 名在
全仓所有 `module.cmake` 中唯一；同名 unit 出现在两个描述符里会被拒绝。

`profiles` 层承载跨芯片、跨 RTOS 复用的行业对象模型（国网单相、IDIS Pack3 等）。
它可以依赖 `core`、`domain`、`protocol`、`services`，不能依赖 `infra`、`platform`、
`product` 或 `legacy`；同一目录下的对象处理器、Schema 生成表和消费者定义的
端口头都留在 profile 里，产品 target 只做装配和实现端口。`check:units` 对
`profiles -> infra` 有自检负例。

## 2. module 描述符

module 是唯一有 manifest 的层级。`modules/<module>/hfp-module.yml` 只写 Zephyr
`module.yml` 标准字段，不污染标准 schema：

```yaml
name: nd-profiles-stategrid
build:
  cmake: modules/nd-profiles-stategrid/module.cmake
  depends:
    - nd-core
    - nd-proto-dl645
    - nd-proto-dl698
```

- `name` 必须等于目录名。
- `build.cmake` 必须等于 `modules/<module>/module.cmake`。
- `build.depends` 只能写 ADR-0009 允许的 module 边，并且必须与 unit 的跨 module
  依赖严格相等：unit `A` 用了 module `B` 的 unit，就必须声明 `A -> B`；声明了
  `A -> B` 却没有 unit 使用 `B`，也算失败。它由 `hfp_module_uses` 推导，不要手工
  维护一份会漂移的清单。
- `build.kconfig` 和 `blobs`（`path`/`sha256`/`type`/`version`/`license`）属于
  Zephyr 标准 schema，解析器接受；当前 12 个 module 都没有使用，闭源二进制
  module 的 ABI 元组走同目录 `abi.yml` sidecar（ADR-0009 §2.1）。
- module 版本由 Git tag 承载，owner 由 `CODEOWNERS` 约束，不在 manifest 里重复。

全仓只有这 12 个 module：`nd-third-party`、`nd-core`、`nd-proto-dl645`、
`nd-proto-dl698`、`nd-proto-dlms`、`nd-proto-modbus`、`nd-profiles-stategrid`、
`nd-profiles-idis`、`nd-hal-v85xxp`、`nd-hal-st`、`nd-hal-nxp`、
`nd-algo-ai-bin`。module 数量、名字和允许边以 `tools/lib/modules.py` 为准。

## 3. unit 描述符

`module.cmake` 是逐行字面量，只接受三种语句，其他语句一律报错：

```
hfp_module_unit(<unit> <layer>)
hfp_module_source(<unit> <path>)
hfp_module_uses(<unit> <unit>)
```

- `hfp_module_unit` 声明 unit 名和 layer，必须位于它任何 `source`/`uses` 之前。
  layer 取自第 1 节表格。
- `hfp_module_source` 列出一个具体文件，仓库根相对路径，必须真实存在。没有目录
  扫描，源码覆盖是可判定的；同一 unit 重复列同一路径失败。构建只用显式源列表，
  所以“目录里有文件就自动进固件”的行为不存在。
- `hfp_module_uses` 声明对另一个 unit 的依赖。名字必须能解析到已声明 unit，否则
  失败。声明与实际 include 由 `check:units` 双向核对：未声明的 include 和没有
  include 的声明都算失败。

产品 unit 写在 `targets/<line>/<product>/module.cmake`，例如：

```
hfp_module_unit(platform.stategrid_board product)
hfp_module_source(platform.stategrid_board targets/metering/stategrid_single/board/board_io.c)
```

`product.toml` 的 `[selection]` 的 `domains`、`profiles`、`components` 都是 unit
名；被选中的 unit 必须存在，且产品必须选满依赖闭包。`targets/<product>/app` 只
写组合根。

## 4. 归属登记表

受跟踪的每个 `.c/.h` 必须落在下面三类之一，否则 `check:modules` 报
`not owned by any unit, exclude or test owner`：

| 登记表 | 行格式 | 用途 |
|---|---|---|
| `module.cmake` 的 `hfp_module_source` | `hfp_module_source(<unit> <path>)` | module 编译的源码，最常见的归属 |
| `tools/module_excludes.txt` | `module\|path\|reason-token` | module 拥有但不进交付镜像的源码 |
| `tools/module_test_owners.txt` | `module\|path` | 测试、formal、tool 源码的归属 |

`tools/module_exclude_reasons.txt` 定义 `module_excludes.txt` 可用的 reason
token，每行 `token|说明`。当前 token：`vendor-superset`、`host-only`、
`not-in-shipping-image`、`owned-by-lower-module`。表中出现未知 module、未知
token、或路径不存在都失败；`module_excludes.txt` 与 `module_test_owners.txt` 里
的路径删掉后必须同步删除对应行。

`product.toml` 的 `selection options:` 可以把选中 unit 收窄到具体 `.c`，但源
覆盖只看 unit 的 `hfp_module_source`：被收窄掉的源仍有 unit owner，不需要再写
`module_excludes.txt`。`module_excludes.txt` 只收 module 拥有、却没有任何 unit
`hfp_module_source` 的源。当前四个产品都没有使用 `selection options:`。

## 5. 接口文件

每个 unit 有一个公开头文件，其他 unit 只 include 它。

- 用仓库根相对路径 include，例如 `"domains/example/example.h"`。
- 头文件自己能编译。需要的前置类型用前向声明，不靠调用方先 include。
- 函数全部在头文件里声明。`check-arm.sh` 对 domain 和 components 启用了 `-Wmissing-prototypes`。
- 可变全局变量不进头文件。需要共享状态时给访问器，参考 `nd_fr698_time()`。
- 消费者定义的端口放在消费者 unit 里：协议端口在 `components/protocol/<protocol>/`，服务端口在 `components/services/<name>/`，共享能力端口在 `components/core/ports/`。实现放在 target 的组合根里绑定。模板见 `docs/guides/port-binding.md`，通用规则见 `docs/design/consumer-port.md`。
- 头文件不 include `targets/` 或 `infra/soc`。这些由 `check:platform` 和 `check:layers` 拦截。

## 6. 测试

- host 单元测试放 `tests/unit/test_<模块>.c`，用 Unity，必须有 `setUp` 和 `tearDown`。
- 测试断言用户可观察的值，不断言内部结构。
- unit 行为跨文件时，优先在 target 的 Python 验收用例里加一条，模板见 `docs/guides/acceptance-case.md`。

## 7. 新增 unit

在拥有该目录的 module 的 `module.cmake` 里追加三条：

```
hfp_module_unit(protocol.example protocol)
hfp_module_source(protocol.example components/protocol/example/example.c)
hfp_module_source(protocol.example components/protocol/example/example.h)
```

用 `hfp_module_uses(protocol.example <依赖 unit>)` 声明依赖。若依赖跨 module，
同步在接收方的 `hfp-module.yml` `build.depends` 里声明该 module，否则
`check:modules` 报 `used-but-undeclared`。新 unit 进产品时在 `product.toml`
的 `[selection]` 里加 unit 名。然后跑：

```sh
python3 tools/checks/check_units.py
python3 tools/checks/check_modules.py
```

不要为新 unit 建 `component.yaml` 或调用 `new_component.py`：这个概念已退役，
生成器也不再存在。

## 8. 新增 module

```sh
python3 tools/generators/new_module.py nd-example
```

生成器只接受 12 个 module 之一的名字和 ADR-0009 允许的 `--depends` 边，写出
`modules/<module>/hfp-module.yml` 与空的 `module.cmake`，已存在的目录直接拒绝。
生成后先加 unit，再跑 `python3 tools/checks/check_modules.py`。新增第 13 个
module 需要先改 ADR-0009 和 `tools/lib/modules.py` 的 `MODULES`/`ALLOWED`，不能
只建目录。

## 9. 检查器和规则码

`check:modules`（`tools/checks/check_modules.py`）校验声明图和归属。
`check:units`（`tools/checks/check_units.py`）校验 include 方向和产品闭包。
两个门禁都由 `ci_matrix.py` 注册，每次调用都跑内置 `--self-check`。

| 规则码 | 内容 | 典型失败信息 |
|---|---|---|
| R0 | 描述符 schema：只有三种语句、layer 已知、源存在、unit 唯一 | `unknown descriptor statement`、`source does not exist` |
| R1 | 底数：恰好 12 个 module 目录和 manifest，unit 索引非空 | `expected 12 manifests`、`unit index is empty` |
| R2 | module DAG 无环 | `module cycle: a -> b -> a` |
| R3 | 每条 `build.depends` 都是 ADR-0009 允许边 | `A -> B is not an allowed module edge` |
| R4 | `nd-core` 不依赖任何 `nd-profiles-*` | `nd-core unit ... may not use ...` |
| R5 | 跨 module 的 unit 依赖必须在 `build.depends` 中声明 | `a unit uses a unit in B but build.depends does not declare it` |
| R6 | 反向：`build.depends` 不能有 unit 没用到的边 | `declared but no unit edge uses it` |
| R7 | 源覆盖：每个受跟踪 `.c/.h` 有 unit、exclude 或 test owner | `not owned by any unit, exclude or test owner` |
| R8 | 登记表：module 已知、路径存在、reason token 已知 | `unknown reason token`、`stale path` |
| R9 | 迁到 `check:units` 的旧规则：禁目录、第二份 FIFO、产品闭包、include 方向与越层 | `application/ is banned`、`may not include ...`、`needs ..., but the product does not select it` |
| R10 | 退役清单：树里没有以旧清单名命名的文件，`tools/` 脚本也不再引用它 | `retired module manifest`、`still reads the retired module manifest` |

`check:units` 用 `tools/component_edges_exceptions.txt` 登记
`rule|src|dst|reason` 例外，只允许登记 FORBIDDEN 边；不再匹配任何违规边的行会
失败。当前该表为空，回归用 self-check 夹具覆盖，不要为真实 unit 新增
per-finding 例外来绕过层方向。

## 10. 检查清单

- [ ] 目录在正确的层，unit 名由目录推导，且全仓唯一。
- [ ] unit 声明在拥有它的 `module.cmake`，源逐文件列出且真实存在。
- [ ] 跨 module 依赖由 `hfp_module_uses` 推导，并且与 `build.depends` 一致。
- [ ] 没进交付镜像的源登记在 `module_excludes.txt`，reason token 已知。
- [ ] 公开头文件独立可编译，函数有原型。
- [ ] 没有可变全局，没有跨层 include。
- [ ] 依赖只列实际 include 的 unit。
- [ ] 有单元测试或验收用例覆盖新行为。
- [ ] `python3 tools/checks/check_modules.py` 和 `python3 tools/checks/check_units.py`
      都通过。
