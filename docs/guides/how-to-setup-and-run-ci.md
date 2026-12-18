# 搭建本地环境并运行 CI

适用：需要在本地复现 `./ci.sh` 门禁，或只跑一条共享检查 lane。门禁总览见 [product-platform-extension.md](product-platform-extension.md) 第 15 节，验证分层见 [verification.md](verification.md)。

## 1. 安装参考工具链

1. 使用 Ubuntu 22.04 参考环境，安装编译器和构建工具。

   ```sh
   sudo apt-get update
   sudo apt-get install -y ninja-build gcc ccache \
     gcc-riscv64-unknown-elf binutils-riscv64-unknown-elf clang
   ```

   `clang` 供 libFuzzer 使用。参考 CI 的 fuzz 任务使用 clang 14。
2. 安装 workflow 固定版本的 Python 工具。

   ```sh
   python3 -m pip install --user cmake==4.2.1 west==1.5.0 \
     pyelftools==0.33 anytree==2.13.0 intelhex==2.3.0 ply==3.11 \
     pykwalify==1.8.0 ruamel.yaml==0.19.1 jsonschema==4.26.0
   ```

   `pyelftools`、`west` 及其它包是 Zephyr/west 构建依赖。使用离线 wheel 目录时，追加 `--no-index --find-links <wheel-dir>`。
3. 安装 Zephyr SDK 1.0.1 的 `arm-zephyr-eabi` GCC 14.3.0。把该目录的 `arm-zephyr-eabi-*` 链接成 PATH 中的 `arm-none-eabi-*` 命令。

   ```sh
   cmake --version | grep -F 'cmake version 4.2.1'
   arm-none-eabi-gcc --version | grep -F '14.3.0'
   ```

   参考环境是 gcc 11.4，CMake 4.2.1，Zephyr SDK 1.0.1 GCC 14.3.0。换工具链会改变 ROM/RAM 基线。
4. 校验 `hx` pin。`tools/hx_release.txt` 记录 version、eureka commit、rustc 和 sha256，二进制在 `.local/linux-x86_64/bin/hx`。

   ```sh
   bash tools/checks/bootstrap_hx.sh --check
   bash tools/checks/bootstrap_hx.sh --self-check
   ```

   缺失或不匹配时，从同一 eureka commit 重新构建并安装。

   ```sh
   bash tools/checks/bootstrap_hx.sh --build <eureka-dir>
   ```

   只有明确更新 pin 时才传 `--repin`。普通 CI 只调用 `--check`。

## 2. 设置 RTOS 与 Zephyr 内核路径

`tools/ci_matrix.py` 在未设置环境变量时尝试从工作树兄弟目录解析内核。跨机器复现时显式设置这些变量。

```sh
export FREERTOS_KERNEL_DIR=$PWD/infra/third_party/freertos/FreeRTOS-KernelV11.3.3
export THREADX_KERNEL_DIR=<threadx-6.4.3>
export RTTHREAD_KERNEL_DIR=<rt-thread-5.1.0>
export UCOS3_KERNEL_DIR=<uC-OS3-3.08.02>
export ZEPHYR_KERNEL_DIR=<zephyr-ws>
export ZEPHYR_TOOLCHAIN_VARIANT=cross-compile
export CROSS_COMPILE=<arm-zephyr-eabi-prefix>
export HFP_REQUIRE_THREADX=ON
export HFP_REQUIRE_ALL_RTOS=ON
```

- 确认 `ZEPHYR_KERNEL_DIR/.west/config` 存在，且目录包含 `zephyr-4.3.0` 和 `modules/hal`。
- 确认 `python3 -c 'import west, elftools'` 成功。使用独立 Python 环境时，把该环境的 site-packages 加入 `PYTHONPATH`。
- `FREERTOS_KERNEL_DIR` 未设置时默认使用仓库内 `infra/third_party/freertos/FreeRTOS-KernelV11.3.3`。

## 3. 运行全量门禁

需要完整门禁结果时，运行统一入口。

```sh
./ci.sh
```

`./ci.sh` 获取 `.ci.lock`，执行 `bootstrap_hx.sh --check`，再运行 host 四层测试、共享检查、各 target 构建与验收、ELF 预算、`status.json` 校验、product link 与 Renode parity。成功末尾打印 `== all targets ok ==`。

`tools/ci_matrix.py` 只接受 `--root` 与 `--self-check`。它没有单 lane 命令行参数。`./ci.sh` 就是全量入口。`python3 tools/ci_matrix.py --self-check` 只验证 CI 锁互斥。

## 4. 单 lane 速查

全量运行耗时较长。定向修改后，直接执行对应命令。

| 场景 | 命令 |
| --- | --- |
| hx pin | `bash tools/checks/bootstrap_hx.sh --check` |
| hx schema 自检 | `.local/linux-x86_64/bin/hx schema self-check` |
| 冻结边界与可变全局 | `python3 tools/checks/check_domain_target_drift.py` |
| board 受控复制 | `python3 tools/checks/check_board_contract_drift.py` |
| 可变全局独立检查 | `python3 tools/checks/check_mutable_globals.py` |
| 文档证据与链接 | `python3 tools/check_doc_evidence.py` |
| 验收矩阵 | `python3 tools/checks/check_acceptance_matrix.py` |
| evidence 修订 | `python3 tools/checks/check_evidence_stale.py` |
| CI lane 注册 | `python3 tools/checks/check_ci_registry.py` |
| host 单测 | `cmake -S tests -B build/ci-host -G Ninja` 后执行 `cmake --build build/ci-host` 与 `ctest --test-dir build/ci-host -j 4 --output-on-failure` |
| 单映像 ELF 预算 | `python3 tools/check_elf_budgets.py --build-root build --only stategrid_gnu_linkcheck` |
| 状态清单 | `python3 tools/generate_status_report.py --verify` |
| 形式化 | `FORMAL_JOBS=2 ./tools/check_formal.sh --strict` |
| 形式化负例 | `./tools/check_formal_negatives.sh --strict` |
| Fuzz | `./tools/checks/check_fuzz.sh --runs 1000` |

`--only` 需要已有构建产物。首次运行先执行 `./ci.sh`。单个检查器不替代全量门禁。`tools/ci_matrix.py` 的 lane 命令不得带 `--self-check`，`check_ci_registry.py` 会拒绝它，检查器自检已在正常运行内嵌执行。

## 5. 常见报错排查

| 输出 | 原因与处理 |
| --- | --- |
| `bootstrap_hx: missing ...` 或 `binary sha256 ... != manifest ...` | 二进制缺失或被改动。运行 `bash tools/checks/bootstrap_hx.sh --check`，用 `--build <eureka-dir>` 重建，不要手改 `tools/hx_release.txt` |
| `ci: another ci.sh is already running ...` | 同一工作树已有 CI 或 formal 进程。等待结束，或换工作树 |
| `formal: another ci.sh or check_formal.sh is running ...` | `.ci.lock` 被占用。等待占用进程退出 |
| `ThreadX 6.4.3 kernel not found ...` 或 RTOS kernel missing | 内核目录未设置或路径错误。设置第 2 节变量，检查 `THREADX_KERNEL_DIR/common/src` 与 `RTTHREAD_KERNEL_DIR/src/thread.c` |
| `... .su files have no sibling .ci` | 目标构建缺少 `-fcallgraph-info` 侧车。ccache 命中会丢 `.ci`。清理该构建目录后重配，不要对 target 构建启用 ccache |
| `ROM ... > limit ... + tolerance ... by ... B` 或 `RAM+stack ... > ceiling` | 预算越界。按 [how-to-update-budgets-and-status.md](how-to-update-budgets-and-status.md) 排查与重钉 |
| `status.json was not written from this ELF budget file` | 预算 JSON 与 `status.json` 不一致。重新生成预算 JSON 并执行 `--write` |
| `broken internal link` 或 `design and plan records must cite ...` | 文档含临时或仓外路径或坏链接。改用仓库相对链接与 `<placeholder>` |
| `check:board-contract-drift` 报告 `unregistered intentional diff` 或 `contract value drift` | 两 target board 契约不一致。按 [how-to-maintain-stategrid-within-frozen-boundary.md](how-to-maintain-stategrid-within-frozen-boundary.md) 第 4 节处理 |
| `check_ci_registry` 拒绝 `--self-check` | CI lane 不得带 `--self-check`。检查器已在正常运行内嵌自检 |

## 6. 提交前复核

```sh
./ci.sh
python3 tools/check_doc_evidence.py
python3 tools/checks/check_ci_registry.py
```

保留本地提交，不要 push。临时构建目录在收尾前清理。
