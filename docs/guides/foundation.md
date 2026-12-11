# 基础层 `components/core`

`components/core` 是本仓库的 foundation，位于 components 平面内，和
`protocol/`、`profiles/`、`storage/`、`security/`、`services/` 并列。它不依赖
任何其他组件，供 components 和 targets 使用。domain 不 include core（domain
只允许 `domains/`），infra 也不 include core。

## 现有组件

| 组件 | 内容 | 依赖 |
|---|---|---|
| `core.types` | `type_def.h`、`nd_span.h`、`measurement_scale.h` 等类型头 | 无 |
| `core.utils` | BCD/CRC/缓冲区工具、bitarithm、list、RTC 时间换算 | `core.types` |
| `core.buf` | 缓冲区 | 无 |
| `core.bus` | 订阅式总线 | 无 |
| `core.fifo` | 唯一的 FIFO 存储类型 `struct fifo_t` 和 `fifoBuf_*` API | 无 |
| `core.ports` | 跨平面共享能力的消费者定义端口头 | 无 |

`core.types` 是 header-only：产品只需要类型时选它，不需要为没有调用者的
工具函数付 product-caller 账。实现类工具在 `core.utils`，由真正使用它们的
产品选择。

## 判断标准

放进 core 的代码必须同时满足：

1. 不依赖平台。没有寄存器、SoC 头、RTOS 调用、`targets/`、`infra/`。
2. 与产品无关。换一个产品、换一块板子仍然成立。
3. 被两个以上不相关的组件使用，或者属于所有层共用的类型。

不满足就留在消费方：只被一个 target 使用的头放回该 target（例如
`resource_blocks.h`、`key_config.h`），只被 SoC 使用的代码进 `infra/soc`
（例如 tick 定时器 `time_link`），协议状态机进 `components/protocol`。

## 边界

- `check:units` 的 core 层规则：core 不能 include domain、protocol、
  services、profiles、storage、security、infra、platform、targets；
  `application/` 路径被直接拒绝。`core.utils` 只依赖同平面的 `core.types`。
- components 可以 include `domains/` 和 `components/`（含 core）。
- `infra/` 不能 include core、domains、components 或 targets。SoC 文件
  （`nd_v8500_irq.c`、`v8500_for_single.c`）只用 C11 头和 SoC 文件内的
  local helper；`check:layers`、`check:build-visibility` 和
  `tools/checks/check_build_visibility.py` 的 `infra -> components` 负例覆盖。
- `tools/checks/check-arm.sh` 严格编译 `domains/` 和 `components/`；公开头通过
  临时 TU include 检查独立可编译，不引入 host libc。
- 一个组件一个公开头。FIFO 只有 `components/core/fifo/fifo.h` 一个存储类型。
  在 domain 或 components 里定义第二套 FIFO 结构会被 `check:layers`/
  `check:units` 拒绝。
- `infra/kernel` 和 `infra/foundation` 不得存在：通用工具在 `core.utils`，
  类型在 `core.types`，tick 定时器进 `soc.v85xxp_v8500`。旧根目录本身没有
  专用检查；实际兜底是源覆盖（R7），这些路径下的 `.c/.h` 若不在
  `module.cmake`、`module_excludes.txt` 或 `module_test_owners.txt` 中登记，
  `check:modules` 会失败。

## 新增 core 组件

按 `docs/guides/module-standard.md` 的规则在 `nd-core` 的
`modules/nd-core/module.cmake` 声明 `components/core/<name>/` 的 unit，
layer 为 `core`、无 `hfp_module_uses`，然后在
`targets/<line>/<product>/product.toml` 的 `components` 里显式选中。不要从
core include 任何上层头；需要上层能力时，能力本身放错了位置。

## 验证

`check:units` 的自检覆盖 include 方向、core 允许和 infra 越层拒绝；`host:strict` 和 `host:sim-san` 编译并运行 core 的 host 测试
（`test_fifo`、`test_list`、`test_bitarithm`）。
