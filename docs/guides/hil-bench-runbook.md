# HIL 台架操作手册（G5 六项真机台架）

本手册说明 `status.json` G5 六项 `pending_hil` 台架项的真机接线、仪器清单、
一键执行命令与证据包归档步骤。自动化台架套件在
`tests/hil/schema.py` 与 `tests/hil/run_hil_suite.py`，就绪门禁在
`tools/checks/check_hil_readiness.py`（CI 标签 `check:hil-readiness`）。

诚实红线：dry-run 只验证采集管线、解析器与抖动直方图统计，永远不能把
G5 任何一项从 `pending_hil` 改成 `pass`；只有真机台架产出
`"mode": "hardware"`、`"hw_backed": true` 且六项全部 `"verdict": "pass"`
的证据并在评审中归档后，才允许在后续评审变更中更新 `status.json` 与
`check_hil_readiness.py` 的诚实锚点。

## 1. 台架资产

| 资产 | 路径 | 作用 |
| --- | --- | --- |
| 证据 Schema | `tests/hil/schema.py` | 六项 G5 必需 ID、门槛比较、诚实红线、`summarize_jitter_histogram` |
| 台架套件入口 | `tests/hil/run_hil_suite.py` | `--mode dry-run` / `--mode hardware` / `--verify-evidence` |
| 抖动直方图组件 | `components/core/rt_timing/nd_jitter_hist.{h,c}` | 8 桶整数直方图，闭合 C59 发布门软件部分 |
| 就绪门禁 | `tools/checks/check_hil_readiness.py` | 每次运行内置正反例自查与 `status.json` 1:1 对齐 |

## 2. 六项台架接线、仪器与门槛

| G5 ID | status.json 条目 | 仪器 | 接线要点 | 指标与门槛 |
| --- | --- | --- | --- | --- |
| `brownout_holdup` | brownout hold-up ms | 程控电源、示波器 | 示波器接 VDD 与 MCU 复位脚，掉电触发点对齐紧急保存起始 | `holdup_ms >= 20`，`save_ms <= 10`（保持窗 50%） |
| `sleep_current_ua` | sleep µA | 微安级源表、GPIO 探头 | 源表串入 VDD，主循环进入深睡后触发唤醒脚 | `sleep_ua <= 5`，`wake_ms <= 1` |
| `lse_css_failover` | LSE/CSS clock failover | 32.768 kHz 晶振短接工装、串口或 RTT 事件日志 | 短接晶振两端，日志采集 `EVT_CLOCK_FAULT` | `failover_ms <= 1`，`clock_fault_events >= 1` |
| `esam_hw_timing` | ESAM silicon timing | 真片 ESAM、逻辑分析仪 | 分析仪接 SPI CS/SCK，真片挂台架 SPI 总线 | `apdu_roundtrip_ms <= 200`，`timeout_detect_ms <= 50` |
| `mcu_periph_dwt_wcet` | STM32U5/MCXN947 silicon peripherals | STM32U5 与 MCXN947 板、SWD 探针 | 探针开 DWT `CYCCNT`（M33）或 `mcycle`（RV32），采集循环周期与关中断临界区样本 | `wcet_p99_us <= 250`，`crit_section_max_us <= 40`，抖动直方图 `max_us`/`p99_us` 不超 250 us |
| `metrology_calibration` | metrology bench calibration | 计量台架、172 B EEPROM 工装 | 台架误差带测量，EEPROM 断电重插比对 | `max_error_pct <= 0.5`，`eeprom_mismatch_bytes == 0` |

门槛定义在 `tests/hil/schema.py` 的 `G5_ITEMS`，证据里自报的 `limit`
必须与固定门槛完全一致，不接受现场放宽。

## 3. Dry-Run 一键自检（无硬件）

dry-run 使用 `tests/sim/store_timing_model.c` 的 5/3/200 ms 器件时序常量
与确定性激励跑通六项采集管线、解析器、抖动直方图统计与 JSON 输出。

```sh
python3 tests/hil/run_hil_suite.py --mode dry-run --output build/hil-evidence/dry-run.json
python3 tests/hil/run_hil_suite.py --verify-evidence build/hil-evidence/dry-run.json
python3 tools/checks/check_hil_readiness.py
```

每条 dry-run 记录显式带 `"mode": "dry_run"` 与 `"hw_backed": false`，
`verdict` 只能是 `dry_run_ok` 或 `pending_hil`。把它改成 `pass`、删掉
六项中的任意一项、或把超预算抖动标 `pass`，`--verify-evidence` 与就绪门禁
都会拒绝。

## 4. 硬件模式配置与执行

硬件模式必须提供 `bench.toml`，缺文件、缺 `[bench]` 字段或六项任一
`[hooks]` 命令时 fail-closed 退出码 2，并列出每项所需仪器，绝不产出伪造
通过结果。

```toml
[bench]
hardware_id = "stm32u5+mcxn947-bench-1"
transport = "serial"            # serial | rtt | probe
instruments = ["scpi-psu-1", "scope-1", "source-meter-1", "esam-fixture-1", "swd-probe-1", "meter-bench-1"]
hook_timeout_s = 600

[hooks]
brownout_holdup = "python3 bench/hooks/brownout_holdup.py --port <serial-port>"
sleep_current_ua = "python3 bench/hooks/sleep_current_ua.py"
lse_css_failover = "python3 bench/hooks/lse_css_failover.py"
esam_hw_timing = "python3 bench/hooks/esam_hw_timing.py"
mcu_periph_dwt_wcet = "python3 bench/hooks/mcu_periph_dwt_wcet.py"
metrology_calibration = "python3 bench/hooks/metrology_calibration.py"
```

每个 hook 退出码 0 并在标准输出打印一个 JSON 对象：

* 通用字段：`{"measured": {"<指标>": <数值>, ...}}`，键集合必须与
  `G5_ITEMS` 中该 ID 的 `metrics` 完全一致；
* `mcu_periph_dwt_wcet` 额外必须返回 `"samples_us": [...]`，套件用
  `summarize_jitter_histogram` 按 250 us 预算生成 `jitter_histogram` 证据。

一键执行与独立复核：

```sh
python3 tests/hil/run_hil_suite.py --mode hardware --config bench.toml \
  --output build/hil-evidence/hardware-$(git rev-parse --short HEAD).json
python3 tests/hil/run_hil_suite.py --verify-evidence build/hil-evidence/hardware-<sha>.json
```

套件按 `G5_ITEMS` 固定门槛逐项比较：任何指标超限时该记录必判 `fail`，
只要有一项不为 `pass`，硬件模式退出码为 1，但证据文件仍会写出供排查。

## 5. 证据包归档与签收

1. 归档目录按提交号与日期组织：`build/hil-evidence/<date>-<short-sha>/`，
   内含 `evidence.json`、`bench.toml`（不含凭据）与逻辑分析仪/示波器原始
   导出；
2. `--verify-evidence` 必须退出 0，输出 `hardware_pass=True` 与六项
   `pass`；
3. 把证据包放到评审附件并在变更说明中列出 `commit_sha`、`hardware_id`
   与六项实测值；
4. 六项全部真机通过前，`status.json` 的 G5 gate 与六个 sub_item 必须保持
   `pending_hil`，`check_hil_readiness.py` 会拒绝提前改成 `pass`；
5. 关闭 G5 的评审变更必须同时：更新 `status.json`、附上硬件证据包、
   更新 `docs/PROVED-NOT-PROVED.md` 的未证明栏、并同步调整
   `check_hil_readiness.py` 的诚实锚点，避免门禁与状态脱节。

## 6. 失败与异常处理

* hook 超时、非零退出或输出非 JSON：套件报错退出 2，不写入证据；
* 指标超限：记录 `verdict: "fail"`，硬件模式退出 1，证据保留；
* 证据被手工改过 `limit` 或 `verdict`：`--verify-evidence` 逐条列出错误并
  退出 1；
* 抖动直方图 `max_us` 或 `p99_us` 超过 250 us：直方图 `verdict` 必为
  `fail`，对应记录不得为 `pass`。
