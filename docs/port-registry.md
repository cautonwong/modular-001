# 消费者端口台账（Port Registry）

本表登记 `domains/` 与 `components/` 共享层中全部消费者端口结构体（`*port_t` / `*ops_t`
中带函数指针成员的 `typedef struct`）。新增端口必须同步登记消费者、函数指针数与时限约束；
新端口函数指针数上限为 4，历史存量超过 4 的端口显式标注「历史存量」。

门禁：`tools/checks/check_port_registry.py`，CI 标签 `check:port-registry`。

| 端口类型 | 定义头文件 | 消费者 | 函数指针数 | 形态(1静态/>=2表/POD) | 时限约束 |
| --- | --- | --- | ---: | --- | --- |
| `nd_ai_npu_port_t` | `components/ai/runner/ai.h` | `components/ai/runner` | 2 | >=2表 | soft real-time inference submit/step |
| `nd_ai_power_port_t` | `components/ai/runner/ai.h` | `components/ai/runner` | 2 | >=2表 | soft real-time power gate |
| `nd_clock_port_t` | `components/profiles/idis_pack3/cosem/nd_clock_port.h` | `components/profiles/idis_pack3` | 2 | >=2表 | <= 2 ms clock query |
| `nd_measurement_port_t` | `components/profiles/idis_pack3/cosem/nd_measurement_port.h` | `components/profiles/idis_pack3` | 1 | 1静态 | <= 2 ms measurement read |
| `nd_freeze_data_port_t` | `components/profiles/stategrid_single/include/freeze_data_port.h` | `components/profiles/stategrid_single` | 5 | >=2表（历史存量 >4） | soft real-time freeze record |
| `nd_dl645_object_port_t` | `components/protocol/dl645/nd_dl645_object_port.h` | `components/protocol/dl645` | 8 | >=2表（历史存量 >4） | soft real-time protocol action |
| `nd_dl698_connect_security_port_t` | `components/protocol/dl698/nd_dl698_connect_security_port.h` | `components/protocol/dl698` | 3 | >=2表 | <= 2 ms connect/security check |
| `nd_dl698_esam_port_t` | `components/protocol/dl698/nd_dl698_esam_port.h` | `components/protocol/dl698` | 3 | >=2表 | bounded ESAM transaction |
| `nd_dl698_object_port_t` | `components/protocol/dl698/nd_dl698_object_port.h` | `components/protocol/dl698` | 8 | >=2表（历史存量 >4） | soft real-time object access |
| `nd_dl698_record_port_t` | `components/protocol/dl698/nd_dl698_record_port.h` | `components/protocol/dl698` | 2 | >=2表 | soft real-time record access |
| `nd_dl698_report_port_t` | `components/protocol/dl698/nd_dl698_report_port.h` | `components/protocol/dl698` | 8 | >=2表（历史存量 >4） | soft real-time report policy |
| `nd_dl698_security_port_t` | `components/protocol/dl698/nd_dl698_security_port.h` | `components/protocol/dl698` | 2 | >=2表 | bounded security request |
| `nd_crypto_port_t` | `components/protocol/dlms/include/nd_dlms_security.h` | `components/protocol/dlms` | 7 | >=2表（历史存量 >4） | bounded crypto operation |
| `nd_modbus_field_port_t` | `components/protocol/modbus/include/nd_modbus.h` | `components/protocol/modbus` | 2 | >=2表 | soft real-time field access |
| `nd_ip_port_t` | `components/services/ip/include/nd_ip_port.h` | `components/services/ip` | 4 | >=2表 | soft real-time IP frame I/O |
| `nd_mbus_port_t` | `components/services/mbus/mbus_client.h` | `components/services/mbus` | 3 | >=2表 | soft real-time M-Bus transaction |
| `nd_ota_verify_port_t` | `components/services/ota_verify/ota_verify.h` | `components/services/ota_verify` | 1 | 1静态 | cold-path OTA verification |
| `nd_push_port_t` | `components/services/push/push.h` | `components/services/push` | 1 | 1静态 | soft real-time push |
| `nd_block_ops_t` | `components/storage/engine/block.h` | `components/storage/engine` | 3 | >=2表 | background storage step |
| `nd_pulse_store_ops_t` | `components/storage/engine/pulse_store_ops.h` | `components/storage/engine` | 4 | >=2表 | background pulse store step |
| `nd_store_queue_port_t` | `components/storage/queue/nd_store_queue.h` | `components/storage/queue` | 4 | 1静态（单产品强绑定）/ >=2表 | background async storage step <= 200 us |
| `nd_sample_block_port_t` | `components/core/sample_block/nd_sample_block.h` | `components/core/sample_block` | 2 | >=2表 | hard real-time ISR block handoff (submit/take) |
