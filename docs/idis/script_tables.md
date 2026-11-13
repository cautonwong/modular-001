# IDIS P3 Script Table 全清单

共 67 条脚本动作。service_id 1 = SET，2 = ACTION。


## 0-0:10.0.100.255 Tariffication script table

| script | service | class | target | member | param | optional | 来源 | 备注 |
|---|---|---|---|---|---|---|---|---|
| 1 | 1 | 6 | `0-0:14.0.1.255` | attribute 4 | * | no | OM 0-0:10.0.100.255 | active_mask selector |
| 1 | 1 | 6 | `0-0:14.0.2.255` | attribute 4 | * | no | OM 0-0:10.0.100.255 | active_mask selector |
| 1 | 1 | 70 | `0-1:96.3.10.255` | attribute 3 | [1..2] | no | OM 0-0:10.0.100.255 | load control state |
| 2 | 1 | 6 | `0-0:14.0.1.255` | attribute 4 | * | no | OM 0-0:10.0.100.255 | active_mask selector |
| 2 | 1 | 6 | `0-0:14.0.2.255` | attribute 4 | * | no | OM 0-0:10.0.100.255 | active_mask selector |
| 2 | 1 | 70 | `0-1:96.3.10.255` | attribute 3 | [1..2] | no | OM 0-0:10.0.100.255 | load control state |
| 3 | 1 | 6 | `0-0:14.0.1.255` | attribute 4 | * | no | OM 0-0:10.0.100.255 | active_mask selector |
| 3 | 1 | 6 | `0-0:14.0.2.255` | attribute 4 | * | no | OM 0-0:10.0.100.255 | active_mask selector |
| 3 | 1 | 70 | `0-1:96.3.10.255` | attribute 3 | [1..2] | no | OM 0-0:10.0.100.255 | load control state |
| 4 | 1 | 6 | `0-0:14.0.1.255` | attribute 4 | * | no | OM 0-0:10.0.100.255 | active_mask selector |
| 4 | 1 | 6 | `0-0:14.0.2.255` | attribute 4 | * | no | OM 0-0:10.0.100.255 | active_mask selector |
| 4 | 1 | 70 | `0-1:96.3.10.255` | attribute 3 | [1..2] | no | OM 0-0:10.0.100.255 | load control state |

## 0-0:10.0.1.255 MDI reset / end of billing period

| script | service | class | target | member | param | optional | 来源 | 备注 |
|---|---|---|---|---|---|---|---|---|
| 1 | 2 | 7 | `0-0:98.1.0.255` | method 2 | ? | no | IP 7.6 / Blue Book 4.3.6 | working assumption: capture method; exact action list not printed |

## 0-0:10.0.106.255 Disconnector script table

| script | service | class | target | member | param | optional | 来源 | 备注 |
|---|---|---|---|---|---|---|---|---|
| 1 | 1 | 70 | `0-0:96.3.10.255` | attribute 3 | 2 | no | IP 6.5.1 / OM |  |
| 2 | 1 | 70 | `0-0:96.3.10.255` | attribute 3 | 1 | no | IP 6.5.1 / OM |  |
| 3 | 2 | 70 | `0-0:96.3.10.255` | method 1 | 0 | no | IP 6.5.1 / OM |  |
| 4 | 2 | 70 | `0-0:96.3.10.255` | method 2 | 0 | no | IP 6.5.1 / OM |  |

## 0-0:10.0.103.255 Load Management script table

| script | service | class | target | member | param | optional | 来源 | 备注 |
|---|---|---|---|---|---|---|---|---|
| 1 | 1 | 70 | `0-1:96.3.10.255` | attribute 3 | 2 | no | IP 6.8.1 / OM |  |
| 2 | 1 | 70 | `0-1:96.3.10.255` | attribute 3 | 1 | no | IP 6.8.1 / OM |  |
| 3 | 2 | 70 | `0-1:96.3.10.255` | method 1 | 0 | no | IP 6.8.1 / OM |  |
| 4 | 2 | 70 | `0-1:96.3.10.255` | method 2 | 0 | no | IP 6.8.1 / OM |  |
| 5 | 1 | 70 | `0-2:96.3.10.255` | attribute 3 | 2 | relay 2 optional | IP 6.8.1 / OM |  |
| 6 | 1 | 70 | `0-2:96.3.10.255` | attribute 3 | 1 | relay 2 optional | IP 6.8.1 / OM |  |
| 7 | 2 | 70 | `0-2:96.3.10.255` | method 1 | 0 | relay 2 optional | IP 6.8.1 / OM |  |
| 8 | 2 | 70 | `0-2:96.3.10.255` | method 2 | 0 | relay 2 optional | IP 6.8.1 / OM |  |

## 0-0:10.0.107.255 Predefined Scripts - Image activation

| script | service | class | target | member | param | optional | 来源 | 备注 |
|---|---|---|---|---|---|---|---|---|
| 1 | 2 | 18 | `0-0:44.0.0.255` | method 4 | ? | no | IP 6.9 / OM | parameter and exact action not printed |

## 0-0:10.0.108.255 Push script table

| script | service | class | target | member | param | optional | 来源 | 备注 |
|---|---|---|---|---|---|---|---|---|
| 1 | 2 | 40 | `0-1:25.9.0.255` | method 1 | 0 | no | IP 7.8 / OM | IP table prints 715/815; 15 is a footnote, script ids are 7 and 8 |
| 2 | 2 | 40 | `0-2:25.9.0.255` | method 1 | 0 | no | IP 7.8 / OM | IP table prints 715/815; 15 is a footnote, script ids are 7 and 8 |
| 3 | 2 | 40 | `0-3:25.9.0.255` | method 1 | 0 | no | IP 7.8 / OM | IP table prints 715/815; 15 is a footnote, script ids are 7 and 8 |
| 4 | 2 | 40 | `0-4:25.9.0.255` | method 1 | 0 | no | IP 7.8 / OM | IP table prints 715/815; 15 is a footnote, script ids are 7 and 8 |
| 5 | 2 | 40 | `0-0:25.9.0.255` | method 1 | 0 | no | IP 7.8 / OM | IP table prints 715/815; 15 is a footnote, script ids are 7 and 8 |
| 6 | 2 | 40 | `0-7:25.9.0.255` | method 1 | 0 | no | IP 7.8 / OM | IP table prints 715/815; 15 is a footnote, script ids are 7 and 8 |
| 7 | 2 | 40 | `0-5:25.9.0.255` | method 1 | 0 | 7/8 optional | IP 7.8 / OM | IP table prints 715/815; 15 is a footnote, script ids are 7 and 8 |
| 8 | 2 | 40 | `0-6:25.9.0.255` | method 1 | 0 | 7/8 optional | IP 7.8 / OM | IP table prints 715/815; 15 is a footnote, script ids are 7 and 8 |

## 0-0:10.0.111.255 IDIS function control script table

| script | service | class | target | member | param | optional | 来源 | 备注 |
|---|---|---|---|---|---|---|---|---|
| 1 | 2 | 122 | `0-0:44.1.0.255` | method 1 | {{"LPCAP_1",true},{"LPCAP_2",true}} | no | IP 6.13.4 / OM |  |
| 2 | 2 | 122 | `0-0:44.1.0.255` | method 1 | {{"LPCAP_1",false},{"LPCAP_2",false}} | no | IP 6.13.4 / OM |  |
| 3 | 2 | 122 | `0-0:44.1.0.255` | method 1 | {{"LPCAP_1",true}} | no | IP 6.13.4 / OM |  |
| 4 | 2 | 122 | `0-0:44.1.0.255` | method 1 | {{"LPCAP_1",false}} | no | IP 6.13.4 / OM |  |
| 5 | 2 | 122 | `0-0:44.1.0.255` | method 1 | {{"LPCAP_2",true}} | no | IP 6.13.4 / OM |  |
| 6 | 2 | 122 | `0-0:44.1.0.255` | method 1 | {{"LPCAP_2",false}} | no | IP 6.13.4 / OM |  |
| 7 | 2 | 122 | `0-0:44.1.0.255` | method 1 | {{"IF_LO_2W",true}} | no | IP 6.13.4 / OM |  |
| 8 | 2 | 122 | `0-0:44.1.0.255` | method 1 | {{"IF_LO_2W",false}} | no | IP 6.13.4 / OM |  |

## 0-1:10.0.106.255 M-Bus Disconnector script table

| script | service | class | target | member | param | optional | 来源 | 备注 |
|---|---|---|---|---|---|---|---|---|
| 1 | 1 | 70 | `0-1:24.4.0.255` | attribute 3 | 2 | no | IP 6.5.2 | M-Bus extension |
| 2 | 1 | 70 | `0-1:24.4.0.255` | attribute 3 | 1 | no | IP 6.5.2 | M-Bus extension |
| 3 | 2 | 70 | `0-1:24.4.0.255` | method 1 | 0 | no | IP 6.5.2 | M-Bus extension |
| 4 | 2 | 70 | `0-1:24.4.0.255` | method 2 | 0 | no | IP 6.5.2 | M-Bus extension |
| 5 | 1 | 70 | `0-2:24.4.0.255` | attribute 3 | 2 | no | IP 6.5.2 | M-Bus extension |
| 6 | 1 | 70 | `0-2:24.4.0.255` | attribute 3 | 1 | no | IP 6.5.2 | M-Bus extension |
| 7 | 2 | 70 | `0-2:24.4.0.255` | method 1 | 0 | no | IP 6.5.2 | M-Bus extension |
| 8 | 2 | 70 | `0-2:24.4.0.255` | method 2 | 0 | no | IP 6.5.2 | M-Bus extension |
| 9 | 1 | 70 | `0-3:24.4.0.255` | attribute 3 | 2 | no | IP 6.5.2 | M-Bus extension |
| 10 | 1 | 70 | `0-3:24.4.0.255` | attribute 3 | 1 | no | IP 6.5.2 | M-Bus extension |
| 11 | 2 | 70 | `0-3:24.4.0.255` | method 1 | 0 | no | IP 6.5.2 | M-Bus extension |
| 12 | 2 | 70 | `0-3:24.4.0.255` | method 2 | 0 | no | IP 6.5.2 | M-Bus extension |
| 13 | 1 | 70 | `0-4:24.4.0.255` | attribute 3 | 2 | no | IP 6.5.2 | M-Bus extension |
| 14 | 1 | 70 | `0-4:24.4.0.255` | attribute 3 | 1 | no | IP 6.5.2 | M-Bus extension |
| 15 | 2 | 70 | `0-4:24.4.0.255` | method 1 | 0 | no | IP 6.5.2 | M-Bus extension |
| 16 | 2 | 70 | `0-4:24.4.0.255` | method 2 | 0 | no | IP 6.5.2 | M-Bus extension |

## 0-1:10.0.111.255 M-Bus function control script table

| script | service | class | target | member | param | optional | 来源 | 备注 |
|---|---|---|---|---|---|---|---|---|
| 1 | 2 | 122 | `0-1:44.1.0.255` | method 1 | {{"LPCAP_M1",true}} | no | IP 6.13.5 | M-Bus extension |
| 2 | 2 | 122 | `0-1:44.1.0.255` | method 1 | {{"LPCAP_M1",false}} | no | IP 6.13.5 | M-Bus extension |
| 3 | 2 | 122 | `0-1:44.1.0.255` | method 1 | {{"LPCAP_M2",true}} | no | IP 6.13.5 | M-Bus extension |
| 4 | 2 | 122 | `0-1:44.1.0.255` | method 1 | {{"LPCAP_M2",false}} | no | IP 6.13.5 | M-Bus extension |
| 5 | 2 | 122 | `0-1:44.1.0.255` | method 1 | {{"LPCAP_M3",true}} | no | IP 6.13.5 | M-Bus extension |
| 6 | 2 | 122 | `0-1:44.1.0.255` | method 1 | {{"LPCAP_M3",false}} | no | IP 6.13.5 | M-Bus extension |
| 7 | 2 | 122 | `0-1:44.1.0.255` | method 1 | {{"LPCAP_M4",true}} | no | IP 6.13.5 | M-Bus extension |
| 8 | 2 | 122 | `0-1:44.1.0.255` | method 1 | {{"LPCAP_M4",false}} | no | IP 6.13.5 | M-Bus extension |

## 0-b:10.0.110.255 M-Bus profile control script table

| script | service | class | target | member | param | optional | 来源 | 备注 |
|---|---|---|---|---|---|---|---|---|
| ? |  | 9 | `` |   | ? | yes | IP Table 7 / extension M | contents not printed; confirm with vendor |

## 待确认

1. MDI reset / end of billing period 脚本 1 的动作列表没有在文档里打印，只有触发关系。
2. Image activation 脚本 1 的方法参数没有在文档里打印。
3. 费率脚本表的 `*` 和 `[1..2]` 是范围占位，真实掩码要按 CTI 和费率表确认。
4. M-Bus profile control script table `0-b:10.0.110.255` 的脚本内容没有打印。
5. PUSH 脚本号 7 和 8 是可选脚本。IP profile 表里的 715/815 是 7/8 加脚注 15。
