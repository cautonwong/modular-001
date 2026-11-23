# product-link 源例外审计（2026-11-23）

`python3 tools/check_product_component_usage.py` 报
`product link ok (3 firmware products, 14 source exceptions, 4 non-firmware products)`。
14 条全部是 IDIS 两个产品各 7 条。没有删除项，没有清单修正项。

## 前提复核

四个 `nd_dlms_*.c` 源共享同一证据：固件只在 `cosem/classes/nd_ic_association.h`
（两个 twin）include `nd_dlms_security.h`，不链接其源；其余只有测试编译并调用；
IDIS 固件只链 `src/nd_axdr.c`。

| # | 产品 | 源 | check 前提 | 复核证据 | 结论 |
|---:|---|---|---|---|---|
| 1 | idis | `components/core/types/bitarithm.c` | `test=tests/CMakeLists.txt` | IDIS 选择内只有 `bitarithm.c` 自己 include `bitarithm.h`；`tests/CMakeLists.txt:109` 为 `test_bitarithm.c` 编译它；IDIS 链接清单没有它 | justified |
| 2 | idis | `components/core/types/list.c` | `test=tests/CMakeLists.txt` | IDIS 选择内只有 `list.c` 自己 include `list.h`；`tests/CMakeLists.txt:111` 为 `test_list.c` 编译它；IDIS 链接清单没有它 | justified |
| 3 | idis | `components/core/types/rtc.c` | `unselected=application.adapters.dl698` | IDIS 选择内无调用者；未选的 `application/adapters/dl698` 里 `fr_698_frame.c:83`、`fr_axdr.c:90/110/120` 调用它；stategrid 另有调用者，它直接选中 `core.types` | justified |
| 4 | idis | `components/protocol/dlms/src/nd_dlms_apdu.c` | `test=tests/CMakeLists.txt` | 共享证据见上；`tests/CMakeLists.txt:62` 编译它 | justified |
| 5 | idis | `components/protocol/dlms/src/nd_dlms_assoc.c` | `test=tests/CMakeLists.txt` | 共享证据见上；`tests/CMakeLists.txt:63` 编译它 | justified |
| 6 | idis | `components/protocol/dlms/src/nd_dlms_security.c` | `test=tests/CMakeLists.txt` | 共享证据见上；`tests/CMakeLists.txt:64` 编译它 | justified |
| 7 | idis | `components/protocol/dlms/src/nd_dlms_server.c` | `test=tests/CMakeLists.txt` | 共享证据见上；`tests/CMakeLists.txt:61` 编译它 | justified |
| 8-14 | idis_freertos | 同上 7 条 | 同上 | 两个 IDIS 产品共享同一 source 选择，前提逐字相同 | justified |

## 为什么没有清零

清零需要产品级源选择（`product.yaml` 按组件列源）；这是新机制，为 14 条例外
引入它不符合最小改动，当前组件级选择加 per-product 例外是既有设计。组件级
`exclude` 不可行：IDIS 靠选中 `core.types` 和 `protocol.dlms` 拿到 `utils.c`、
`nd_axdr.c`，且 stategrid 也选中 `core.types`。

## 复现

```sh
python3 tools/check_product_component_usage.py
rg -n 'include .*bitarithm\.h' components domain application targets infra
rg -n 'include .*list\.h' components domain application targets infra
rg -n 'rtc_mktime|rtc_localtime' domain application components targets infra
rg -n 'nd_dlms_(apdu|assoc|security|server)' domain application components targets infra
```
