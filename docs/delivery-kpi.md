# 交付 KPI 与诚实三档记录（C69 / C86 / C87 / C90）

门禁：`tools/checks/check_delivery_kpi.py`，CI 标签 `check:delivery-kpi`。
口径：本记录只写仓库脚本可复现的事实。host 构建、交叉编译 ELF 预算与自动发现
门禁不等于真机实测；`status.json` 的 G5 六项台架在真机实测证据归档前保持
`pending_hil`。

## 1. 三档交付口径

| 档位 | 适用范围 | 目标口径 | 证据入口 |
| --- | --- | --- | --- |
| Tier 1 | 产品配置 / 客户 overlay 改动（零共享 C 改动） | `< 1 day` | `tools/checks/check_customer_overlay.py`（受控纯 C overlay 边界与夹具）、`tools/lib/affected.py`（只派发受影响 target） |
| Tier 2 | 新 board / 新驱动接入 | `< 3 days` | `tools/nd.py new board/driver` 脚手架、`tools/checks/check_driver_contracts.py` 11/11 驱动契约 |
| Tier 3 | 新行业 / 新 SoC 产品线 | 多波次（> 3 days），每波以交叉编译 ELF 预算与 host 单测签收 | 第 2 节 `bldc_pump` 与 `env_monitor` 实测演练 |

## 2. 新产品线实测演练记录

### 2.1 `bldc_pump`（第 4 条产品线，NXP MCXN947 Cortex-M33 裸机）

- 目标：`targets/drive/bldc_pump`，`product.toml` v2 自动发现，0 中心白名单修改；
- host ASan/UBSan 单测：`test_target_bldc_pump` 通过；
- 交叉编译 ELF：`bldc_pump_baremetal` 实测 ROM 6,356 B，静态 RAM 2,080 B，
  最坏栈 512 B，RAM+stack 2,592 B（7.9%），间接调用 3；
- 证据边界：host 孪生与交叉编译签收；真机功率级台架为 `HIL-PENDING`
  （`status.json` G5 `pending_hil`）。

### 2.2 `env_monitor`（第 5 条产品线，ST STM32U5 Cortex-M33 裸机）

- 目标：`targets/sensor/env_monitor`，`product.toml` v2 自动发现，0 中心白名单修改；
- 自动发现模块：`modules/nd-domain-sensor/module.cmake`（`domain.sensor` 与
  `profiles.env_modbus`，无中心白名单改动）；
- host ASan/UBSan 单测：`test_target_env_monitor` 通过；
- 交叉编译 ELF：`env_monitor_baremetal` 实测 ROM 7,348 B，静态 RAM 2,612 B，
  最坏栈 440 B，RAM+stack 3,052 B（9.3%），间接调用 7，0 递归边；
- 证据边界：host 孪生与交叉编译签收；ADS1115/SSD1306 物理总线台架为
  `HIL-PENDING`（`status.json` G5 `pending_hil`）。

## 3. 诚实分档边界（Proved / Not Proved）

- 已证明（可复现）：8 个产品 v2 配方、5 条产品线自动发现（`metering`、
  `energy_control`、`edge_ai`、`drive`、`sensor`）、C86 无分支工具箱
  （受影响 CI、tag 证据、overlay 边界、分支策略、`nd new` 脚手架）、两条新
  产品线交叉编译 ELF 预算与 host 单测。
- 未证明：G5 六项真机台架指标仍为 `pending_hil`（`status.json`）；夜间构建、
  完整验收计时与 3 天挑战计时尚无墙钟实测记录，因此不宣称“3 天交付”已实测
  达成。
- 在 `status.json` G5 不是 `pass` 时，任何宣称硬件 HIL 完成的写法都会被
  `check_delivery_kpi.py` 拒绝。
