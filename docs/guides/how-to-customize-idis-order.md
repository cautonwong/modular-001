# 定制 IDIS Pack3 订单对象表

IDIS Pack3 的对象、Profile 与参数表已改为直接维护的原生 C11 紧凑表，不依赖外部 `hx` 二进制、YAML schema 或代码生成器。本指南说明如何在保持持久化布局与 100 KiB 预算门禁的前提下定制订单对象。

## 1. 单一 OBIS 源

`components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h` 中的 `ND_IDIS_OBIS_LIST(X)` 是 245 个规范 OBIS 元组（symbol、A、B、C、D、E、F）的唯一来源：

```c
X(ND_OBIS_CLOCK, 0, 0, 1, 0, 0, 255)
```

该 X-宏展开为 `ND_OBIS_*` 常量对象；`nd_idis_obis_table.h` 再用 `ND_IDIS_OBIS_LIST(ND_IDIS_OBIS_KEY)` 生成排序查找表。消费类源码只引用 `ND_OBIS_*` 符号，不再各自复制 6 字节 LN。需要在 `static const` 初值中使用时，统一写成 `ND_OBIS_INIT(ND_OBIS_NAME)`，避免 LTO 常量处理导致 ROM 漂移。

## 2. 表文件与消费方

- `components/profiles/idis_pack3/mapper_idis/generated/nd_idis_obis_table.h`：OBIS 查找表，由 `nd_idis_ids.h` 的唯一列表派生。
- `components/profiles/idis_pack3/cosem/generated/`：7 个原生 C11 `static const` 表（Profile、register params/objects、data、script、COSEM port rules、association seeds）。
- `components/profiles/idis_pack3/cosem/classes/*.c` 与 `nd_idis_dlms.c`、`nd_idis_profiles.c`：按 `ND_OBIS_*` 引用对象，不保留第二份符号副本。
- `components/profiles/idis_pack3/cosem/generated/nd_idis_profile_table.inc` 内 `#define` 锁定 `layout_version = 4`、22 个 profile、96 个 capture 与结束偏移 `0x9B000`；C 单元测试与 17 条 IDIS 验收检查这些不变量。

## 3. 订单定制流程

1. 在 `ND_IDIS_OBIS_LIST(X)` 中新增、删除或调整 OBIS 行；保持 symbol 唯一、LN 为 6 字节。
2. 同步修改 `cosem/generated/*.inc` 中引用受影响对象的 Profile/参数/脚本/关联种子表。仅做订单顺序变更时不要改变既有对象的 Flash 偏移、`legacy_base_offset` 或 release marker。
3. 若改变顺序查找行为，更新合成订单夹具 `tests/fixtures/idis_order_overlay/`（`nd_idis_order_overlay_obis.h`、`overlay_check.c`）。CTest 的 `test_idis_order_overlay` 会用夹具 include 路径覆盖 `nd_idis_ids.h` 编译真实类源码，证明顺序调整不要求改类 `.c`。
4. 本地验证：

```sh
cmake -S tests -B build/ci-host -G Ninja
cmake --build build/ci-host --target idis_host_runner firmware_sim
ctest --test-dir build/ci-host -R 'profile|order|schema|idis' --output-on-failure
python3 tests/acceptance/run.py \
  --runner build/ci-host/idis_host_runner \
  --cases targets/metering/idis_single/tests/acceptance \
  --select tag:idis --workdir build/acceptance/work/idis-order
```

5. 运行 `./ci.sh` 与 `FORMAL_JOBS=2 tools/check_formal.sh --strict`；若 ELF ROM/栈变化，按 [排查并重钉 ROM/RAM/栈预算](how-to-update-budgets-and-status.md) 只向下收紧 `tools/elf_budgets.toml`、`product.toml` 与 `status.json`。

## 4. 持久化边界

只调整对象顺序、名称或查找表时，不改变既有 EEPROM/Flash 偏移与 172 B 旧能量记录。需要调整 Profile 布局、capture 列表容量或迁移 legacy 镜像时，必须遵循 [安全演进 Flash / EEPROM 持久化布局与掉电恢复](how-to-change-persistence-safely.md)，提升 `layout_version` 并同步持久化 golden 与 C 测试。
