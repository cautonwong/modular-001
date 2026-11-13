# IDIS P3 全部 OBIS 清单

共 362 个唯一具体 OBIS。每行都来自两份 IDIS 文本，合并了对象表、扩展表和 IP profile。

| OBIS | IC | 名称 | 来源 | 104/105 | 状态 | 备注 |
|---|---|---|---|---|---|---|
| `0-0:1.0.0.255` | 8 | Clock | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:10.0.1.255` | 9 | Predefined Scripts - MDI reset / end of billing period | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:10.0.100.255` | 9 | Tariffication script table | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:10.0.103.255` | 9 | Load Mgmt script table | object-model | M-L/M-L | defined |  |
| `0-0:10.0.106.255` | 9 | Disconnector script table | object-model+extension-D | M-D/M-D | defined |  |
| `0-0:10.0.107.255` | 9 | Predefined Scripts - Image activation | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:10.0.108.255` | 9 | Push script table | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-0:10.0.111.255` | 9,19 | IDIS function control script table | object-model+ip-profile-table-7 | M/M | conflict | IP profile Table 7 prints IC 19; object model and the name require IC 9 |
| `0-0:11.0.0.255` | 11 | Special Days Table | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:11.0.1.255` | 11 | Disconnect Control Special Days Table | object-model+extension-D | M-D/M-D | defined |  |
| `0-0:11.0.2.255` | 11 | Load Mgmt Special Days Table | object-model | M-L/M-L | defined |  |
| `0-0:13.0.0.255` | 20 | Activity Calendar | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:13.0.1.255` | 20 | Disconnect Control Activity Calendar | object-model+extension-D | M-D/M-D | defined |  |
| `0-0:13.0.2.255` | 20 | Load Mgmt Activity Calendar | object-model | M-L/M-L | defined |  |
| `0-0:14.0.1.255` | 6 | Register activation - Energy | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:14.0.2.255` | 6 | Register activation - Maximum Demand | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:15.0.0.255` | 22 | End of billing period 1 scheduler | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:15.0.1.255` | 22 | Disconnect control scheduler | object-model+extension-D | M-D/M-D | defined |  |
| `0-0:15.0.2.255` | 22 | Image transfer activation scheduler | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:15.0.7.255` | 22 | IDIS function control scheduler | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:16.1.0.255` | 21 | Alarm Monitor 1 / Alarm monitor 1 | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-0:16.1.1.255` | 21 | Alarm Monitor 2 / Alarm monitor 2 | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-0:17.0.0.255` | 71 | Limiter | object-model+extension-D | M-D/M-D | defined |  |
| `0-0:2.0.0.255` | 27 | Modem configuration | object-model+ip-profile-table-8-11 | M-G/M-G | defined |  |
| `0-0:2.1.0.255` | 29 | Auto connect | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-0:2.2.0.255` | 28 | Auto answer | object-model+ip-profile-table-8-11 | M-G/M-G | defined |  |
| `0-0:2.2.1.255` | 29 | Auto connect (IP profile 8.3 typo) | ip-profile-reference |  | typo | IP profile 8.3 typo; object model has 0-0:2.1.0.255 |
| `0-0:20.0.0.255` | 19 | IEC local port setup - IEC Optical port | object-model | O/O | defined |  |
| `0-0:21.0.1.255` | 7 | General display | ip-profile-reference |  | ip-only | IP profile 6.11.2 |
| `0-0:21.0.2.255` | 7 | Alternate display | ip-profile-reference |  | ip-only | IP profile 6.11.2 |
| `0-0:22.0.0.255` | 23 | IEC HDLC setup - HDLC Optical port | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:24.6.0.255` | 74 | M-Bus master port setup 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-0:25.0.0.255` | 41 | TCP-UDP setup | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-0:25.1.0.255` | 42 | IPv4 setup | object-model+ip-profile-table-8-11 | M-I4/M-I4 | defined |  |
| `0-0:25.10.0.255` | 100 | NTP setup | object-model | O/O | defined |  |
| `0-0:25.2.0.255` | 43 | MAC address setup M-E|M-G3 M-E|M-G3 | object-model+ip-profile-table-8-11 | / | defined |  |
| `0-0:25.3.0.255` | 44 | PPP setup | object-model+ip-profile-table-8-11 | M-G/M-G | defined |  |
| `0-0:25.4.0.255` | 45 | GPRS modem setup | object-model+ip-profile-table-8-11 | M-G/M-G | defined |  |
| `0-0:25.6.0.255` | 47 | GSM Diagonstic / GSM diagnostic | object-model+ip-profile-table-8-11 | M-G/M-G | defined |  |
| `0-0:25.7.0.255` | 48 | IPv6 setup | object-model+ip-profile-table-8-11 | M-I6/M-I6 | defined |  |
| `0-0:25.9.0.255` | 40 | Push setup - On Connectivity | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-0:29.0.0.255` | 90 | G3-PLC MAC layer counters | object-model+ip-profile-table-8-11 | M-G3/M-G3 | defined |  |
| `0-0:29.1.0.255` | 91 | G3-PLC MAC setup | object-model+ip-profile-table-8-11 | M-G3/M-G3 | defined |  |
| `0-0:29.2.0.255` | 92 | G3-PLC MAC 6LoWPAN adaptation layer setup | object-model+ip-profile-table-8-11 | M-G3/M-G3 | defined |  |
| `0-0:40.0.0.255` | 15 | Current association | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:41.0.0.255` | 17 | SAP Assignment | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:42.0.0.255` | 1 | COSEM logical device name | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:43.0.0.255` | 64 | Security setup | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:43.0.1.255` | 64 | Security setup - Consumer Information | object-model | M-C/M-C | defined |  |
| `0-0:43.1.0.255` | 1 | Security - Receive frame counter - unicast key | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:43.1.1.255` | 1 | Security - Receive frame counter - broadcast key | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:44.0.0.255` | 18 | Image transfer | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:44.1.0.255` | 122 | IDIS function control | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.1.0.255` | 1 | Device ID 1, manufacturing number | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.1.1.255` | 1 | Device ID 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.1.2.255` | 1 | Device ID 3 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.1.3.255` | 1 | Device ID 4 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.1.4.255` | 1 | Device ID 5 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.1.5.255` | 1 | Device ID 6, IDIS certification number / Device ID 6: IDIS certification number | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.10.1.255` | 1 | Profile status - Load profile with period 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.10.2.255` | 1 | Profile status - Load profile with period 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.10.4.255` | 1 | Power Quality Profile status | ip-profile-table-7+ip-profile-reference |  | ip-only | object model prints 1-0:96.10.1.255; use this OBIS |
| `0-0:96.11.0.255` | 1 | Event Object - Standard Event Log | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.11.1.255` | 1 | Event Object - Fraud Detection Log | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.11.2.255` | 1 | Event Object - Disconnector Control log | object-model+extension-D | M-D/M-D | defined |  |
| `0-0:96.11.3.255` | 1 | Event Object - M-Bus Event Log | object-model+extension-M | M-M/M-M | defined |  |
| `0-0:96.11.4.255` | 1 | Event Object - Power Quality Log | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.11.5.255` | 1 | Event Object - Communication Log | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.11.6.255` | 1 | Event Object - Communication Details Log / Event Object – Communication Details Log | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.13.0.255` | 1 | Consumer Message Text - Consumer Information | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.13.1.255` | 1 | Consumer Message Code - Meter Display | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.14.0.255` | 1 | Currently active energy tariff | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.15.0.255` | 1 | Event Counter Object 1 - E-Meter Maintenance Total / Event Counter Object 1 – E-Meter Global Total | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.15.1.255` | 1 | Event Counter Object 2 - E-Meter Configuration Total / Event Counter Object 2 – E-Meter Billing Total | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.15.10.255` | 1 | Event Counter Object 11 – M-Bus Device 4 Billing Total | object-model+extension-M | M-M/M-M | defined |  |
| `0-0:96.15.11.255` | 1 | Event Counter Object 12 – M-Bus Device 4 Load Profile Reading Total | object-model+extension-M | M-M/M-M | defined |  |
| `0-0:96.15.2.255` | 1 | Event Counter Object 3 – E-Meter Billing Total / Event Counter Object 3 - E-Meter Load Profile Reading Total | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.15.3.255` | 1 | Event Counter Object 4 – E-Meter Load Profile Reading Total | object-model | M/M | defined |  |
| `0-0:96.15.4.255` | 1 | Event Counter Object 5 – M-Bus Device 1 Billing Total | object-model+extension-M | M-M/M-M | defined |  |
| `0-0:96.15.5.255` | 1 | Event Counter Object 6 – M-Bus Device 1 Load Profile Reading Total | object-model+extension-M | M-M/M-M | defined |  |
| `0-0:96.15.6.255` | 1 | Event Counter Object 7 – M-Bus Device 2 Billing Total | object-model+extension-M | M-M/M-M | defined |  |
| `0-0:96.15.7.255` | 1 | Event Counter Object 8 – M-Bus Device 2 Load Profile Reading Total | object-model+extension-M | M-M/M-M | defined |  |
| `0-0:96.15.8.255` | 1 | Event Counter Object 9 – M-Bus Device 3 Billing Total | object-model+extension-M | M-M/M-M | defined |  |
| `0-0:96.15.9.255` | 1 | Event Counter Object 10 – M-Bus Device 3 Load Profile Reading Total | object-model+extension-M | M-M/M-M | defined |  |
| `0-0:96.3.10.255` | 70 | Disconnect control | object-model+extension-D | M-D/M-D | defined |  |
| `0-0:96.7.19.255` | 3 | Duration of last long power failure in any phase | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.7.20.255` | 3 | Time threshold for long power failure | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.7.21.255` | 1 | Number of power failures in any phase | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:96.7.9.255` | 1 | Number of long power failures in any phase | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:97.97.0.255` | 1 | Error Register / Error Register14 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:97.98.0.255` | 1 | Alarm Register 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:97.98.1.255` | 1 | Alarm Register 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:97.98.10.255` | 1 | Alarm Filter 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:97.98.11.255` | 1 | Alarm Filter 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:97.98.20.255` | 1 | Alarm Descriptor 1 | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-0:97.98.21.255` | 1 | Alarm Descriptor 2 | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-0:98.1.0.255` | 7 | Data of billing period 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:99.98.0.255` | 7 | Standard Event Log | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:99.98.1.255` | 7 | Fraud Detection Log | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:99.98.2.255` | 7 | Disconnector Control Log | object-model+extension-D | M-D/M-D | defined |  |
| `0-0:99.98.3.255` | 7 | M-Bus Event Log | object-model+extension-M | M-M/M-M | defined |  |
| `0-0:99.98.4.255` | 7 | Power Quality Log | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:99.98.5.255` | 7 | Communication Log | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-0:99.98.6.255` | 7 | Communication Details Log | object-model+ip-profile-table-7 | M/M | defined |  |
| `0-1:10.0.106.255` | 9 | M-Bus Disconnector script table | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:10.0.111.255` | 9 | M-Bus function control script table | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:11.0.1.255` | 11 | M-Bus Disconnect Control Special Days Table | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:13.0.1.255` | 20 | M-Bus Disconnect Control Activity Calendar | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:15.0.1.255` | 22 | M-Bus Disconnect control scheduler | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:15.0.4.255` | 22 | Push action scheduler - Interval_1 | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-1:15.0.7.255` | 22 | M-Bus function control scheduler | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:20.0.0.255` | 19 | IEC local port setup - consumer information interface | ip-profile-reference |  | ip-only | IP profile 6.11.1.2.1 |
| `0-1:22.0.0.255` | 23 | IEC HDLC setup - Consumer Information Interface | object-model | M-C/M-C | defined |  |
| `0-1:24.1.0.255` | 72 | M-Bus client channel 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:24.2.1.255` | 4 | M-Bus Value channel 1, instance 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:24.2.2.255` | 4 | M-Bus Value channel 1, instance 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:24.2.3.255` | 4 | M-Bus Value channel 1, instance 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:24.2.4.255` | 4 | M-Bus Value channel 1, instance 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:24.2.5.255` | 4 | M-Bus Value channel 1, instance 5 | object-model | M-M/M-M | defined |  |
| `0-1:24.2.5.256` | 4 | M-Bus Value channel 1, instance 5 / OBIS with invalid field 256 | extension-M+text-reference | M-M | invalid | field 256 is invalid; corrected row uses 0-1:24.2.5.255 |
| `0-1:24.2.6.255` | 4 | M-Bus Value channel 1, instance 6 | object-model | M-M/M-M | defined |  |
| `0-1:24.2.6.256` | 4 | M-Bus Value channel 1, instance 6 / OBIS with invalid field 256 | extension-M+text-reference | M-M | invalid | field 256 is invalid; corrected row uses 0-1:24.2.6.255 |
| `0-1:24.2.7.255` | 4 | M-Bus Value channel 1, instance 7 | object-model | M-M/M-M | defined |  |
| `0-1:24.2.7.256` | 4 | M-Bus Value channel 1, instance 7 / OBIS with invalid field 256 | extension-M+text-reference | M-M | invalid | field 256 is invalid; corrected row uses 0-1:24.2.7.255 |
| `0-1:24.2.8.255` | 4 | M-Bus Value channel 1, instance 8 | object-model | M-M/M-M | defined |  |
| `0-1:24.2.8.256` | 4 | M-Bus Value channel 1, instance 8 / OBIS with invalid field 256 | extension-M+text-reference | M-M | invalid | field 256 is invalid; corrected row uses 0-1:24.2.8.255 |
| `0-1:24.3.0.255` | 7 | M-Bus Master Load profile for channel 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:24.4.0.255` | 70 | M-Bus Master Disconnect control object 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:24.5.0.255` | 7 | M-Bus Master Control log object 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:24.6.0.255` | 74 | M-Bus master port setup 2 | object-model+extension-M | O/O | defined |  |
| `0-1:25.9.0.255` | 40 | Push setup - Interval_1 | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-1:44.1.0.255` | 122 | M-Bus function control | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:96.1.0.255` | 1 | M-Bus Device ID 1 channel 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:96.1.1.255` | 1 | M-Bus Device ID 2 channel 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:96.10.3.255` | 1 | Profile status for M-Bus Master Load profile 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:96.11.4.255` | 1 | Event Objects - M-Bus Master Control logs 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-1:96.3.10.255` | 70 | Load Mgmt - Relay control 1 | object-model | M-L/M-L | defined |  |
| `0-2:15.0.4.255` | 22 | Push action scheduler - Interval_2 | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-2:24.1.0.255` | 72 | M-Bus client channel 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:24.2.1.255` | 4 | M-Bus Value channel 2, instance 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:24.2.2.255` | 4 | M-Bus Value channel 2, instance 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:24.2.3.255` | 4 | M-Bus Value channel 2, instance 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:24.2.4.255` | 4 | M-Bus Value channel 2, instance 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:24.2.5.255` | 4 | M-Bus Value channel 2, instance 5 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:24.2.6.255` | 4 | M-Bus Value channel 2, instance 6 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:24.2.7.255` | 4 | M-Bus Value channel 2, instance 7 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:24.2.8.255` | 4 | M-Bus Value channel 2, instance 8 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:24.3.0.255` | 7 | M-Bus Master Load profile for channel 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:24.4.0.255` | 70 | M-Bus Master Disconnect control object 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:24.5.0.255` | 7 | M-Bus Master Control log object 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:25.9.0.255` | 40 | Push setup - Interval_2 | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-2:96.1.0.255` | 1 | M-Bus Device ID 1 channel 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:96.1.1.255` | 1 | M-Bus Device ID 2 channel 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:96.10.3.255` | 1 | Profile status for M-Bus Master Load profile 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:96.11.4.255` | 1 | Event Objects - M-Bus Master Control logs 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-2:96.3.10.255` | 70 | Load Mgmt - Relay control 2 | object-model | O/O | defined |  |
| `0-3:15.0.4.255` | 22 | Push action scheduler - Interval_3 | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-3:24.1.0.255` | 72 | M-Bus client channel 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:24.2.1.255` | 4 | M-Bus Value channel 3, instance 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:24.2.2.255` | 4 | M-Bus Value channel 3, instance 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:24.2.3.255` | 4 | M-Bus Value channel 3, instance 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:24.2.4.255` | 4 | M-Bus Value channel 3, instance 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:24.2.5.255` | 4 | M-Bus Value channel 3, instance 5 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:24.2.6.255` | 4 | M-Bus Value channel 3, instance 6 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:24.2.7.255` | 4 | M-Bus Value channel 3, instance 7 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:24.2.8.255` | 4 | M-Bus Value channel 3, instance 8 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:24.3.0.255` | 7 | M-Bus Master Load profile for channel 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:24.4.0.255` | 70 | M-Bus Master Disconnect control object 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:24.5.0.255` | 7 | M-Bus Master Control log object 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:25.9.0.255` | 40 | Push setup - Interval_3 | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-3:96.1.0.255` | 1 | M-Bus Device ID 1 channel 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:96.1.1.255` | 1 | M-Bus Device ID 2 channel 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:96.10.3.255` | 1 | Profile status for M-Bus Master Load profile 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-3:96.11.4.255` | 1 | Event Objects - M-Bus Master Control logs 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:15.0.4.255` | 22 | Push action scheduler - Consumer Information | object-model+ip-profile-table-8-11 | M-C/M-C | defined |  |
| `0-4:24.1.0.255` | 72 | M-Bus client channel 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:24.2.1.255` | 4 | M-Bus Value channel 4, instance 1 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:24.2.2.255` | 4 | M-Bus Value channel 4, instance 2 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:24.2.3.255` | 4 | M-Bus Value channel 4, instance 3 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:24.2.4.255` | 4 | M-Bus Value channel 4, instance 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:24.2.5.255` | 4 | M-Bus Value channel 4, instance 5 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:24.2.6.255` | 4 | M-Bus Value channel 4, instance 6 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:24.2.7.255` | 4 | M-Bus Value channel 4, instance 7 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:24.2.8.255` | 4 | M-Bus Value channel 4, instance 8 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:24.3.0.255` | 7 | M-Bus Master Load profile for channel 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:24.4.0.255` | 70 | M-Bus Master Disconnect control object 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:24.5.0.255` | 7 | M-Bus Master Control log object 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:25.9.0.255` | 40 | Push setup - On Alarm | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `0-4:96.1.0.255` | 1 | M-Bus Device ID 1 channel 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:96.1.1.255` | 1 | M-Bus Device ID 2 channel 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:96.10.3.255` | 1 | Profile status for M-Bus Master Load profile 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-4:96.11.4.255` | 1 | Event Objects - M-Bus Master Control logs 4 | object-model+extension-M | M-M/M-M | defined |  |
| `0-5:25.9.0.255` | 40 | Push setup - On Power down | object-model+ip-profile-table-8-11 | O/O | defined |  |
| `0-6:25.9.0.255` | 40 | Push setup - Consumer Information | object-model+ip-profile-table-8-11 | M-C/M-C | defined |  |
| `0-7:25.9.0.255` | 40 | Push setup - On Installation | object-model+ip-profile-table-8-11 | M/M | defined |  |
| `1-0:0.2.0.255` | 1 | Active firmware identifier / Active firmware version | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:0.2.8.255` | 1 | Active firmware signature / Active firmware version signature | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:0.8.2.255` | 3 | Measurement Period 3 for Instantaneous values | object-model | O/O | defined |  |
| `1-0:0.9.1.255` | 1 | Local Time | object-model | O/O | defined |  |
| `1-0:0.9.11.255` | 3 | Clock Time Shift Limit | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:0.9.2.255` | 1 | Local Date | object-model | O/O | defined |  |
| `1-0:1.24.0.255` | 5 | Average Import Power (+A) / Average Instantaneous Import Power (+A) | object-model+extension-D | M-D/M-D | defined |  |
| `1-0:1.4.0.255` | 5 | Demand Register 1 - Active energy import (+A) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:1.5.0.255` | 4 | Last Average Demand Register 1 - Active energy import (+A) | object-model | O/O | defined |  |
| `1-0:1.6.0.255` | 4 | Maximum Demand Register 1 - Active energy import (+A) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:1.6.1.255` | 4 | Maximum Demand Register 2 - Active energy import (+A) - rate 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:1.6.2.255` | 4 | Maximum Demand Register 3 - Active energy import (+A) - rate 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:1.6.3.255` | 4 | Maximum Demand Register 4 - Active energy import (+A) - rate 3 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:1.6.4.255` | 4 | Maximum Demand Register 5 - Active energy import (+A) - rate 4 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:1.7.0.255` | 3 | Instantaneous active import power (+A) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:1.8.0.255` | 3 | Active energy import (+A) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:1.8.1.255` | 3 | Active energy import (+A) rate 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:1.8.2.255` | 3 | Active energy import (+A) rate 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:1.8.3.255` | 3 | Active energy import (+A) rate 3 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:1.8.4.255` | 3 | Active energy import (+A) rate 4 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:10.4.0.255` | 5 | Demand Register 6 - Apparent energy export (-VA) | object-model | O/O | defined |  |
| `1-0:10.5.0.255` | 4 | Last Average Demand Register 6 - Apparent energy export (-VA) | object-model | O/O | defined |  |
| `1-0:10.6.0.255` | 4 | Maximum Demand Register 26 - Apparent energy export (-VA) | object-model | O/O | defined |  |
| `1-0:10.6.1.255` | 4 | Maximum Demand Register 27 - Apparent energy export (-VA) - rate 1 | object-model | O/O | defined |  |
| `1-0:10.6.2.255` | 4 | Maximum Demand Register 28 - Apparent energy export (-VA) - rate 2 | object-model | O/O | defined |  |
| `1-0:10.6.3.255` | 4 | Maximum Demand Register 29 - Apparent energy export (-VA) - rate 3 | object-model | O/O | defined |  |
| `1-0:10.6.4.255` | 4 | Maximum Demand Register 30 - Apparent energy export (-VA) - rate 4 | object-model | O/O | defined |  |
| `1-0:10.7.0.255` | 3 | Instantaneous apparent export power (-VA) | object-model | O/O | defined |  |
| `1-0:10.8.0.255` | 3 | Apparent energy export (-VA) | object-model | O/O | defined |  |
| `1-0:10.8.1.255` | 3 | Apparent energy export (-VA) rate 1 | object-model | O/O | defined |  |
| `1-0:10.8.2.255` | 3 | Apparent energy export (-VA) rate 2 | object-model | O/O | defined |  |
| `1-0:10.8.3.255` | 3 | Apparent energy export (-VA) rate 3 | object-model | O/O | defined |  |
| `1-0:10.8.4.255` | 3 | Apparent energy export (-VA) rate 4 | object-model | O/O | defined |  |
| `1-0:12.31.0.255` | 3 | Threshold for voltage sag | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:12.35.0.255` | 3 | Threshold for voltage swell | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:12.39.0.255` | 3 | Threshold for missing voltage (voltage cut) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:12.43.0.255` | 3 | Time threshold for voltage sag | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:12.44.0.255` | 3 | Time threshold for voltage swell | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:12.45.0.255` | 3 | Time threshold for voltage cut | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:13.3.0.255` | 4 | Minimum Power factor (+A/+VA) | object-model | O/O | defined |  |
| `1-0:13.5.0.255` | 4 | Last Average Power factor (+A/+VA) | object-model | O/O | defined |  |
| `1-0:13.7.0.255` | 3 | Instantaneous Power factor (+A/+VA) | object-model | O/O | defined |  |
| `1-0:14.7.0.255` | 3 | Instantaneous net frequency; any phase | object-model | O/O | defined |  |
| `1-0:15.24.0.255` | 5 | Average Total Power (|+A|+|-A|) / Average Instantaneous Total Power (|+A|+|-A|) | object-model+extension-D | M-D/M-D | defined |  |
| `1-0:15.7.0.255` | 3 | Instantaneous active power (|+A|+|-A|) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:15.8.0.255` | 3 | Active energy (|+A|+|-A|) / Active energy (|+A|+|-A|) Combined total | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:15.8.1.255` | 3 | Active energy Combined total (|+A|+|-A|) rate 1 | object-model | O/O | defined |  |
| `1-0:15.8.2.255` | 3 | Active energy Combined total (|+A|+|-A|) rate 2 | object-model | O/O | defined |  |
| `1-0:15.8.3.255` | 3 | Active energy Combined total (|+A|+|-A|) rate 3 | object-model | O/O | defined |  |
| `1-0:15.8.4.255` | 3 | Active energy Combined total (|+A|+|-A|) rate 4 | object-model | O/O | defined |  |
| `1-0:16.24.0.255` | 5 | Average Net Power (|+A|-|-A|) / Average Instantaneous Net Power (|+A|-|-A|) | object-model+extension-D | O/O | defined |  |
| `1-0:16.8.0.255` | 3 | Active energy (|+A|-|-A|) / Active energy (|+A|-|-A|) Combined total | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.4.0.255` | 5 | Demand Register 2 - Active energy export (−A) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.5.0.255` | 4 | Last Average Demand Register 2 - Active energy export (−A) | object-model | O/O | defined |  |
| `1-0:2.6.0.255` | 4 | Maximum Demand Register 6 - Active energy export (−A) / Maximum Demand Register 6 - Active energy export (-A) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.6.1.255` | 4 | Maximum Demand Register 7 - Active energy export (−A) - rate 1 / Maximum Demand Register 7 - Active energy export (-A) - rate 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.6.2.255` | 4 | Maximum Demand Register 8 - Active energy export (−A) - rate 2 / Maximum Demand Register 8 - Active energy export (-A) - rate 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.6.3.255` | 4 | Maximum Demand Register 9 - Active energy export (−A) - rate 3 / Maximum Demand Register 9 - Active energy export (-A) - rate 3 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.6.4.255` | 4 | Maximum Demand Register 10 - Active energy export (−A) - rate 4 / Maximum Demand Register 10 - Active energy export (-A) - rate 4 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.7.0.255` | 3 | Instantaneous active export power (-A) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.8.0.255` | 3 | Active energy export (−A) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.8.1.255` | 3 | Active energy export (−A) rate 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.8.2.255` | 3 | Active energy export (−A) rate 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.8.3.255` | 3 | Active energy export (−A) rate 3 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:2.8.4.255` | 3 | Active energy export (−A) rate 4 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.4.0.255` | 5 | Demand Register 3 - Reactive energy import (+R) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.5.0.255` | 4 | Last Average Demand Register 3 - Reactive energy import (+R) | object-model | O/O | defined |  |
| `1-0:3.6.0.255` | 4 | Maximum Demand Register 11 - Reactive energy import (+R) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.6.1.255` | 4 | Maximum Demand Register 12 - Reactive energy import (+R) - rate 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.6.2.255` | 4 | Maximum Demand Register 13 - Reactive energy import (+R) - rate 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.6.3.255` | 4 | Maximum Demand Register 14 - Reactive energy import (+R) - rate 3 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.6.4.255` | 4 | Maximum Demand Register 15 - Reactive energy import (+R) - rate 4 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.7.0.255` | 3 | Instantaneous reactive import power (+R) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.8.0.255` | 3 | Reactive energy import (+R) / Reactive energy import (+R) (QI+QII) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.8.1.255` | 3 | Reactive energy (+R) rate 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.8.2.255` | 3 | Reactive energy (+R) rate 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.8.3.255` | 3 | Reactive energy (+R) rate 3 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:3.8.4.255` | 3 | Reactive energy (+R) rate 4 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:31.24.0.255` | 3 | Average current L1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:31.4.0.255` | 21/5 | Supervision monitor 1 - Fuse supervision L1 / Sliding Average current L1 (for fuse supervision) | object-model+extension-D | M-D/M-D | conflict |  |
| `1-0:31.7.0.255` | 3 | Instantaneous current L1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:32.24.0.255` | 3 | Average voltage L1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:32.32.0.255` | 1 | Number of voltage sags in phase L1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:32.33.0.255` | 3 | Duration of last voltage sag in phase L1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:32.34.0.255` | 3 | Magnitude of last voltage sag in phase L1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:32.36.0.255` | 1 | Number of voltage swells in phase L1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:32.37.0.255` | 3 | Duration of last voltage swell in phase L1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:32.38.0.255` | 3 | Magnitude of last voltage swell in phase L1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:32.7.0.255` | 3 | Instantaneous voltage L1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.4.0.255` | 5 | Demand Register 4 - Reactive energy export (-R) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.5.0.255` | 4 | Last Average Demand Register 4 - Reactive energy export (-R) | object-model | O/O | defined |  |
| `1-0:4.6.0.255` | 4 | Maximum Demand Register 16 - Reactive energy export (-R) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.6.1.255` | 4 | Maximum Demand Register 17 - Reactive energy export (-R) - rate 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.6.2.255` | 4 | Maximum Demand Register 18 - Reactive energy export (-R) - rate 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.6.3.255` | 4 | Maximum Demand Register 19 - Reactive energy export (-R) - rate 3 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.6.4.255` | 4 | Maximum Demand Register 20 - Reactive energy export (-R) - rate 4 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.7.0.255` | 3 | Instantaneous reactive export power (-R) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.8.0.255` | 3 | Reactive energy export (-R) / Reactive energy export (-R) (QIII+QIV) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.8.1.255` | 3 | Reactive energy (-R) rate 1 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.8.2.255` | 3 | Reactive energy (-R) rate 2 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.8.3.255` | 3 | Reactive energy (-R) rate 3 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:4.8.4.255` | 3 | Reactive energy (-R) rate 4 | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:5.8.0.255` | 3 | Reactive energy QI (+Ri) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:5.8.1.255` | 3 | Reactive energy (QI) rate 1 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:5.8.2.255` | 3 | Reactive energy (QI) rate 2 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:5.8.3.255` | 3 | Reactive energy (QI) rate 3 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:5.8.4.255` | 3 | Reactive energy (QI) rate 4 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:51.24.0.255` | 3 | Average current L2 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:51.4.0.255` | 21/5 | Supervision monitor 2 - Fuse supervision L2 / Sliding Average current L2 (for fuse supervision) | object-model+extension-D | NA/M-D | conflict |  |
| `1-0:51.7.0.255` | 3 | Instantaneous current L2 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:52.24.0.255` | 3 | Average voltage L2 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:52.32.0.255` | 1 | Number of voltage sags in phase L2 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:52.33.0.255` | 3 | Duration of last voltage sag in phase L2 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:52.34.0.255` | 3 | Magnitude of last voltage sag in phase L2 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:52.36.0.255` | 1 | Number of voltage swells in phase L2 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:52.37.0.255` | 3 | Duration of last voltage swell in phase L2 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:52.38.0.255` | 3 | Magnitude of last voltage swell in phase L2 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:52.7.0.255` | 3 | Instantaneous voltage L2 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:6.8.0.255` | 3 | Reactive energy QII (+Rc) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:6.8.1.255` | 3 | Reactive energy (QII) rate 1 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:6.8.2.255` | 3 | Reactive energy (QII) rate 2 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:6.8.3.255` | 3 | Reactive energy (QII) rate 3 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:6.8.4.255` | 3 | Reactive energy (QII) rate 4 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:7.8.0.255` | 3 | Reactive energy QIII (-Ri) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:7.8.1.255` | 3 | Reactive energy (QIII) rate 1 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:7.8.2.255` | 3 | Reactive energy (QIII) rate 2 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:7.8.3.255` | 3 | Reactive energy (QIII) rate 3 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:7.8.4.255` | 3 | Reactive energy (QIII) rate 4 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:71.24.0.255` | 3 | Average current L3 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:71.4.0.255` | 21/5 | Supervision monitor 3 - Fuse supervision L3 / Sliding Average current L3 (for fuse supervision) | object-model+extension-D | NA/M-D | conflict |  |
| `1-0:71.7.0.255` | 3 | Instantaneous current L3 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:72.24.0.255` | 3 | Average voltage L3 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:72.32.0.255` | 1 | Number of voltage sags in phase L3 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:72.33.0.255` | 3 | Duration of last voltage sag in phase L3 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:72.34.0.255` | 3 | Magnitude of last voltage sag in phase L3 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:72.36.0.255` | 1 | Number of voltage swells in phase L3 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:72.37.0.255` | 3 | Duration of last voltage swell in phase L3 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:72.38.0.255` | 3 | Magnitude of last voltage swell in phase L3 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:72.7.0.255` | 3 | Instantaneous voltage L3 | object-model+ip-profile-table-7 | NA/M | defined |  |
| `1-0:8.8.0.255` | 3 | Reactive energy QIV (-Rc) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:8.8.1.255` | 3 | Reactive energy (QIV) rate 1 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:8.8.2.255` | 3 | Reactive energy (QIV) rate 2 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:8.8.3.255` | 3 | Reactive energy (QIV) rate 3 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:8.8.4.255` | 3 | Reactive energy (QIV) rate 4 | object-model+ip-profile-table-7 | O/O | defined |  |
| `1-0:9.4.0.255` | 5 | Demand Register 5 - Apparent energy import (+VA) | object-model | O/O | defined |  |
| `1-0:9.5.0.255` | 4 | Last Average Demand Register 5 - Apparent energy import (+VA) | object-model | O/O | defined |  |
| `1-0:9.6.0.255` | 4 | Maximum Demand Register 21 - Apparent energy import (+VA) | object-model | O/O | defined |  |
| `1-0:9.6.1.255` | 4 | Maximum Demand Register 22 - Apparent energy import (+VA) - rate 1 | object-model | O/O | defined |  |
| `1-0:9.6.2.255` | 4 | Maximum Demand Register 23 - Apparent energy import (+VA) - rate 2 | object-model | O/O | defined |  |
| `1-0:9.6.3.255` | 4 | Maximum Demand Register 24 - Apparent energy import (+VA) - rate 3 | object-model | O/O | defined |  |
| `1-0:9.6.4.255` | 4 | Maximum Demand Register 25 - Apparent energy import (+VA) - rate 4 | object-model | O/O | defined |  |
| `1-0:9.7.0.255` | 3 | Instantaneous apparent import power (+VA) | object-model | O/O | defined |  |
| `1-0:9.8.0.255` | 3 | Apparent energy import (+VA) | object-model | O/O | defined |  |
| `1-0:9.8.1.255` | 3 | Apparent energy import (+VA) rate 1 | object-model | O/O | defined |  |
| `1-0:9.8.2.255` | 3 | Apparent energy import (+VA) rate 2 | object-model | O/O | defined |  |
| `1-0:9.8.3.255` | 3 | Apparent energy import (+VA) rate 3 | object-model | O/O | defined |  |
| `1-0:9.8.4.255` | 3 | Apparent energy import (+VA) rate 4 | object-model | O/O | defined |  |
| `1-0:90.7.0.255` | 3 | Instantaneous current (sum over all phases) | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:96.10.1.255` | 1 | Profile status - Power Quality Profile | object-model | M/M | defined |  |
| `1-0:99.1.0.255` | 7 | Load profile with period 1 / Load profile with period 1 i.e. General Load Profile | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:99.14.0.255` | 7 | Power Quality Profile | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:99.2.0.255` | 7 | Load profile with period 2 / Load profile with period 2 i.e. Daily Values Profile | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-0:99.97.0.255` | 7 | Power Failure Event Log | object-model+ip-profile-table-7 | M/M | defined |  |
| `1-1:0.2.0.255` | 1 | Active firmware identifier 1 | object-model | O/O | defined |  |
| `1-1:0.2.8.255` | 1 | Active firmware signature 1 | object-model | O/O | defined |  |
| `1-2:0.2.0.255` | 1 | Active firmware identifier 2 | object-model | O/O | defined |  |
| `1-2:0.2.8.255` | 1 | Active firmware signature 2 | object-model | O/O | defined |  |
