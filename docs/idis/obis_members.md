# IDIS P3 OBIS 成员矩阵

共 362 个 OBIS，1979 条属性/方法行。


## 0-0:1.0.0.255 IC 8 Clock

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | common.clock | RTC(infra/board) -> domain/common/calendar -> target clock port -> target cosem clock -> dlms GET/SET; EEPROM backup | 104/105 |  |  |
| attribute | 2 | time | octet_string[12] | -- | Set | Get,Set | 6a | common.clock | RTC(infra/board) -> domain/common/calendar -> target clock port -> target cosem clock -> dlms GET/SET; EEPROM backup | 104/105 |  |  |
| attribute | 3 | time_zone | long | -- | Set | Get,Set | 6a | common.clock | RTC(infra/board) -> domain/common/calendar -> target clock port -> target cosem clock -> dlms GET/SET; EEPROM backup | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | common.clock | RTC(infra/board) -> domain/common/calendar -> target clock port -> target cosem clock -> dlms GET/SET; EEPROM backup | 104/105 |  |  |
| attribute | 5 | daylights_savings_begin | octet_string[12] | -- | Set | Get,Set | 6a | common.clock | RTC(infra/board) -> domain/common/calendar -> target clock port -> target cosem clock -> dlms GET/SET; EEPROM backup | 104/105 |  |  |
| attribute | 6 | daylights_savings_end | octet_string[12] | -- | Set | Get,Set | 6a | common.clock | RTC(infra/board) -> domain/common/calendar -> target clock port -> target cosem clock -> dlms GET/SET; EEPROM backup | 104/105 |  |  |
| attribute | 7 | daylights_savings_deviation | integer | -- | Set | Get,Set | 6a | common.clock | RTC(infra/board) -> domain/common/calendar -> target clock port -> target cosem clock -> dlms GET/SET; EEPROM backup | 104/105 |  |  |
| attribute | 8 | daylights_savings_enabled | boolean | -- | Set | Get,Set | 6a | common.clock | RTC(infra/board) -> domain/common/calendar -> target clock port -> target cosem clock -> dlms GET/SET; EEPROM backup | 104/105 |  |  |
| attribute | 9 | clock_base | enum | -- | -- | Get | 6a | common.clock | RTC(infra/board) -> domain/common/calendar -> target clock port -> target cosem clock -> dlms GET/SET; EEPROM backup | 104/105 |  |  |

## 0-0:10.0.1.255 IC 9 Predefined Scripts - MDI reset / end of billing period

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | tariff | target cosem script table -> script engine -> target tariff/register methods -> domain/tariff | 104/105 |  |  |
| attribute | 2 | scripts | scripts | -- | -- | Get | 6a | tariff | target cosem script table -> script engine -> target tariff/register methods -> domain/tariff | 104/105 |  |  |
| method | 1 | execute | long_unsigned | -- | -- | Action | 6a | tariff | target cosem script table -> script engine -> target tariff/register methods -> domain/tariff; execute -> script engine -> target object method -> owning domain | 104/105 |  |  |

## 0-0:10.0.100.255 IC 9 Tariffication script table

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | tariff | target cosem script table -> script engine -> target tariff/register methods -> domain/tariff | 104/105 |  |  |
| attribute | 2 | scripts | scripts | -- | -- | Get,Set | 6a | tariff | target cosem script table -> script engine -> target tariff/register methods -> domain/tariff | 104/105 |  |  |
| method | 1 | execute | long_unsigned | -- | -- | Action | 6a | tariff | target cosem script table -> script engine -> target tariff/register methods -> domain/tariff; execute -> script engine -> target object method -> owning domain | 104/105 |  |  |

## 0-0:10.0.103.255 IC 9 Load Mgmt script table

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 2 | scripts | array[4..*](script9) | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| method | 1 | execute | long_unsigned | -- | -- | -- | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control; execute -> script engine -> target object method -> owning domain | 104/105 |  |  |

## 0-0:10.0.106.255 IC 9 Disconnector script table

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 2 | scripts | array[4](script9) | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| method | 1 | execute | long_unsigned | -- | -- | -- | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control; execute -> script engine -> target object method -> owning domain | 104/105 |  |  |

## 0-0:10.0.107.255 IC 9 Predefined Scripts - Image activation

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 2 | scripts | scripts | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| method | 1 | execute | long_unsigned | -- | -- | Action | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging; execute -> script engine -> target object method -> owning domain | 104/105 |  |  |

## 0-0:10.0.108.255 IC 9 Push script table

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | scripts | array[6..*](script9) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| method | 1 | execute | long_unsigned | -- | -- | Action | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net; execute -> script engine -> target object method -> owning domain | 104/105 |  |  |

## 0-0:10.0.111.255 IC 9,19 IDIS function control script table

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.function | function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status | 104/105 |  |  |
| attribute | 2 | scripts | array[8](script9) | -- | -- | Get | 6c | protocol.function | function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status | 104/105 |  |  |
| method | 1 | execute | long_unsigned | -- | -- | -- | 6c | protocol.function | function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status; execute -> script engine -> target object method -> owning domain | 104/105 |  |  |

## 0-0:11.0.0.255 IC 11 Special Days Table

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 2 | entries | array[0..30] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |

## 0-0:11.0.1.255 IC 11 Disconnect Control Special Days Table

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 2 | entries | array[0..30] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |

## 0-0:11.0.2.255 IC 11 Load Mgmt Special Days Table

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 2 | entries | array[0..30] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |

## 0-0:13.0.0.255 IC 20 Activity Calendar

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 2 | calendar_name_active | octet_string[0..8] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 3 | season_profile_active | array[0..*] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 4 | week_profile_table_active | array[0..*] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 5 | day_profile_table_active | array[0..*] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 6 | calendar_name_passive | octet_string[0..8] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 7 | season_profile_passive | array[0..*] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 8 | week_profile_table_passive | array[0..*] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 9 | day_profile_table_passive | array[0..*] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 10 | activate_passive_calendar_time | octet_string[12] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| method | 1 | activate_passive_calendar | integer | -- | Action | Action | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |

## 0-0:13.0.1.255 IC 20 Disconnect Control Activity Calendar

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 2 | calendar_name_active | octet_string[0..8] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 3 | season_profile_active | array[0..*] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 4 | week_profile_table_active | array[0..*] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 5 | day_profile_table_active | array[0..*] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 6 | calendar_name_passive | octet_string[0..8] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 7 | season_profile_passive | array[0..*] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 8 | week_profile_table_passive | array[0..*] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 9 | day_profile_table_passive | array[0..*] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 10 | activate_passive_calendar_time | octet_string[12] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| method | 1 | activate_passive_calendar | integer | -- | Action | Action | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |

## 0-0:13.0.2.255 IC 20 Load Mgmt Activity Calendar

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 2 | calendar_name_active | octet_string[0..8] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 3 | season_profile_active | array[0..*] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 4 | week_profile_table_active | array[0..*] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 5 | day_profile_table_active | array[0..*] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 6 | calendar_name_passive | octet_string[0..8] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 7 | season_profile_passive | array[0..*] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 8 | week_profile_table_passive | array[0..*] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 9 | day_profile_table_passive | array[0..*] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 10 | activate_passive_calendar_time | octet_string[12] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| method | 1 | activate_passive_calendar | integer | -- | Action | Action | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |

## 0-0:14.0.1.255 IC 6 Register activation - Energy

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 2 | register_assignment | array[32..*](register_assignment_item) | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 3 | mask_list | array[0..*] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 4 | active_mask | octet_string[0..8] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |

## 0-0:14.0.2.255 IC 6 Register activation - Maximum Demand

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 2 | register_assignment | array[16..*](register_assignment_item) | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 3 | mask_list | array[0..*] | -- | Set | Get,Set | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |
| attribute | 4 | active_mask | octet_string[0..8] | -- | -- | Get | 6a | tariff | EEPROM parameter_store -> domain/tariff -> target tariff_lookup -> application/metering -> target cosem calendar/activation -> dlms | 104/105 |  |  |

## 0-0:15.0.0.255 IC 22 End of billing period 1 scheduler

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | freeze | domain/freeze scheduler -> target billing trigger -> target profile billing buffer | 104/105 |  |  |
| attribute | 2 | executed_script | script22 | -- | -- | Get | 6a | freeze | domain/freeze scheduler -> target billing trigger -> target profile billing buffer | 104/105 |  |  |
| attribute | 3 | type | enum | -- | -- | Get,Set | 6a | freeze | domain/freeze scheduler -> target billing trigger -> target profile billing buffer | 104/105 |  |  |
| attribute | 4 | execution_time | array[0..1](execution_time_date) | -- | -- | Get,Set | 6a | freeze | domain/freeze scheduler -> target billing trigger -> target profile billing buffer | 104/105 |  |  |

## 0-0:15.0.1.255 IC 22 Disconnect control scheduler

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 2 | executed_script | script22 | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 3 | type | enum | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 4 | execution_time | array[0..1](execution_time_date) | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |

## 0-0:15.0.2.255 IC 22 Image transfer activation scheduler

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 2 | executed_script | script22 | -- | -- | Get,Set | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 3 | type | enum | -- | -- | Get,Set | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 4 | execution_time | array[0..1](execution_time_date) | -- | -- | Get,Set | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |

## 0-0:15.0.7.255 IC 22 IDIS function control scheduler

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.function | function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status | 104/105 |  |  |
| attribute | 2 | executed_script | script22 | -- | -- | Get,Set | 6c | protocol.function | function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status | 104/105 |  |  |
| attribute | 3 | type | enum | -- | -- | Get,Set | 6c | protocol.function | function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status | 104/105 |  |  |
| attribute | 4 | execution_time | array[0..1](execution_time_date) | -- | -- | Get,Set | 6c | protocol.function | function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status | 104/105 |  |  |

## 0-0:16.1.0.255 IC 21 Alarm Monitor 1 / Alarm monitor 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | thresholds | array[1](double_long_unsigned) | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 3 | monitored_value | value_definition | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 4 | actions | array[1](action_set) | -- | -- | Get,Set | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:16.1.1.255 IC 21 Alarm Monitor 2 / Alarm monitor 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | thresholds | array[1](double_long_unsigned) | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 3 | monitored_value | value_definition | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 4 | actions | array[1](action_set) | -- | -- | Get,Set | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:17.0.0.255 IC 71 Limiter

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 2 | monitored_value | value_definition | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 3 | threshold_active | threshold | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 4 | threshold_normal | threshold | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 5 | treshold_emergency | threshold | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 6 | min_over_threshold_duration | double_long_unsigned | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 7 | min_under_threshold_duration | double_long_unsigned | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 8 | emergency_profile | emergency_profile_type | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 9 | emergency_profile_group_id_list | array | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 10 | emergency_profile_active | boolean | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 11 | actions | action_set | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |

## 0-0:2.0.0.255 IC 27 Modem configuration

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 2 | comm_speed | enum | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 3 | initialization_string | array | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 4 | modem_profile | array | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |

## 0-0:2.1.0.255 IC 29 Auto connect

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 2 | mode | enum | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 3 | repetitions | unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 4 | repetition_delay | long_unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 5 | calling_window | array[0..*](window_element) | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 6 | destination_list | array[0..*] | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| method | 1 | connect | integer | -- | -- | Action | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS; action -> nd_ip_port connect | 104/105 |  |  |

## 0-0:2.2.0.255 IC 28 Auto answer

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 2 | mode | enum | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 3 | listening_window | array[0..*] | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 4 | status | enum | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 5 | number_of_calls | unsigned | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 6 | number_of_rings | nr_rings_type | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 7 | list_of_allowed_callers | array[0..*](list_of_allowed_callers_element) | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |

## 0-0:2.2.1.255 IC 29 Auto connect (IP profile 8.3 typo)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7 | network | IP profile 8.3 typo; use auto connect 0-0:2.1.0.255 -> nd_ip_port | 104/105 |  |  |
| attribute | 2 | mode | enum | -- | -- | Get,Set | 7 | network | IP profile 8.3 typo; use auto connect 0-0:2.1.0.255 -> nd_ip_port | 104/105 |  |  |
| attribute | 3 | repetitions | unsigned | -- | -- | Get,Set | 7 | network | IP profile 8.3 typo; use auto connect 0-0:2.1.0.255 -> nd_ip_port | 104/105 |  |  |
| attribute | 4 | repetition_delay | long_unsigned | -- | -- | Get,Set | 7 | network | IP profile 8.3 typo; use auto connect 0-0:2.1.0.255 -> nd_ip_port | 104/105 |  |  |
| attribute | 5 | calling_window | array[0..*](window_element) | -- | -- | Get,Set | 7 | network | IP profile 8.3 typo; use auto connect 0-0:2.1.0.255 -> nd_ip_port | 104/105 |  |  |
| attribute | 6 | destination_list | array[0..*] | -- | -- | Get,Set | 7 | network | IP profile 8.3 typo; use auto connect 0-0:2.1.0.255 -> nd_ip_port | 104/105 |  |  |
| method | 1 | connect | integer | -- | -- | Action | 7 | network | IP profile 8.3 typo; use auto connect 0-0:2.1.0.255 -> nd_ip_port; action -> nd_ip_port connect | 104/105 |  |  |

## 0-0:20.0.0.255 IC 19 IEC local port setup - IEC Optical port

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 2 | default_mode | enum | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 3 | default_baud | enum | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 4 | prop_baud | enum | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 5 | response_time | enum | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 6 | device_addr | octet_string | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 7 | pass_p1 | octet_string | -- | Set | Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 8 | pass_p2 | octet_string | -- | Set | Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 9 | pass_p3 | octet_string | -- | Set | Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |

## 0-0:21.0.1.255 IC 7 General display

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 3 | capture_objects | array[1..*](capture_object_definition) | -- | -- | Get,Set | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | Action | 6c | display | target cosem display list -> domain/display -> target LCD; optional; reset -> profile/log reset | 104/105 |  |  |

## 0-0:21.0.2.255 IC 7 Alternate display

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 3 | capture_objects | array[1..*](capture_object_definition) | -- | -- | Get,Set | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | Action | 6c | display | target cosem display list -> domain/display -> target LCD; optional; reset -> profile/log reset | 104/105 |  |  |

## 0-0:22.0.0.255 IC 23 IEC HDLC setup - HDLC Optical port

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 2 | comm_speed | enum | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 3 | window_size_transmit | unsigned | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 4 | window_size_receive | unsigned | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 5 | max_info_field_lenght_transmit | long_unsigned | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 6 | max_info_field_lenght_receive | long_unsigned | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 7 | inter_octet_time_out | long_unsigned | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 8 | inactivity_time_out | long_unsigned | -- | Set | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 9 | device_address | long_unsigned | -- | -- | Get,Set | 3 | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |

## 0-0:24.6.0.255 IC 74 M-Bus master port setup 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | comm_speed | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-0:25.0.0.255 IC 41 TCP-UDP setup

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 2 | TCP-UDP_port | long_unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 3 | IP_reference | octet_string[6] | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 4 | MSS | long_unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 5 | nb_of_sim_conn | unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 6 | inactivity_time_out | long_unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |

## 0-0:25.1.0.255 IC 42 IPv4 setup

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 2 | DL_reference | octet_string[6] | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 3 | IP_address | double_long_unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 4 | multicast_IP_address | array[0..*] | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 5 | IP_options | array[0..*] | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 6 | subnet_mask | double_long_unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 7 | gateway_IP_address | double_long_unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 8 | use_DHCP_flag | boolean | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 9 | primary_DNS_address | double_long_unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 10 | secondary_DNS_address | double_long_unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| method | 1 | add_mc_IP_address | double_long_unsigned | -- | -- | -- | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS; config write -> EEPROM | 104/105 |  |  |
| method | 2 | delete_mc_IP_address | double_long_unsigned | -- | -- | -- | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS; config write -> EEPROM | 104/105 |  |  |
| method | 3 | get_nbof_mc_IP_addresses | unsigned | -- | -- | -- | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS; config write -> EEPROM | 104/105 |  |  |

## 0-0:25.10.0.255 IC 100 NTP setup

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 8 | common.clock+services.time | NTP client(target/services.time) -> domain/common/calendar -> clock object | 104/105 |  |  |
| attribute | 2 | activated | boolean | -- | Set | Get,Set | 8 | common.clock+services.time | NTP client(target/services.time) -> domain/common/calendar -> clock object | 104/105 |  |  |
| attribute | 3 | server_address | octet_string[0..*] | -- | -- | Get,Set | 8 | common.clock+services.time | NTP client(target/services.time) -> domain/common/calendar -> clock object | 104/105 |  |  |
| attribute | 4 | server_port | long_unsigned | -- | -- | Get,Set | 8 | common.clock+services.time | NTP client(target/services.time) -> domain/common/calendar -> clock object | 104/105 |  |  |
| attribute | 5 | authentication_method | enum | -- | -- | Get,Set | 8 | common.clock+services.time | NTP client(target/services.time) -> domain/common/calendar -> clock object | 104/105 |  |  |
| attribute | 6 | authentication_keys | array | -- | -- | Set | 8 | common.clock+services.time | NTP client(target/services.time) -> domain/common/calendar -> clock object | 104/105 |  |  |
| attribute | 7 | client_key | octet_string[0..*] | -- | -- | Set | 8 | common.clock+services.time | NTP client(target/services.time) -> domain/common/calendar -> clock object | 104/105 |  |  |
| method | 1 | synchronize_time | integer | -- | Action | Action | 8 | common.clock+services.time | NTP client(target/services.time) -> domain/common/calendar -> clock object; action -> clock set | 104/105 |  |  |
| method | 2 | add_authentication_key |  | -- | -- | -- | 8 | common.clock+services.time | NTP client(target/services.time) -> domain/common/calendar -> clock object; config write -> EEPROM | 104/105 |  |  |
| method | 3 | delete _authentication_key |  | -- | -- | -- | 8 | common.clock+services.time | NTP client(target/services.time) -> domain/common/calendar -> clock object | 104/105 |  |  |

## 0-0:25.2.0.255 IC 43 MAC address setup M-E|M-G3 M-E|M-G3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7A/7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | Ethernet,G3 |  |
| attribute | 2 | MAC_address | octet_string | -- | -- | Get | 7A/7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | Ethernet,G3 |  |

## 0-0:25.3.0.255 IC 44 PPP setup

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 2 | PHY_refernce | octet_string[6] | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 3 | LCP_options | array[1..8](LCP_options_element) | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 4 | IPCP_options | array[1..5](IPCP_options_element) | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 5 | PPP_authentication | PPP_authentication_type | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |

## 0-0:25.4.0.255 IC 45 GPRS modem setup

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 2 | APN | octet_string[0..64] | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 3 | PIN_code | long_unsigned | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 4 | quality_of_service | quality_of_service_type | -- | -- | Get,Set | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |

## 0-0:25.6.0.255 IC 47 GSM Diagonstic / GSM diagnostic

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 2 | operator | visible_string | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 3 | status | enum | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 4 | cs_attachment | enum | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 5 | ps_status | enum | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 6 | cell_info | struct(double_long_unsigned,long_unsigned,unsigned,u | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 7 | adjacent_cells | array | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |
| attribute | 8 | capture_time | date-time | -- | -- | Get | 7C | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | GPRS |  |

## 0-0:25.7.0.255 IC 48 IPv6 setup

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 2 | DL_reference | octet_string[6] | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 3 | address_config_mode | enum | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 4 | unicast_IPv6_addresses | array[0..*](IPv6_address) | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 5 | multicast_IPv6_addresses | array[0..*](IPv6_address) | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 6 | gateway_IPv6_address | array[0..*](IPv6_address) | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 7 | primary_DNS_address | IPv6_address | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 8 | secondary_DNS_address | IPv6_address | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 9 | traffic_class | unsigned | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| attribute | 10 | neighbor_discovery_setup | array[0..*](neighbour_discovery_setup_element) | -- | -- | Get,Set | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 |  |  |
| method | 1 | add_IPv6_address | IPv6_address_entry | -- | -- | Action | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS; config write -> EEPROM | 104/105 |  |  |
| method | 2 | remove_IPv6_address | IPv6_address_entry | -- | -- | Action | 7 | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS; config write -> EEPROM | 104/105 |  |  |

## 0-0:25.9.0.255 IC 40 Push setup - On Connectivity

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | push_object_list | array[0..*](capture_object_definition) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | send_destination_and_method | send_destination_and_method_type | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | communication_window | array[0..*](window_element) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 5 | randomisation_start_interval | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 6 | number_of_retries | unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 7 | repetition_delay | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 8 | port_reference | octet_string[0..6] | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 9 | push_client_SAP | integer | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 10 | push_protection_parameters | array | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 11 | gateway_prefix | octet_string | -- | -- | -- | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| method | 1 | push | integer | -- | Action | Action | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net; push -> data-notification | 104/105 |  |  |

## 0-0:29.0.0.255 IC 90 G3-PLC MAC layer counters

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 2 | mac_Tx_data_packet_count | double_long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 3 | mac_Rx_data_packet_count | double_long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 4 | mac_Tx_cmd_packet_count | double_long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 5 | mac_Rx_cmd_packet_count | double_long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 6 | mac_CSMA_fail_count | double_long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 7 | mac_CSMA_no_ACK_count | double_long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 8 | mac_bad_CRC_count | double_long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 9 | mac_Tx_data_broadcast_count | double_long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 10 | mac_Rx_data_broadcast_count | double_long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| method | 1 | reset | integer | -- | -- | Action | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS; reset -> profile/log reset | 104/105 | G3 |  |

## 0-0:29.1.0.255 IC 91 G3-PLC MAC setup

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 2 | mac_short_address | long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 3 | mac_RC_coord | long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 4 | mac_PAN_id | long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 5 | mac_key_table | array | -- | -- | Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 6 | mac_frame_counter | double_long_unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 7 | mac_tone_mask | bit_string | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 8 | mac_TMR_TTL | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 9 | mac_max_frame_retries | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 10 | mac_neighbour_table_entry_TTL | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 11 | mac_neighbour_table | array | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 12 | mac_high_priority_window_size | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 13 | mac_CSMA_fairness_limit | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 14 | mac_beacon_randomization_window_length | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 15 | mac_A | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 16 | mac_K | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 17 | mac_min_CW_attempts | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 18 | mac_cenelec_legacy_mode | unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 19 | mac_FCC_legacy_mode | unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 20 | mac_max_BE | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 21 | mac_max_CSMA_backoffs | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 22 | mac_min_BE | unsigned | -- | Set | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| method | 1 | mac_get_neighbour_table_entry | long_unsigned | -- | -- | Action | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |

## 0-0:29.2.0.255 IC 92 G3-PLC MAC 6LoWPAN adaptation layer setup

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 2 | adp_max_hops | unsigned | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 3 | adp_weak_LQI_value | unsigned | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 4 | adp_security_level | unsigned | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 5 | adp_prefix_table | array | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 6 | adp_routing_configuration | array | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 7 | adp_broadcast_log_table_entry_TTL | long_unsigned | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 8 | adp_routing_table | array | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 9 | adp_context_information_table | array | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 10 | adp_blacklist_table | array | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 11 | adp_broadcast_log_table | array | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 12 | adp_group_table | array | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 13 | adp_max_join_wait_time | long_unsigned | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 14 | adp_path_discovery_time | unsigned | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 15 | adp_active_key_index | unsigned | -- | -- | Get | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 16 | adp_metric_type | unsigned | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 17 | adp_coord_short_address | long_unsigned | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 18 | adp_disable_default_routing | boolean | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |
| attribute | 19 | adp_device_type | enum | -- | -- | Get,Set | 7B | network | target cosem comm object -> nd_ip_port -> target lwip/G3/PPP -> Ethernet/G3 radio/GPRS | 104/105 | G3 |  |

## 0-0:40.0.0.255 IC 15 Current association

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | Get | -- | Get | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| attribute | 2 | object_list | object_list_type | Get | -- | Get | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| attribute | 3 | associated_partners_id | associated_partners_type | Get | -- | Get | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| attribute | 4 | application_context_name | application_context_name | Get | -- | Get | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| attribute | 5 | xDLMS_context_info | xDLMS_context_type | Get | -- | Get | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| attribute | 6 | authentication_mechanism_name | mechanism_name_structure | Get | -- | Get,Set | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| attribute | 7 | secret | octet_string | -- | -- | Set | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| attribute | 8 | association_status | enum | Get | -- | Get | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| attribute | 9 | security_setup_reference | octet_string[6] | Get | -- | Get | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| attribute | 10 | user_list | array | Get | -- | Get | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| attribute | 11 | current_user | struct(unsigned,visible_string) | Get | -- | Get | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| method | 1 | reply_to_HLS_authentication |  | -- | -- | Action | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| method | 2 | change_HLS_secret |  | -- | -- | Action | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| method | 3 | add_object |  | -- | -- | -- | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM; config write -> EEPROM | 104/105 |  |  |
| method | 4 | remove_object |  | -- | -- | -- | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM; config write -> EEPROM | 104/105 |  |  |
| method | 5 | add_user |  | -- | -- | -- | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM; config write -> EEPROM | 104/105 |  |  |
| method | 6 | remove_user |  | -- | -- | -- | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM; config write -> EEPROM | 104/105 |  |  |

## 0-0:41.0.0.255 IC 17 SAP Assignment

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | Get | -- | Get | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| attribute | 2 | SAP_assignment_list | asslist_type | Get | -- | Get | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |
| method | 1 | connect_logical_device |  | -- | -- | -- | 3 | association | nd_dlms_link(HDLC/IP) -> APDU -> nd_dlms_assoc -> nd_cosem port; SAP table in EEPROM | 104/105 |  |  |

## 0-0:42.0.0.255 IC 1 COSEM logical device name

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | Get | -- | Get | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |
| attribute | 2 | value | octet_string[16] | Get | -- | Get | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |

## 0-0:43.0.0.255 IC 64 Security setup

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| attribute | 2 | security_policy | enum | -- | -- | Get,Set | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| attribute | 3 | security_suite | enum | -- | -- | Get,Set | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| attribute | 4 | client_system_title | octet_string[8] | -- | -- | Get | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| attribute | 5 | server_system_title | octet_string[8] | -- | -- | Get | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| attribute | 6 | certificates | octet_string[8] | -- | -- | Get | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| method | 1 | security_activate | enum | -- | -- | Action | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| method | 2 | global_key_transfer | key_data | -- | -- | Action | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| method | 3 | key_agreement | key_data | -- | -- | Action | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| method | 4 | generate_key_pair | key_data | -- | -- | Action | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| method | 5 | generate_certificate_request | key_data | -- | -- | Action | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| method | 6 | import_certificate | key_data | -- | -- | Action | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| method | 7 | export_certificate | key_data | -- | -- | Action | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| method | 8 | remove_certificate | key_data | -- | -- | Action | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM; config write -> EEPROM | 104/105 |  |  |

## 0-0:43.0.1.255 IC 64 Security setup - Consumer Information

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| attribute | 2 | security_policy | enum | -- | -- | Get,Set | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| attribute | 3 | security_suite | enum | -- | -- | Get,Set | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| attribute | 4 | client_system_title | octet_string[8] | -- | -- | Get | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| attribute | 5 | server_system_title | octet_string[8] | -- | -- | Get | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| method | 1 | security_activate | enum | -- | -- | Action | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| method | 2 | global_key_transfer | key_data | -- | -- | Action | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |

## 0-0:43.1.0.255 IC 1 Security - Receive frame counter - unicast key

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | Get | -- | Get | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | Get | -- | Get | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |

## 0-0:43.1.1.255 IC 1 Security - Receive frame counter - broadcast key

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | Get | -- | Get | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | Get | -- | Get | 4 | security | AARQ/HLS -> nd_dlms_security -> nd_crypto_port(infra/security/crypto, ESAM) -> access check; keys in EEPROM | 104/105 |  |  |

## 0-0:44.0.0.255 IC 18 Image transfer

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 2 | image_block_size | double_long_unsigned | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 3 | image_transferred_block_status | bit_string | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 4 | image_first not_transferred_block_number | double_long_unsigned | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 5 | image_transfer_enabled | boolean | -- | -- | Get,Set | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 6 | image_transfer status | enum | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 7 | image_to_activate_info | array | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| method | 1 | image_transfer_initiate | struct(octet_string,double_long_unsigned) | -- | -- | Action | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging; action -> upgrade image pipeline | 104/105 |  |  |
| method | 2 | image_block_transfer | struct(double_long_unsigned,octet_string,) | -- | Action | Action | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging; action -> upgrade image pipeline | 104/105 |  |  |
| method | 3 | image_verify | integer | -- | -- | Action | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging; action -> upgrade image pipeline | 104/105 |  |  |
| method | 4 | image_activate | integer | -- | -- | Action | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging; action -> upgrade image pipeline | 104/105 |  |  |

## 0-0:44.1.0.255 IC 122 IDIS function control

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.function | function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status | 104/105 |  |  |
| attribute | 2 | activation_status | array | -- | -- | Get | 6c | protocol.function | function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status | 104/105 |  |  |
| attribute | 3 | function_list | array[3](functional_block) | -- | -- | Get | 6c | protocol.function | function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status | 104/105 |  |  |
| method | 1 | set_function_status |  | -- | -- | Action | 6c | protocol.function | function control status -> profile capture gate -> domain/metering or freeze; script table -> set_function_status; action -> profile capture gate | 104/105 |  |  |

## 0-0:96.1.0.255 IC 1 Device ID 1, manufacturing number

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..16] | -- | -- | Get | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |

## 0-0:96.1.1.255 IC 1 Device ID 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |

## 0-0:96.1.2.255 IC 1 Device ID 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |

## 0-0:96.1.3.255 IC 1 Device ID 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |

## 0-0:96.1.4.255 IC 1 Device ID 5

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |

## 0-0:96.1.5.255 IC 1 Device ID 6, IDIS certification number / Device ID 6: IDIS certification number

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..16] | -- | -- | Get | 6a | product | manufacturing/parameter store -> target product config -> nd_idis_system -> object value | 104/105 |  |  |

## 0-0:96.10.1.255 IC 1 Profile status - Load profile with period 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 2 | status | unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |

## 0-0:96.10.2.255 IC 1 Profile status - Load profile with period 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 2 | status | unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |

## 0-0:96.10.4.255 IC 1 Power Quality Profile status

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | Get | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | Get | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |

## 0-0:96.11.0.255 IC 1 Event Object - Standard Event Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | enum | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.11.1.255 IC 1 Event Object - Fraud Detection Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | enum | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.11.2.255 IC 1 Event Object - Disconnector Control log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | enum | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.11.3.255 IC 1 Event Object - M-Bus Event Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | enum | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.11.4.255 IC 1 Event Object - Power Quality Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | enum | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.11.5.255 IC 1 Event Object - Communication Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | enum | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.11.6.255 IC 1 Event Object - Communication Details Log / Event Object – Communication Details Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | enum | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.13.0.255 IC 1 Consumer Message Text - Consumer Information

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | display/protocol | target cosem consumer message -> display or CIP; optional | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..1024] | -- | Set | Get,Set | 6c | display/protocol | target cosem consumer message -> display or CIP; optional | 104/105 |  |  |

## 0-0:96.13.1.255 IC 1 Consumer Message Code - Meter Display

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | display/protocol | target cosem consumer message -> display or CIP; optional | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..64] | -- | Set | Get,Set | 6c | display/protocol | target cosem consumer message -> display or CIP; optional | 104/105 |  |  |

## 0-0:96.14.0.255 IC 1 Currently active energy tariff

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | tariff | domain/tariff -> target tariff_lookup -> target cosem active tariff | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..8] | -- | -- | Get | 6a | tariff | domain/tariff -> target tariff_lookup -> target cosem active tariff | 104/105 |  |  |

## 0-0:96.15.0.255 IC 1 Event Counter Object 1 - E-Meter Maintenance Total / Event Counter Object 1 – E-Meter Global Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.15.1.255 IC 1 Event Counter Object 2 - E-Meter Configuration Total / Event Counter Object 2 – E-Meter Billing Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.15.10.255 IC 1 Event Counter Object 11 – M-Bus Device 4 Billing Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.15.11.255 IC 1 Event Counter Object 12 – M-Bus Device 4 Load Profile Reading Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.15.2.255 IC 1 Event Counter Object 3 – E-Meter Billing Total / Event Counter Object 3 - E-Meter Load Profile Reading Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.15.3.255 IC 1 Event Counter Object 4 – E-Meter Load Profile Reading Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.15.4.255 IC 1 Event Counter Object 5 – M-Bus Device 1 Billing Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.15.5.255 IC 1 Event Counter Object 6 – M-Bus Device 1 Load Profile Reading Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.15.6.255 IC 1 Event Counter Object 7 – M-Bus Device 2 Billing Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.15.7.255 IC 1 Event Counter Object 8 – M-Bus Device 2 Load Profile Reading Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.15.8.255 IC 1 Event Counter Object 9 – M-Bus Device 3 Billing Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.15.9.255 IC 1 Event Counter Object 10 – M-Bus Device 3 Load Profile Reading Total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.3.10.255 IC 70 Disconnect control

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 2 | output_state | boolean | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 3 | control_state | enum | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 4 | control_mode | enum | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| method | 1 | remote_disconnect | integer | -- | -- | Action | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control; action -> domain/load_control command | 104/105 |  |  |
| method | 2 | remote_connect | integer | -- | -- | Action | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |

## 0-0:96.7.19.255 IC 3 Duration of last long power failure in any phase

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | choice(long_unsigned, double_long_unsigned) | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 104/105 |  |  |

## 0-0:96.7.20.255 IC 3 Time threshold for long power failure

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | Set | Get,Set | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 104/105 |  |  |

## 0-0:96.7.21.255 IC 1 Number of power failures in any phase

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:96.7.9.255 IC 1 Number of long power failures in any phase

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:97.97.0.255 IC 1 Error Register / Error Register14

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get,Set | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:97.98.0.255 IC 1 Alarm Register 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get,Set | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:97.98.1.255 IC 1 Alarm Register 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get,Set | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:97.98.10.255 IC 1 Alarm Filter 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get,Set | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:97.98.11.255 IC 1 Alarm Filter 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get,Set | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:97.98.20.255 IC 1 Alarm Descriptor 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get,Set | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:97.98.21.255 IC 1 Alarm Descriptor 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get,Set | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 0-0:98.1.0.255 IC 7 Data of billing period 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | freeze | domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | freeze | domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read | 104/105 |  |  |
| attribute | 3 | capture_objects | array[1..*](capture_object_definition) | -- | -- | Get,Set | 5 | freeze | domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 5 | freeze | domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | freeze | domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | freeze | domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | freeze | domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 5 | freeze | domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | Action | 5 | freeze | domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read; reset -> profile/log reset | 104/105 |  |  |

## 0-0:99.98.0.255 IC 7 Standard Event Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | Action | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; reset -> profile/log reset | 104/105 |  |  |

## 0-0:99.98.1.255 IC 7 Fraud Detection Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | Action | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; reset -> profile/log reset | 104/105 |  |  |

## 0-0:99.98.2.255 IC 7 Disconnector Control Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2..3](capture_object_definition) | -- | -- | Get,Set | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | Action | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; reset -> profile/log reset | 104/105 |  |  |

## 0-0:99.98.3.255 IC 7 M-Bus Event Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; reset -> profile/log reset | 104/105 |  |  |

## 0-0:99.98.4.255 IC 7 Power Quality Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; reset -> profile/log reset | 104/105 |  |  |

## 0-0:99.98.5.255 IC 7 Communication Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | Action | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; reset -> profile/log reset | 104/105 |  |  |

## 0-0:99.98.6.255 IC 7 Communication Details Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | Action | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; reset -> profile/log reset | 104/105 |  |  |

## 0-1:10.0.106.255 IC 9 M-Bus Disconnector script table

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | scripts | array[16](script9) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | execute | long_unsigned | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; execute -> script engine -> target object method -> owning domain | 104/105 |  |  |

## 0-1:10.0.111.255 IC 9 M-Bus function control script table

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | scripts | array[10](script9) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | execute | long_unsigned | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; execute -> script engine -> target object method -> owning domain | 104/105 |  |  |

## 0-1:11.0.1.255 IC 11 M-Bus Disconnect Control Special Days Table

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | entries | array[0..30] | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-1:13.0.1.255 IC 20 M-Bus Disconnect Control Activity Calendar

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | calendar_name_active | octet_string[0..8] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | season_profile_active | array[0..*] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | week_profile_table_active | array[0..*] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | day_profile_table_active | array[0..*] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | calendar_name_passive | octet_string[0..8] | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | season_profile_passive | array[0..*] | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | week_profile_table_passive | array[0..*] | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 9 | day_profile_table_passive | array[0..*] | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 10 | activate_passive_calendar_time | octet_string[12] | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | activate_passive_calendar | integer | -- | Action | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-1:15.0.1.255 IC 22 M-Bus Disconnect control scheduler

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | executed_script | script22 | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | type | enum | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | execution_time | array[0..1](execution_time_date) | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-1:15.0.4.255 IC 22 Push action scheduler - Interval_1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | executed_script | script22 | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | type | enum | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | execution_time | array[0..*](execution_time_date) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |

## 0-1:15.0.7.255 IC 22 M-Bus function control scheduler

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | executed_script | script22 | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | type | enum | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | execution_time | array[0..1](execution_time_date) | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-1:20.0.0.255 IC 19 IEC local port setup - consumer information interface

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 2 | default_mode | enum | -- | Set | Get,Set | 6c | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 3 | default_baud | enum | -- | Set | Get,Set | 6c | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 4 | prop_baud | enum | -- | Set | Get,Set | 6c | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 5 | response_time | enum | -- | Set | Get,Set | 6c | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 6 | device_addr | octet_string | -- | Set | Get,Set | 6c | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 7 | pass_p1 | octet_string | -- | Set | Set | 6c | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 8 | pass_p2 | octet_string | -- | Set | Set | 6c | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |
| attribute | 9 | pass_p3 | octet_string | -- | Set | Set | 6c | protocol.link | infra/board UART/optical -> nd_hdlc_link -> protocol.dlms | 104/105 |  |  |

## 0-1:22.0.0.255 IC 23 IEC HDLC setup - Consumer Information Interface

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 3 | protocol.link | M-Bus local HDLC port -> nd_hdlc_link -> dlms; deferred | 104/105 |  |  |
| attribute | 2 | comm_speed | enum | -- | Set | Get,Set | 3 | protocol.link | M-Bus local HDLC port -> nd_hdlc_link -> dlms; deferred | 104/105 |  |  |
| attribute | 3 | window_size_transmit | unsigned | -- | Set | Get,Set | 3 | protocol.link | M-Bus local HDLC port -> nd_hdlc_link -> dlms; deferred | 104/105 |  |  |
| attribute | 4 | window_size_receive | unsigned | -- | Set | Get,Set | 3 | protocol.link | M-Bus local HDLC port -> nd_hdlc_link -> dlms; deferred | 104/105 |  |  |
| attribute | 5 | max_info_field_lenght_transmit | long_unsigned | -- | Set | Get,Set | 3 | protocol.link | M-Bus local HDLC port -> nd_hdlc_link -> dlms; deferred | 104/105 |  |  |
| attribute | 6 | max_info_field_lenght_receive | long_unsigned | -- | Set | Get,Set | 3 | protocol.link | M-Bus local HDLC port -> nd_hdlc_link -> dlms; deferred | 104/105 |  |  |
| attribute | 7 | inter_octet_time_out | long_unsigned | -- | Set | Get,Set | 3 | protocol.link | M-Bus local HDLC port -> nd_hdlc_link -> dlms; deferred | 104/105 |  |  |
| attribute | 8 | inactivity_time_out | long_unsigned | -- | Set | Get,Set | 3 | protocol.link | M-Bus local HDLC port -> nd_hdlc_link -> dlms; deferred | 104/105 |  |  |
| attribute | 9 | device_address | long_unsigned | -- | -- | Get,Set | 3 | protocol.link | M-Bus local HDLC port -> nd_hdlc_link -> dlms; deferred | 104/105 |  |  |

## 0-1:24.1.0.255 IC 72 M-Bus client channel 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | mbus_port_reference | octet_string[6] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_definition | array | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | primary_address | unsigned | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | identification_number | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | manufacturer_id | long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | version | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 9 | device_type | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 10 | access_number | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 11 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 12 | alarm | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 13 | configuration | long-unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 14 | encryption_key_status | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | slave_install | unsigned | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 2 | slave_deinstall | unsigned | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 3 | capture | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 4 | reset_alarm | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 5 | synchronize_clock | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 6 | data_send | array | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 7 | set_encryption_key | octet_string | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 8 | transfer_key | octet_string | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-1:24.2.1.255 IC 4 M-Bus Value channel 1, instance 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.2.2.255 IC 4 M-Bus Value channel 1, instance 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.2.3.255 IC 4 M-Bus Value channel 1, instance 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.2.4.255 IC 4 M-Bus Value channel 1, instance 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.2.5.255 IC 4 M-Bus Value channel 1, instance 5

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.2.5.256 IC 4 M-Bus Value channel 1, instance 5 / OBIS with invalid field 256

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.2.6.255 IC 4 M-Bus Value channel 1, instance 6

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.2.6.256 IC 4 M-Bus Value channel 1, instance 6 / OBIS with invalid field 256

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.2.7.255 IC 4 M-Bus Value channel 1, instance 7

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.2.7.256 IC 4 M-Bus Value channel 1, instance 7 / OBIS with invalid field 256

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.2.8.255 IC 4 M-Bus Value channel 1, instance 8

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.2.8.256 IC 4 M-Bus Value channel 1, instance 8 / OBIS with invalid field 256

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.3.0.255 IC 7 M-Bus Master Load profile for channel 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2..*](capture_object_definition) | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.4.0.255 IC 70 M-Bus Master Disconnect control object 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | output_state | boolean | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | control_state | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | control_mode | enum | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | remote_disconnect | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; action -> domain/load_control command | 104/105 |  |  |
| method | 2 | remote_connect | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-1:24.5.0.255 IC 7 M-Bus Master Control log object 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-1:24.6.0.255 IC 74 M-Bus master port setup 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | comm_speed | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-1:25.9.0.255 IC 40 Push setup - Interval_1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | push_object_list | array[0..*](capture_object_definition) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | send_destination_and_method | send_destination_and_method_type | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | communication_window | array[0..*](window_element) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 5 | randomisation_start_interval | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 6 | number_of_retries | unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 7 | repetition_delay | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 8 | port_reference | octet_string[0..6] | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 9 | push_client_SAP | integer | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 10 | push_protection_parameters | array | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 11 | gateway_prefix | octet_string | -- | -- | -- | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| method | 1 | push | integer | -- | Action | Action | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net; push -> data-notification | 104/105 |  |  |

## 0-1:44.1.0.255 IC 122 M-Bus function control

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | activation_status | array | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | function_list | array[4](functional_block) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | set_function_status |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; action -> profile capture gate | 104/105 |  |  |

## 0-1:96.1.0.255 IC 1 M-Bus Device ID 1 channel 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-1:96.1.1.255 IC 1 M-Bus Device ID 2 channel 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-1:96.10.3.255 IC 1 Profile status for M-Bus Master Load profile 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-1:96.11.4.255 IC 1 Event Objects - M-Bus Master Control logs 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-1:96.3.10.255 IC 70 Load Mgmt - Relay control 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 2 | output_state | boolean | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 3 | control_state | enum | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 4 | control_mode | enum | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| method | 1 | remote_disconnect | integer | -- | -- | Action | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control; action -> domain/load_control command | 104/105 |  |  |
| method | 2 | remote_connect | integer | -- | -- | Action | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |

## 0-2:15.0.4.255 IC 22 Push action scheduler - Interval_2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | executed_script | script22 | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | type | enum | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | execution_time | array[0..*](execution_time_date) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |

## 0-2:24.1.0.255 IC 72 M-Bus client channel 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | mbus_port_reference | octet_string[6] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_definition | array | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | primary_address | unsigned | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | identification_number | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | manufacturer_id | long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | version | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 9 | device_type | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 10 | access_number | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 11 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 12 | alarm | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 13 | configuration | long-unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 14 | encryption_key_status | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | slave_install | unsigned | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 2 | slave_deinstall | unsigned | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 3 | capture | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 4 | reset_alarm | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 5 | synchronize_clock | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 6 | data_send | array | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 7 | set_encryption_key | octet_string | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 8 | transfer_key | octet_string | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-2:24.2.1.255 IC 4 M-Bus Value channel 2, instance 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-2:24.2.2.255 IC 4 M-Bus Value channel 2, instance 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-2:24.2.3.255 IC 4 M-Bus Value channel 2, instance 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-2:24.2.4.255 IC 4 M-Bus Value channel 2, instance 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-2:24.2.5.255 IC 4 M-Bus Value channel 2, instance 5

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-2:24.2.6.255 IC 4 M-Bus Value channel 2, instance 6

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-2:24.2.7.255 IC 4 M-Bus Value channel 2, instance 7

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-2:24.2.8.255 IC 4 M-Bus Value channel 2, instance 8

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-2:24.3.0.255 IC 7 M-Bus Master Load profile for channel 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2..*](capture_object_definition) | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-2:24.4.0.255 IC 70 M-Bus Master Disconnect control object 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | output_state | boolean | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | control_state | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | control_mode | enum | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | remote_disconnect | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; action -> domain/load_control command | 104/105 |  |  |
| method | 2 | remote_connect | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-2:24.5.0.255 IC 7 M-Bus Master Control log object 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-2:25.9.0.255 IC 40 Push setup - Interval_2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | push_object_list | array[0..*](capture_object_definition) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | send_destination_and_method | send_destination_and_method_type | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | communication_window | array[0..*](window_element) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 5 | randomisation_start_interval | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 6 | number_of_retries | unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 7 | repetition_delay | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 8 | port_reference | octet_string[0..6] | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 9 | push_client_SAP | integer | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 10 | push_protection_parameters | array | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 11 | gateway_prefix | octet_string | -- | -- | -- | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| method | 1 | push | integer | -- | Action | Action | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net; push -> data-notification | 104/105 |  |  |

## 0-2:96.1.0.255 IC 1 M-Bus Device ID 1 channel 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-2:96.1.1.255 IC 1 M-Bus Device ID 2 channel 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-2:96.10.3.255 IC 1 Profile status for M-Bus Master Load profile 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-2:96.11.4.255 IC 1 Event Objects - M-Bus Master Control logs 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-2:96.3.10.255 IC 70 Load Mgmt - Relay control 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 2 | output_state | boolean | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 3 | control_state | enum | -- | -- | Get | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| attribute | 4 | control_mode | enum | -- | -- | Get,Set | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |
| method | 1 | remote_disconnect | integer | -- | -- | Action | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control; action -> domain/load_control command | 104/105 |  |  |
| method | 2 | remote_connect | integer | -- | -- | Action | 6c | load_control | target cosem script/schedule -> domain/load_control relay API -> target relay_adapter -> infra/board relay; feedback board -> load_control | 104/105 |  |  |

## 0-3:15.0.4.255 IC 22 Push action scheduler - Interval_3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | executed_script | script22 | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | type | enum | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | execution_time | array[0..*](execution_time_date) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |

## 0-3:24.1.0.255 IC 72 M-Bus client channel 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | mbus_port_reference | octet_string[6] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_definition | array | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | primary_address | unsigned | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | identification_number | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | manufacturer_id | long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | version | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 9 | device_type | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 10 | access_number | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 11 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 12 | alarm | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 13 | configuration | long-unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 14 | encryption_key_status | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | slave_install | unsigned | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 2 | slave_deinstall | unsigned | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 3 | capture | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 4 | reset_alarm | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 5 | synchronize_clock | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 6 | data_send | array | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 7 | set_encryption_key | octet_string | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 8 | transfer_key | octet_string | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-3:24.2.1.255 IC 4 M-Bus Value channel 3, instance 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-3:24.2.2.255 IC 4 M-Bus Value channel 3, instance 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-3:24.2.3.255 IC 4 M-Bus Value channel 3, instance 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-3:24.2.4.255 IC 4 M-Bus Value channel 3, instance 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-3:24.2.5.255 IC 4 M-Bus Value channel 3, instance 5

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-3:24.2.6.255 IC 4 M-Bus Value channel 3, instance 6

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-3:24.2.7.255 IC 4 M-Bus Value channel 3, instance 7

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-3:24.2.8.255 IC 4 M-Bus Value channel 3, instance 8

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-3:24.3.0.255 IC 7 M-Bus Master Load profile for channel 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2..*](capture_object_definition) | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-3:24.4.0.255 IC 70 M-Bus Master Disconnect control object 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | output_state | boolean | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | control_state | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | control_mode | enum | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | remote_disconnect | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; action -> domain/load_control command | 104/105 |  |  |
| method | 2 | remote_connect | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-3:24.5.0.255 IC 7 M-Bus Master Control log object 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-3:25.9.0.255 IC 40 Push setup - Interval_3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | push_object_list | array[0..*](capture_object_definition) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | send_destination_and_method | send_destination_and_method_type | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | communication_window | array[0..*](window_element) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 5 | randomisation_start_interval | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 6 | number_of_retries | unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 7 | repetition_delay | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 8 | port_reference | octet_string[0..6] | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 9 | push_client_SAP | integer | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 10 | push_protection_parameters | array | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 11 | gateway_prefix | octet_string | -- | -- | -- | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| method | 1 | push | integer | -- | Action | Action | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net; push -> data-notification | 104/105 |  |  |

## 0-3:96.1.0.255 IC 1 M-Bus Device ID 1 channel 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-3:96.1.1.255 IC 1 M-Bus Device ID 2 channel 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-3:96.10.3.255 IC 1 Profile status for M-Bus Master Load profile 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-3:96.11.4.255 IC 1 Event Objects - M-Bus Master Control logs 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-4:15.0.4.255 IC 22 Push action scheduler - Consumer Information

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | executed_script | script22 | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | type | enum | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | execution_time | array[0..*](execution_time_date) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |

## 0-4:24.1.0.255 IC 72 M-Bus client channel 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | mbus_port_reference | octet_string[6] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_definition | array | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | primary_address | unsigned | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | identification_number | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | manufacturer_id | long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | version | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 9 | device_type | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 10 | access_number | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 11 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 12 | alarm | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 13 | configuration | long-unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 14 | encryption_key_status | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | slave_install | unsigned | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 2 | slave_deinstall | unsigned | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 3 | capture | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 4 | reset_alarm | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 5 | synchronize_clock | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 6 | data_send | array | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 7 | set_encryption_key | octet_string | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 8 | transfer_key | octet_string | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-4:24.2.1.255 IC 4 M-Bus Value channel 4, instance 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-4:24.2.2.255 IC 4 M-Bus Value channel 4, instance 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-4:24.2.3.255 IC 4 M-Bus Value channel 4, instance 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-4:24.2.4.255 IC 4 M-Bus Value channel 4, instance 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-4:24.2.5.255 IC 4 M-Bus Value channel 4, instance 5

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-4:24.2.6.255 IC 4 M-Bus Value channel 4, instance 6

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-4:24.2.7.255 IC 4 M-Bus Value channel 4, instance 7

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-4:24.2.8.255 IC 4 M-Bus Value channel 4, instance 8

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | choice(double_long,double_long_unsigned,octet_string) | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-4:24.3.0.255 IC 7 M-Bus Master Load profile for channel 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2..*](capture_object_definition) | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-4:24.4.0.255 IC 70 M-Bus Master Disconnect control object 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | output_state | boolean | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | control_state | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | control_mode | enum | -- | Set | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | remote_disconnect | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; action -> domain/load_control command | 104/105 |  |  |
| method | 2 | remote_connect | integer | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-4:24.5.0.255 IC 7 M-Bus Master Control log object 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; reset -> profile/log reset | 104/105 |  |  |

## 0-4:25.9.0.255 IC 40 Push setup - On Alarm

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | push_object_list | array[0..*](capture_object_definition) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | send_destination_and_method | send_destination_and_method_type | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | communication_window | array[0..*](window_element) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 5 | randomisation_start_interval | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 6 | number_of_retries | unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 7 | repetition_delay | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 8 | port_reference | octet_string[0..6] | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 9 | push_client_SAP | integer | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 10 | push_protection_parameters | array | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 11 | gateway_prefix | octet_string | -- | -- | -- | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| method | 1 | push | integer | -- | Action | Action | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net; push -> data-notification | 104/105 |  |  |

## 0-4:96.1.0.255 IC 1 M-Bus Device ID 1 channel 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-4:96.1.1.255 IC 1 M-Bus Device ID 2 channel 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | octet_string[0..48] | -- | -- | Get,Set | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-4:96.10.3.255 IC 1 Profile status for M-Bus Master Load profile 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | status | unsigned | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-4:96.11.4.255 IC 1 Event Objects - M-Bus Master Control logs 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |
| attribute | 2 | value | enum | -- | -- | Get | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port | 104/105 |  |  |

## 0-5:25.9.0.255 IC 40 Push setup - On Power down

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | push_object_list | array[0..*](capture_object_definition) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | send_destination_and_method | send_destination_and_method_type | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | communication_window | array[0..*](window_element) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 5 | randomisation_start_interval | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 6 | number_of_retries | unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 7 | repetition_delay | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 8 | port_reference | octet_string[0..6] | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 9 | push_client_SAP | integer | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 10 | push_protection_parameters | array | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 11 | gateway_prefix | octet_string | -- | -- | -- | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| method | 1 | push | integer | -- | Action | Action | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net; push -> data-notification | 104/105 |  |  |

## 0-6:25.9.0.255 IC 40 Push setup - Consumer Information

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | push_object_list | array[0..*](object_definition) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | send_destination_and_method | send_destination_and_method_type | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | communication_window | array[0..*](window_element) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 5 | randomisation_start_interval | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 6 | number_of_retries | unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 7 | repetition_delay | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 8 | port_reference | octet_string[0..6] | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 9 | push_client_SAP | integer | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 10 | push_protection_parameters | array | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 11 | gateway_prefix | octet_string | -- | -- | -- | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| method | 1 | push | integer | -- | Action | Action | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net; push -> data-notification | 104/105 |  |  |

## 0-7:25.9.0.255 IC 40 Push setup - On Installation

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 2 | push_object_list | array[0..*](capture_object_definition) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 3 | send_destination_and_method | send_destination_and_method_type | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 4 | communication_window | array[0..*](window_element) | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 5 | randomisation_start_interval | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 6 | number_of_retries | unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 7 | repetition_delay | long_unsigned | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 8 | port_reference | octet_string[0..6] | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 9 | push_client_SAP | integer | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 10 | push_protection_parameters | array | -- | -- | Get,Set | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| attribute | 11 | gateway_prefix | octet_string | -- | -- | -- | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net | 104/105 |  |  |
| method | 1 | push | integer | -- | Action | Action | 6c | protocol.push | trigger (scheduler/alarm/monitor) -> target cosem push -> protocol.dlms data-notification -> security -> nd_ip_port -> target net; push -> data-notification | 104/105 |  |  |

## 1-0:0.2.0.255 IC 1 Active firmware identifier / Active firmware version

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 2 | value | octet_string | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |

## 1-0:0.2.8.255 IC 1 Active firmware signature / Active firmware version signature

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |
| attribute | 2 | value | octet_string | -- | -- | Get | 8 | upgrade | dlms image transfer -> target flash -> signature verify -> bootloader; application/upgrade staging | 104/105 |  |  |

## 1-0:0.8.2.255 IC 3 Measurement Period 3 for Instantaneous values

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | meter constant -> domain/metering energy ledger | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | Set | Get,Set | 6a | metering | meter constant -> domain/metering energy ledger | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | meter constant -> domain/metering energy ledger | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | meter constant -> domain/metering energy ledger; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:0.9.1.255 IC 1 Local Time

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | common.clock | RTC -> domain/common/calendar -> local time/date objects | 104/105 |  |  |
| attribute | 2 | value | octet_string[4] | -- | -- | Get | 6b | common.clock | RTC -> domain/common/calendar -> local time/date objects | 104/105 |  |  |

## 1-0:0.9.11.255 IC 3 Clock Time Shift Limit

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | common.clock | parameter store -> target clock config -> target cosem clock time-shift limit | 104/105 |  |  |
| attribute | 2 | value | unsigned | -- | Set | Get,Set | 6a | common.clock | parameter store -> target clock config -> target cosem clock time-shift limit | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | common.clock | parameter store -> target clock config -> target cosem clock time-shift limit | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | common.clock | parameter store -> target clock config -> target cosem clock time-shift limit; reset -> profile/log reset | 104/105 |  |  |

## 1-0:0.9.2.255 IC 1 Local Date

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | common.clock | RTC -> domain/common/calendar -> local time/date objects | 104/105 |  |  |
| attribute | 2 | value | octet_string[5] | -- | -- | Get | 6b | common.clock | RTC -> domain/common/calendar -> local time/date objects | 104/105 |  |  |

## 1-0:1.24.0.255 IC 5 Average Import Power (+A) / Average Instantaneous Import Power (+A)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | current_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | last_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |

## 1-0:1.4.0.255 IC 5 Demand Register 1 - Active energy import (+A)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 2 | current_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 3 | last_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get,Set | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register; reset -> metering_clear -> target persistence | 104/105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |

## 1-0:1.5.0.255 IC 4 Last Average Demand Register 1 - Active energy import (+A)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:1.6.0.255 IC 4 Maximum Demand Register 1 - Active energy import (+A)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:1.6.1.255 IC 4 Maximum Demand Register 2 - Active energy import (+A) - rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:1.6.2.255 IC 4 Maximum Demand Register 3 - Active energy import (+A) - rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:1.6.3.255 IC 4 Maximum Demand Register 4 - Active energy import (+A) - rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:1.6.4.255 IC 4 Maximum Demand Register 5 - Active energy import (+A) - rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:1.7.0.255 IC 3 Instantaneous active import power (+A)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:1.8.0.255 IC 3 Active energy import (+A)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:1.8.1.255 IC 3 Active energy import (+A) rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:1.8.2.255 IC 3 Active energy import (+A) rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:1.8.3.255 IC 3 Active energy import (+A) rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:1.8.4.255 IC 3 Active energy import (+A) rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.4.0.255 IC 5 Demand Register 6 - Apparent energy export (-VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 2 | current_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 3 | last_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get,Set | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register; reset -> metering_clear -> target persistence | 104/105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |

## 1-0:10.5.0.255 IC 4 Last Average Demand Register 6 - Apparent energy export (-VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.6.0.255 IC 4 Maximum Demand Register 26 - Apparent energy export (-VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.6.1.255 IC 4 Maximum Demand Register 27 - Apparent energy export (-VA) - rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.6.2.255 IC 4 Maximum Demand Register 28 - Apparent energy export (-VA) - rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.6.3.255 IC 4 Maximum Demand Register 29 - Apparent energy export (-VA) - rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.6.4.255 IC 4 Maximum Demand Register 30 - Apparent energy export (-VA) - rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.7.0.255 IC 3 Instantaneous apparent export power (-VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.8.0.255 IC 3 Apparent energy export (-VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.8.1.255 IC 3 Apparent energy export (-VA) rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.8.2.255 IC 3 Apparent energy export (-VA) rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.8.3.255 IC 3 Apparent energy export (-VA) rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:10.8.4.255 IC 3 Apparent energy export (-VA) rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:12.31.0.255 IC 3 Threshold for voltage sag

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | Set | Get,Set | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register; reset -> profile/log reset | 104/105 |  |  |

## 1-0:12.35.0.255 IC 3 Threshold for voltage swell

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | Set | Get,Set | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register; reset -> profile/log reset | 104/105 |  |  |

## 1-0:12.39.0.255 IC 3 Threshold for missing voltage (voltage cut)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | Set | Get,Set | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register; reset -> profile/log reset | 104/105 |  |  |

## 1-0:12.43.0.255 IC 3 Time threshold for voltage sag

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | Set | Get,Set | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register; reset -> profile/log reset | 104/105 |  |  |

## 1-0:12.44.0.255 IC 3 Time threshold for voltage swell

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | Set | Get,Set | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register; reset -> profile/log reset | 104/105 |  |  |

## 1-0:12.45.0.255 IC 3 Time threshold for voltage cut

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | Set | Get,Set | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | power-quality threshold -> domain/events -> target event adapter -> target cosem register; reset -> profile/log reset | 104/105 |  |  |

## 1-0:13.3.0.255 IC 4 Minimum Power factor (+A/+VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:13.5.0.255 IC 4 Last Average Power factor (+A/+VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:13.7.0.255 IC 3 Instantaneous Power factor (+A/+VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:14.7.0.255 IC 3 Instantaneous net frequency; any phase

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:15.24.0.255 IC 5 Average Total Power (|+A|+|-A|) / Average Instantaneous Total Power (|+A|+|-A|)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 2 | current_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 3 | last_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |

## 1-0:15.7.0.255 IC 3 Instantaneous active power (|+A|+|-A|)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:15.8.0.255 IC 3 Active energy (|+A|+|-A|) / Active energy (|+A|+|-A|) Combined total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:15.8.1.255 IC 3 Active energy Combined total (|+A|+|-A|) rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:15.8.2.255 IC 3 Active energy Combined total (|+A|+|-A|) rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:15.8.3.255 IC 3 Active energy Combined total (|+A|+|-A|) rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:15.8.4.255 IC 3 Active energy Combined total (|+A|+|-A|) rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:16.24.0.255 IC 5 Average Net Power (|+A|-|-A|) / Average Instantaneous Net Power (|+A|-|-A|)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 2 | current_average_value | double_long | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 3 | last_average_value | double_long | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> port -> target cosem register | 104/105 |  |  |

## 1-0:16.8.0.255 IC 3 Active energy (|+A|-|-A|) / Active energy (|+A|-|-A|) Combined total

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.4.0.255 IC 5 Demand Register 2 - Active energy export (−A)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 2 | current_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 3 | last_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get,Set | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register; reset -> metering_clear -> target persistence | 104/105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |

## 1-0:2.5.0.255 IC 4 Last Average Demand Register 2 - Active energy export (−A)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.6.0.255 IC 4 Maximum Demand Register 6 - Active energy export (−A) / Maximum Demand Register 6 - Active energy export (-A)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.6.1.255 IC 4 Maximum Demand Register 7 - Active energy export (−A) - rate 1 / Maximum Demand Register 7 - Active energy export (-A) - rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.6.2.255 IC 4 Maximum Demand Register 8 - Active energy export (−A) - rate 2 / Maximum Demand Register 8 - Active energy export (-A) - rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.6.3.255 IC 4 Maximum Demand Register 9 - Active energy export (−A) - rate 3 / Maximum Demand Register 9 - Active energy export (-A) - rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.6.4.255 IC 4 Maximum Demand Register 10 - Active energy export (−A) - rate 4 / Maximum Demand Register 10 - Active energy export (-A) - rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.7.0.255 IC 3 Instantaneous active export power (-A)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.8.0.255 IC 3 Active energy export (−A)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.8.1.255 IC 3 Active energy export (−A) rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.8.2.255 IC 3 Active energy export (−A) rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.8.3.255 IC 3 Active energy export (−A) rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:2.8.4.255 IC 3 Active energy export (−A) rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.4.0.255 IC 5 Demand Register 3 - Reactive energy import (+R)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 2 | current_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 3 | last_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get,Set | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register; reset -> metering_clear -> target persistence | 104/105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |

## 1-0:3.5.0.255 IC 4 Last Average Demand Register 3 - Reactive energy import (+R)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.6.0.255 IC 4 Maximum Demand Register 11 - Reactive energy import (+R)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.6.1.255 IC 4 Maximum Demand Register 12 - Reactive energy import (+R) - rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.6.2.255 IC 4 Maximum Demand Register 13 - Reactive energy import (+R) - rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.6.3.255 IC 4 Maximum Demand Register 14 - Reactive energy import (+R) - rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.6.4.255 IC 4 Maximum Demand Register 15 - Reactive energy import (+R) - rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.7.0.255 IC 3 Instantaneous reactive import power (+R)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.8.0.255 IC 3 Reactive energy import (+R) / Reactive energy import (+R) (QI+QII)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.8.1.255 IC 3 Reactive energy (+R) rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.8.2.255 IC 3 Reactive energy (+R) rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.8.3.255 IC 3 Reactive energy (+R) rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:3.8.4.255 IC 3 Reactive energy (+R) rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:31.24.0.255 IC 3 Average current L1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:31.4.0.255 IC 21/5 Supervision monitor 1 - Fuse supervision L1 / Sliding Average current L1 (for fuse supervision)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 2 | thresholds | array[1] | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 3 | monitored_value | value_definition | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 4 | actions | array[1](action_set) | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 2 | current_average_value | double_long_unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 3 | last_average_value | double_long_unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation; reset -> metering_clear -> target persistence | 104/105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 104/105 |  |  |

## 1-0:31.7.0.255 IC 3 Instantaneous current L1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:32.24.0.255 IC 3 Average voltage L1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:32.32.0.255 IC 1 Number of voltage sags in phase L1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 1-0:32.33.0.255 IC 3 Duration of last voltage sag in phase L1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 104/105 |  |  |

## 1-0:32.34.0.255 IC 3 Magnitude of last voltage sag in phase L1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 104/105 |  |  |

## 1-0:32.36.0.255 IC 1 Number of voltage swells in phase L1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |

## 1-0:32.37.0.255 IC 3 Duration of last voltage swell in phase L1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 104/105 |  |  |

## 1-0:32.38.0.255 IC 3 Magnitude of last voltage swell in phase L1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 104/105 |  |  |

## 1-0:32.7.0.255 IC 3 Instantaneous voltage L1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.4.0.255 IC 5 Demand Register 4 - Reactive energy export (-R)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 2 | current_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 3 | last_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get,Set | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register; reset -> metering_clear -> target persistence | 104/105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6a | metering.demand | metering pulses -> domain/metering/demand -> target demand adapter -> domain API -> target cosem demand register | 104/105 |  |  |

## 1-0:4.5.0.255 IC 4 Last Average Demand Register 4 - Reactive energy export (-R)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.6.0.255 IC 4 Maximum Demand Register 16 - Reactive energy export (-R)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.6.1.255 IC 4 Maximum Demand Register 17 - Reactive energy export (-R) - rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.6.2.255 IC 4 Maximum Demand Register 18 - Reactive energy export (-R) - rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.6.3.255 IC 4 Maximum Demand Register 19 - Reactive energy export (-R) - rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.6.4.255 IC 4 Maximum Demand Register 20 - Reactive energy export (-R) - rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> billing/freeze boundary -> target demand adapter -> target cosem extended register; SPI flash; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.7.0.255 IC 3 Instantaneous reactive export power (-R)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.8.0.255 IC 3 Reactive energy export (-R) / Reactive energy export (-R) (QIII+QIV)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.8.1.255 IC 3 Reactive energy (-R) rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.8.2.255 IC 3 Reactive energy (-R) rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.8.3.255 IC 3 Reactive energy (-R) rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:4.8.4.255 IC 3 Reactive energy (-R) rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:5.8.0.255 IC 3 Reactive energy QI (+Ri)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:5.8.1.255 IC 3 Reactive energy (QI) rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:5.8.2.255 IC 3 Reactive energy (QI) rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:5.8.3.255 IC 3 Reactive energy (QI) rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:5.8.4.255 IC 3 Reactive energy (QI) rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:51.24.0.255 IC 3 Average current L2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 105 |  |  |

## 1-0:51.4.0.255 IC 21/5 Supervision monitor 2 - Fuse supervision L2 / Sliding Average current L2 (for fuse supervision)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 2 | thresholds | array[1] | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 3 | monitored_value | value_definition | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 4 | actions | array[1](action_set) | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 2 | current_average_value | double_long_unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 3 | last_average_value | double_long_unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation; reset -> metering_clear -> target persistence | 105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |

## 1-0:51.7.0.255 IC 3 Instantaneous current L2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 105 |  |  |

## 1-0:52.24.0.255 IC 3 Average voltage L2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 105 |  |  |

## 1-0:52.32.0.255 IC 1 Number of voltage sags in phase L2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |

## 1-0:52.33.0.255 IC 3 Duration of last voltage sag in phase L2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 105 |  |  |

## 1-0:52.34.0.255 IC 3 Magnitude of last voltage sag in phase L2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 105 |  |  |

## 1-0:52.36.0.255 IC 1 Number of voltage swells in phase L2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |

## 1-0:52.37.0.255 IC 3 Duration of last voltage swell in phase L2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 105 |  |  |

## 1-0:52.38.0.255 IC 3 Magnitude of last voltage swell in phase L2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 105 |  |  |

## 1-0:52.7.0.255 IC 3 Instantaneous voltage L2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 105 |  |  |

## 1-0:6.8.0.255 IC 3 Reactive energy QII (+Rc)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:6.8.1.255 IC 3 Reactive energy (QII) rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:6.8.2.255 IC 3 Reactive energy (QII) rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:6.8.3.255 IC 3 Reactive energy (QII) rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:6.8.4.255 IC 3 Reactive energy (QII) rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:7.8.0.255 IC 3 Reactive energy QIII (-Ri)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:7.8.1.255 IC 3 Reactive energy (QIII) rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:7.8.2.255 IC 3 Reactive energy (QIII) rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:7.8.3.255 IC 3 Reactive energy (QIII) rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:7.8.4.255 IC 3 Reactive energy (QIII) rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:71.24.0.255 IC 3 Average current L3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 105 |  |  |

## 1-0:71.4.0.255 IC 21/5 Supervision monitor 3 - Fuse supervision L3 / Sliding Average current L3 (for fuse supervision)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 2 | thresholds | array[1] | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 3 | monitored_value | value_definition | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 4 | actions | array[1](action_set) | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 2 | current_average_value | double_long_unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 3 | last_average_value | double_long_unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation; reset -> metering_clear -> target persistence | 105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6c | metering+load_control | fuse supervision; class 21 monitor and class 5 sliding average share the OBIS; resolve before implementation | 105 |  |  |

## 1-0:71.7.0.255 IC 3 Instantaneous current L3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 105 |  |  |

## 1-0:72.24.0.255 IC 3 Average voltage L3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 105 |  |  |

## 1-0:72.32.0.255 IC 1 Number of voltage sags in phase L3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |

## 1-0:72.33.0.255 IC 3 Duration of last voltage sag in phase L3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 105 |  |  |

## 1-0:72.34.0.255 IC 3 Magnitude of last voltage sag in phase L3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 105 |  |  |

## 1-0:72.36.0.255 IC 1 Number of voltage swells in phase L3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |

## 1-0:72.37.0.255 IC 3 Duration of last voltage swell in phase L3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 105 |  |  |

## 1-0:72.38.0.255 IC 3 Magnitude of last voltage swell in phase L3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6b | events | 计量/板级输入(infra/board) -> domain/events detectors -> target event adapter -> target cosem alarm/event/counter -> dlms GET or PUSH; EEPROM/SPI flash; reset -> profile/log reset | 105 |  |  |

## 1-0:72.7.0.255 IC 3 Instantaneous voltage L3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 105 |  |  |

## 1-0:8.8.0.255 IC 3 Reactive energy QIV (-Rc)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:8.8.1.255 IC 3 Reactive energy (QIV) rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:8.8.2.255 IC 3 Reactive energy (QIV) rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:8.8.3.255 IC 3 Reactive energy (QIV) rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:8.8.4.255 IC 3 Reactive energy (QIV) rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_* | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | pulse/计量前端(infra/board) -> domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register -> dlms GET; persistence target/persistence/legacy_energy_*; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.4.0.255 IC 5 Demand Register 5 - Apparent energy import (+VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 2 | current_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 3 | last_average_value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 4 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 5 | status | unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 6 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 7 | start_time_current | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 8 | period | double_long_unsigned | -- | -- | Get,Set | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| attribute | 9 | number_of_periods | long_unsigned | -- | -- | Get,Set | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register; reset -> metering_clear -> target persistence | 104/105 |  |  |
| method | 2 | next_period |  | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem demand register | 104/105 |  |  |

## 1-0:9.5.0.255 IC 4 Last Average Demand Register 5 - Apparent energy import (+VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand | domain/metering/demand -> target demand adapter -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.6.0.255 IC 4 Maximum Demand Register 21 - Apparent energy import (+VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.6.1.255 IC 4 Maximum Demand Register 22 - Apparent energy import (+VA) - rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.6.2.255 IC 4 Maximum Demand Register 23 - Apparent energy import (+VA) - rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.6.3.255 IC 4 Maximum Demand Register 24 - Apparent energy import (+VA) - rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.6.4.255 IC 4 Maximum Demand Register 25 - Apparent energy import (+VA) - rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 4 | status | unsigned | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| attribute | 5 | capture_time | octet_string | -- | -- | Get | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | -- | 6a | metering.demand+freeze | domain/metering/demand -> freeze boundary -> target demand adapter -> target cosem extended register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.7.0.255 IC 3 Instantaneous apparent import power (+VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.8.0.255 IC 3 Apparent energy import (+VA)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.8.1.255 IC 3 Apparent energy import (+VA) rate 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.8.2.255 IC 3 Apparent energy import (+VA) rate 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.8.3.255 IC 3 Apparent energy import (+VA) rate 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:9.8.4.255 IC 3 Apparent energy import (+VA) rate 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | double_long_unsigned | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering | domain/metering energy ledger -> target metering_energy_adapter -> domain/metering energy API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:90.7.0.255 IC 3 Instantaneous current (sum over all phases)

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 2 | value | long_unsigned | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| attribute | 3 | scaler_unit | scal_unit_type | -- | -- | Get | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | -- | 6a | metering.measurement | RN8209/ADC -> infra/board -> target metering adapter -> domain/metering instantaneous API -> target cosem register; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:96.10.1.255 IC 1 Profile status - Power Quality Profile

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | events/freeze | PQ profile status alias used by the object model; IP profile uses 0-0:96.10.4.255 | 104/105 |  |  |
| attribute | 2 | value | unsigned | -- | -- | Get | 6b | events/freeze | PQ profile status alias used by the object model; IP profile uses 0-0:96.10.4.255 | 104/105 |  |  |

## 1-0:99.1.0.255 IC 7 Load profile with period 1 / Load profile with period 1 i.e. General Load Profile

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2..*](capture_object_definition) | -- | -- | Get,Set | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get,Set | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get,Set | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:99.14.0.255 IC 7 Power Quality Profile

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | events+freeze | power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | events+freeze | power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 5 | events+freeze | power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get,Set | 5 | events+freeze | power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | events+freeze | power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | events+freeze | power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | events+freeze | power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get,Set | 5 | events+freeze | power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 5 | events+freeze | power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile; reset -> profile/log reset | 104/105 |  |  |

## 1-0:99.2.0.255 IC 7 Load profile with period 2 / Load profile with period 2 i.e. Daily Values Profile

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2..*](capture_object_definition) | -- | -- | Get,Set | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get,Set | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get,Set | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile | 104/105 |  |  |
| method | 1 | reset |  | -- | -- | Action | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile; reset -> metering_clear -> target persistence | 104/105 |  |  |

## 1-0:99.97.0.255 IC 7 Power Failure Event Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 2 | buffer | array | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 3 | capture_objects | array[2](capture_object_definition) | -- | -- | Get,Set | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 4 | capture_period | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 5 | sort_method | enum | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 6 | sort_object | capture_object_definition | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 7 | entries_in_use | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| attribute | 8 | profile_entries | double_long_unsigned | -- | -- | Get | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read | 104/105 |  |  |
| method | 1 | reset | integer | -- | -- | Action | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; reset -> profile/log reset | 104/105 |  |  |

## 1-1:0.2.0.255 IC 1 Active firmware identifier 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | upgrade | firmware version/signature -> target flash/bootloader | 104/105 |  |  |
| attribute | 2 | value | octet_string | -- | -- | Get | 6b | upgrade | firmware version/signature -> target flash/bootloader | 104/105 |  |  |

## 1-1:0.2.8.255 IC 1 Active firmware signature 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | upgrade | firmware version/signature -> target flash/bootloader | 104/105 |  |  |
| attribute | 2 | value | octet_string | -- | -- | Get | 6b | upgrade | firmware version/signature -> target flash/bootloader | 104/105 |  |  |

## 1-2:0.2.0.255 IC 1 Active firmware identifier 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | upgrade | firmware version/signature -> target flash/bootloader | 104/105 |  |  |
| attribute | 2 | value | octet_string | -- | -- | Get | 6b | upgrade | firmware version/signature -> target flash/bootloader | 104/105 |  |  |

## 1-2:0.2.8.255 IC 1 Active firmware signature 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| attribute | 1 | logical_name | octet_string[6] | -- | -- | Get | 6b | upgrade | firmware version/signature -> target flash/bootloader | 104/105 |  |  |
| attribute | 2 | value | octet_string | -- | -- | Get | 6b | upgrade | firmware version/signature -> target flash/bootloader | 104/105 |  |  |

## 0-0:21.0.1.255 IC 7 General display

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 6c | display | target cosem display list -> domain/display -> target LCD; optional; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-0:21.0.2.255 IC 7 Alternate display

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 6c | display | target cosem display list -> domain/display -> target LCD; optional; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-0:98.1.0.255 IC 7 Data of billing period 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | freeze | domain/freeze planner -> target freeze adapter -> target profile billing buffer(SPI flash) -> target cosem profile -> dlms selective read; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-0:99.98.0.255 IC 7 Standard Event Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-0:99.98.1.255 IC 7 Fraud Detection Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-0:99.98.2.255 IC 7 Disconnector Control Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-0:99.98.3.255 IC 7 M-Bus Event Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-0:99.98.4.255 IC 7 Power Quality Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-0:99.98.5.255 IC 7 Communication Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-0:99.98.6.255 IC 7 Communication Details Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-1:24.3.0.255 IC 7 M-Bus Master Load profile for channel 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-1:24.5.0.255 IC 7 M-Bus Master Control log object 1

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-2:24.3.0.255 IC 7 M-Bus Master Load profile for channel 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-2:24.5.0.255 IC 7 M-Bus Master Control log object 2

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-3:24.3.0.255 IC 7 M-Bus Master Load profile for channel 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-3:24.5.0.255 IC 7 M-Bus Master Control log object 3

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-4:24.3.0.255 IC 7 M-Bus Master Load profile for channel 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-4:24.5.0.255 IC 7 M-Bus Master Control log object 4

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 9 | m-bus | target cosem M-Bus objects -> target M-Bus master/wireless driver -> M-Bus port; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 1-0:99.1.0.255 IC 7 Load profile with period 1 / Load profile with period 1 i.e. General Load Profile

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 1-0:99.14.0.255 IC 7 Power Quality Profile

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | events+freeze | power-quality detectors -> domain/events -> target profile capture -> target profile(SPI flash) -> target cosem PQ profile; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 1-0:99.2.0.255 IC 7 Load profile with period 2 / Load profile with period 2 i.e. Daily Values Profile

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | metering+freeze | scheduler -> domain/metering energy ledger -> target profile capture -> target profile(SPI flash) -> target cosem profile; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 1-0:99.97.0.255 IC 7 Power Failure Event Log

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 2 | capture | integer | -- | -- | -- | 5 | events/freeze | domain/events or profile scheduler -> target log/profile store(SPI flash) -> target cosem IC7 -> dlms selective read; capture -> append profile entry | 104/105 |  | optional in Blue Book, required by IDIS 7.6 |

## 0-0:21.0.1.255 IC 7 General display

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 3 | get_buffer_by_range | integer | -- | -- | -- | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  | mandatory in Profile Generic v0 |
| method | 4 | get_buffer_by_index | integer | -- | -- | -- | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  | mandatory in Profile Generic v0 |

## 0-0:21.0.2.255 IC 7 Alternate display

| 类型 | id | 名称 | 类型 | Public | Preest | Mgmt | 阶段 | domain | 生命周期与组件层次 | 设备 | medium | 备注 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| method | 3 | get_buffer_by_range | integer | -- | -- | -- | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  | mandatory in Profile Generic v0 |
| method | 4 | get_buffer_by_index | integer | -- | -- | -- | 6c | display | target cosem display list -> domain/display -> target LCD; optional | 104/105 |  | mandatory in Profile Generic v0 |
