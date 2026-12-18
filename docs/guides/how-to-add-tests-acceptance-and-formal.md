# 新增单测、验收与形式化验证

适用：新增 C 单测、固件验收用例、CBMC harness、TLA+ trace 或 libFuzzer 目标。验证分层与既有覆盖清单见 [verification.md](verification.md)。验收框架说明见 [tests/acceptance/README.md](../../tests/acceptance/README.md)。

## 1. 单测归属与登记

测试目录按归属选择：

- 共享 domain、components、infra 行为放 `tests/unit/test_<name>.c`。
- IDIS target 专用行为放 `targets/metering/idis_single/tests/unit/test_<name>.c`。
- stategrid target 专用行为放 `targets/metering/stategrid_single/tests/unit/test_<name>.c`。

`tests/CMakeLists.txt` 用 `file(GLOB TEST_SOURCES CONFIGURE_DEPENDS ...)` 自动收集上述三个目录的 `*.c`，每个文件名生成同名 executable 与 CTest 项。文件名必须全局唯一。需要额外库或源文件时，在 `tests/CMakeLists.txt` 的对应 `if(name STREQUAL ...)` 中增加 `target_link_libraries` 或 `target_sources`。不要修改已有测试的链接条件来夹带新源。

每个新增 `.c` 都要登记到 `tools/module_test_owners.txt`，格式为 `module|path`。模块名取自 `modules/*/module.cmake`，产品名也可作为 owner。示例：

```text
nd-core|tests/unit/test_my_domain_rule.c
nd-profiles-idis|targets/metering/idis_single/tests/unit/test_my_idis_rule.c
```

`check_modules.py` 拒绝未登记、登记失效、单元源与 test owner 重叠。运行登记检查：

```sh
python3 tools/checks/check_modules.py
```

定向构建并运行新单测：

```sh
cmake -S tests -B build/ci-host -G Ninja
cmake --build build/ci-host --target test_my_domain_rule
ctest --test-dir build/ci-host -R '^test_my_domain_rule$' --output-on-failure
```

`host:strict` 与 sanitizer 检查由 `./ci.sh` 统一覆盖。本地收尾前运行完整 `./ci.sh`。

## 2. 固件验收用例

### IDIS 键值验收

从 host runner 输出生成新用例：

```sh
python3 tools/generators/new_acceptance_case.py \
  --id idis.battery-low \
  --description "low battery raises event" \
  --tags idis,power \
  --seconds 10 \
  --require event=12 \
  --restart-require event=12
```

生成器校验 `id` 格式 `product.behavior`，写入 `targets/metering/idis_single/tests/acceptance/test_<slug>.py`。`--require` 断言第一次运行输出，`--restart-require` 触发第二次运行并断言重启结果。生成的模块使用 `@case` 与 `require()`。

运行单个用例：

```sh
python3 tests/acceptance/run.py \
  --runner build/ci-host/idis_host_runner \
  --cases targets/metering/idis_single/tests/acceptance \
  --workdir build/acceptance/work/idis-manual \
  --evidence-dir build/acceptance/evidence/idis-manual \
  --select case:idis.battery-low
```

### stategrid 矩阵验收

stategrid 用例位于 `targets/metering/stategrid_single/tests/acceptance/test_*.py`，使用 `from cases import case` 与 `@case("ACC-...", ...)`。矩阵源在 `docs/firmware-acceptance-matrix.md`。`check_acceptance_matrix.py` 规则：

- `A` 行必须有同名 `@case`。
- `X` 行必须填写排除原因。`<ID>-BLOCKED` 只能指向 `X` 行。
- 无矩阵行的用例必须登记到 `tools/acceptance_matrix_exemptions.txt`，格式为 `<case-id> <reason>`。豁免过期会失败。
- 修改矩阵计数后运行 `python3 tools/checks/check_acceptance_matrix.py --update` 重写状态行、合计表和签收行。需要全部行已覆盖或排除时加 `--strict`。

校验矩阵：

```sh
python3 tools/checks/check_acceptance_matrix.py
python3 tools/checks/check_acceptance_matrix.py --strict
```

## 3. evidence 修订与提交顺序

`tools/checks/check_evidence_stale.py` 用 git 可见文件哈希校验两组证据：`adapters-rewrite` 与 `acceptance-matrix`。修改验收矩阵、`targets/**/tests/**` 或 `tests/acceptance/**` 会改变 `acceptance-matrix` 的输入摘要。

1. 先 `git add` 新增或修改的测试与矩阵文件，确保 `git ls-files` 能看到它们。
2. 打开 `tools/checks/check_evidence_stale.py`，递增受影响 id 的 `revision`。
3. 运行 `python3 tools/checks/check_evidence_stale.py --write` 更新 `tools/evidence_revisions.txt`。
4. 运行 `python3 tools/checks/check_evidence_stale.py`。预期 `evidence revisions ok (2 ids)`。输入改变但 revision 不变会报 `evidence stale`。revision 递增但输入未变会被 `--write` 拒绝。只改测试字节而保持 revision 时必须显式提供 `--reason "<why>"`。

## 4. 形式化与 Fuzz

### 新增纯 domain 模块的 CBMC harness

1. 新建 `formal/cbmc/<name>.c`，包含 domain 头文件，声明有界输入与 `__CPROVER_assert`。参考 `formal/cbmc/brownout_delta.c`。把 harness 登记到 `tools/module_test_owners.txt`，例如 `nd-core|formal/cbmc/my_rule.c`。
2. 在 `tools/check_formal.sh` 增加一条 `cbmc_check "<label>" <property_count> "$ROOT/formal/cbmc/<name>.c" "$ROOT/domains/<domain-path>/<source>.c" -I "$ROOT" --unwind <N> --unwinding-assertions --bounds-check --pointer-check --div-by-zero-check --signed-overflow-check --conversion-check || FAILED=1`。`<property_count>` 必须等于 CBMC 实际属性数，证明缩小会失败。
3. 在 `formal/cbmc/negative/cases.txt` 增加一行变异负例，格式为 `name@harness@source@mode@extras@cbmc-options@sed-mutation`。每个 `formal/cbmc/*.c` 必须至少有一条，负例的 control 必须通过，mutant 必须报 `VERIFICATION FAILED`。
4. 在 `docs/guides/verification.md` 记录 harness 行为与覆盖边界，并更新负例总数。`check_formal_docs.py` 会校验文档清单、负例计数和 `status.json` 的 `N/N mutation negatives`。如总数变化，同步 `tools/generate_status_report.py` 并重写 `status.json`。

运行：

```sh
FORMAL_JOBS=2 ./tools/check_formal.sh --strict
./tools/check_formal_negatives.sh --strict
python3 tools/checks/check_formal_docs.py
```

### 新增 TLA+ 模型与 trace 回放

1. 在 `formal/tla/` 添加 `<Model>.tla` 与 `<Model>.cfg`。需要回放时，在 `formal/tla/replay/` 添加 `<Model>Trace.tla`、`<Model>Trace.cfg` 和 C adapter `<model>_replay.c`。把 adapter 登记到 `tools/module_test_owners.txt`。
2. 在 `formal/tla/replay/replay.py` 的 `MODELS` 注册模块，在 `MUTANTS` 注册至少一个会注入真实 C 故障的变异。adapter 只打印生产 C 的观测值，判定由 `replay.py` 和 TLA+ trace 投影完成。
3. 在 `docs/guides/verification.md` 列出新 `.tla` 与 replay 资产，标注 `.cfg` 常量。运行：

```sh
TLA2TOOLS=<tla2tools.jar> FORMAL_JOBS=2 ./tools/check_formal.sh --strict
./tools/checks/check_tla_replay.sh --tla-jar=<tla2tools.jar>
```

### 新增 libFuzzer 目标

1. 新建 `tests/fuzz/fuzz_<name>.c`，实现 `int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)`，遵守输入长度边界。把文件登记到 `tools/module_test_owners.txt`。
2. 在 `tests/fuzz/build.sh` 增加 `build_target <name> <source...>`。在 `tests/fuzz/seeds/<name>.txt` 添加十六进制种子，一行一帧，`#` 开头为注释。在 `tools/checks/check_fuzz.sh` 的 `TARGETS` 变量加入 `<name>`。
3. 同步 `docs/guides/verification.md` 与 `status.json` 中的目标数量与说明。运行：

```sh
FUZZ_BUILD_DIR=<fuzz-build-dir> ./tools/checks/check_fuzz.sh --runs 1000
FUZZ_BUILD_DIR=<fuzz-build-dir> ./tools/checks/check_fuzz.sh --strict --runs 10000
```

`./ci.sh` 只在系统有 `clang` 时运行 `--runs 10` 的 smoke。缺少 clang 时普通模式输出 `SKIP (tool missing: clang with libFuzzer)` 并返回 0，`--strict` 会失败。GitHub workflow 运行 `--strict --runs 10000`。
