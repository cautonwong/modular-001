# 真机 5 步联调向导（Hardware Bring-up Wizard）

面向 1–3 天交付团队与 AI Agent 的可复制执行清单：从零硬件 Host 孪生到主干 tag 与 G5 HIL 留证。
所有命令路径均在仓库内真实存在；门禁参考 [docs/ARCHITECTURE-SPEC-v1.1.md](../ARCHITECTURE-SPEC-v1.1.md)
与 [docs/PROVED-NOT-PROVED.md](../PROVED-NOT-PROVED.md)。

## Step 1：零硬件 Host 孪生

在隔离分支/worktree 内生成骨架，不修改任何中心登记文件：

```sh
python3 tools/nd.py new domain sensor
python3 tools/nd.py new driver sensor/adc
python3 tools/nd.py new protocol demo_frame
python3 tools/nd.py new target demo/sensor_node --soc nxp/mcxn947 --rtos baremetal --domain domain.sensor
python3 tools/nd.py new board demo/sensor_node
```

最小 `<32 KiB` 示例参考 `examples/minimal_sensor_node/`，先跑通：

```sh
python3 tools/checks/check_minimal_example.py
python3 tools/checks/check_scaffold_kpi.py
python3 tools/generators/gen_catalog.py --write
```

Root 单测经 `ctest` 运行；新增驱动/协议时保持 `tests/unit/` 有 host 假总线用例，并登记到
`tools/module_test_owners.txt` 与 `tests/CMakeLists.txt`。

## Step 2：板级引脚与资源填表

把 SoC 外设 LL 留在 `infra/soc/<vendor>/<soc>/`，`board/` 只保留数据表，不复制
UART/SPI/IIC board 驱动副本：

```sh
python3 tools/nd.py new board demo/sensor_node
python3 tools/checks/check_board_duplicate_sources.py
python3 tools/checks/check_driver_contracts.py
python3 tools/checks/check_drivers.py --root .
```

填好 `targets/demo/sensor_node/board/board_pins.h` 与 `board_resources.h`（总线/DMA 占用），
任何同名 `board/*.c` 新增重复都会被 `check_board_duplicate_sources.py` 阻断。

## Step 3：配置求解与预算核对

`product.toml` 使用 `schema_version = 2`，不写手抄 `selection.order`；依赖闭包由求解器生成：

```sh
python3 tools/nd.py config explain demo/sensor_node --json
python3 tools/checks/check_product_toml_schema.py
python3 tools/product_manifest.py --check-all
python3 tools/nd.py check --affected --tier L0 --plan --json
python3 tools/nd.py check --affected --tier L0
```

核对 `budgets` 与 `tools/elf_budgets.toml` 的 ROM/RAM 基线、`storage_wear` 寿命，
先跑 L0 静态门禁，再按需要升到 `--tier L1`；预算只降不升，超账或松动即阻断。

## Step 4：进程外刷机与 RTT 首帧冒烟

工具只做进程外路由，不链接 GPL 代码；先干跑确认精确命令行与目标信息：

```sh
python3 tools/nd.py flash demo/sensor_node --dry-run --json
python3 tools/nd.py rtt demo/sensor_node --dry-run --json
python3 tools/nd.py flash demo/sensor_node --elf build/demo/sensor_node/sensor_node.elf --tool auto
python3 tools/nd.py rtt demo/sensor_node
```

缺少 `probe-rs`、`openocd`、`esptool` 或 UF2 挂载时会给出安装提示并返回非零退出码。
首帧冒烟必须覆盖：复位启动日志、看门狗喂狗、掉电/上电与 RTC 时间、RTT 首帧协议字节。

## Step 5：主干打 tag 与 G5 HIL 留证

先在主干合并，再打不可变发布 tag（法制冻结冻 tag 与证据包，不冻分支）：

```sh
python3 tools/nd.py release tag --line demo --product sensor_node --version 1.0.0 --dry-run
python3 tools/nd.py release tag --line demo --product sensor_node --version 1.0.0
python3 tools/checks/check_ci_registry.py
python3 tools/check_doc_evidence.py
```

同时更新 `docs/PROVED-NOT-PROVED.md` 与 `status.json` 的 G5 HIL 项（掉电保持、睡眠电流、
LSE/CSS、ESAM 时序、外设与计量台架校准共 6 项），未接台架必须保持 `pending_hil`，
不得宣称量产就绪；驱动与产品兼容矩阵以 `docs/catalog/drivers.md` 与
`docs/catalog/targets.md` 为准。
