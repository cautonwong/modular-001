# IDIS 六 target 硬件矩阵

六个 target 是 104/105 乘 Ethernet/G3/GPRS。M-Bus 是扩展 M，可以装在任意 target 上，不增加 target 维度。

## 当前硬件基线

| 项 | 现状 | 位置 |
|---|---|---|
| SoC | v85xxp，Cortex-M0 | `infra/soc/v85xxp` |
| 当前 board | stategrid_meter 单相表 | `infra/boards/stategrid_single_phase` |
| 计量前端 | RN8209，单相 | `infra/boards/stategrid_single_phase` |
| 存储 | EEPROM 64 KB，SPI NOR MX25L3206E 4 MB | `infra/boards/stategrid_single_phase` |
| 安全 | ESAM | `targets/stategrid_meter/security`，`infra/security` |
| UART | 485、模块、红外、RN8209 | `infra/boards/stategrid_single_phase` |
| Ethernet | 无 MAC/PHY | 缺 |
| G3-PLC | 无 PLC modem | 缺 |
| GPRS | 无蜂窝 modem | 缺 |
| M-Bus wired | 无 M-Bus 收发器 | 缺 |
| M-Bus wireless | 无 sub-GHz 射频 | 缺 |

## 六个 target

| target | 设备 | medium | 计量前端 | 网络硬件 | 协议栈 | 状态 |
|---|---|---|---|---|---|---|
| `meter_electricity_idis_104_eth` | 104 单相 | Ethernet | RN8209 单相，可复用 | 需要外置 MAC/PHY 或 SPI Ethernet | lwIP | 硬件缺 |
| `meter_electricity_idis_104_g3` | 104 单相 | G3 | RN8209 单相，可复用 | 需要 G3 PLC modem，UART 或 SPI | 厂商 G3 6LoWPAN | 硬件缺 |
| `meter_electricity_idis_104_gprs` | 104 单相 | GPRS | RN8209 单相，可复用 | 需要蜂窝 modem，UART | PPP + modem | 硬件缺 |
| `meter_electricity_idis_105_eth` | 105 三相 | Ethernet | 需要三相计量前端和三相 board | 外置 MAC/PHY 或 SPI Ethernet | lwIP | 硬件和 board 都缺 |
| `meter_electricity_idis_105_g3` | 105 三相 | G3 | 需要三相计量前端和三相 board | G3 PLC modem | 厂商 G3 6LoWPAN | 硬件和 board 都缺 |
| `meter_electricity_idis_105_gprs` | 105 三相 | GPRS | 需要三相计量前端和三相 board | 蜂窝 modem | PPP + modem | 硬件和 board 都缺 |

## M-Bus 选项

| 选项 | 硬件 | 接口 | 协议 |
|---|---|---|---|
| wired M-Bus | M-Bus 收发器（例如 TSS721A 类） | UART，2400 E,8,1 | EN 13757-2，FT1.2 |
| wireless M-Bus | sub-GHz 收发器，C1/C2/T1/T2 | SPI 或 UART | EN 13757-4，FT3 |

M-Bus 可以单独启用 wired、wireless 或两者。它打开 `extensions` 的 M 位，按 `nd_idis_mbus_mode_t` 选择链路。M-Bus 不改变六个 target 的 medium 维度。

## 每个 target 的验收

1. 对象集按 target 编译期配置和类处理器分支决定，104/105 的 NA 对象不编译；GET 未支持 OBIS 返回 object undefined。
2. `nd_ip_port_t` 绑定对应协议栈，host 假栈和硬件回环都通过。
3. M-Bus 打开的 target 跑 wired 和 wireless 回环。
4. 掉电重启后，电能、告警、profile、帧计数器保持。
5. ARM Cortex-M0 编译和链接通过。
6. CTI 声明设备类型、medium、M-Bus 和扩展。

## 待确认

1. 104 Ethernet/G3/GPRS 的模块型号和接口。
2. 105 三相计量前端、三相 board 和三相校准。
3. 六个 target 的 RAM 预算，特别是 lwIP、G3 6LoWPAN 和 PPP。
4. M-Bus 收发器和无线模块型号。
