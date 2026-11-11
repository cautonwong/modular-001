# IDIS P3 IP Profile X: 171 BASIC objects

Parsed from Table 7 of `IDIS-S03-001 Pack3 IP profile-X ed1.0 Hexing Electrical.pdf`.

| IC | Class | Count |
|---|---|---|
| 1 | Data | 38 |
| 3 | Register | 81 |
| 4 | Extended register | 20 |
| 5 | Demand register | 4 |
| 6 | Register activation | 2 |
| 7 | Profile generic | 10 |
| 8 | Clock | 1 |
| 9 | Script table | 3 |
| 11 | Special days table | 1 |
| 15 | Association LN | 1 |
| 17 | SAP assignment | 1 |
| 18 | Image transfer | 1 |
| 19 | IEC local port setup | 1 |
| 20 | Activity calendar | 1 |
| 22 | Single action schedule | 3 |
| 23 | IEC HDLC setup | 1 |
| 64 | Security setup | 1 |
| 122 | IDIS function control | 1 |
| | **Total** | **171** |

## IC 1 Data

| # | Name | OBIS |
|---|---|---|
| 4 | Security - Receive frame counter - broadcast key | 0-0:43.1.1.255 |
| 5 | Security - Receive frame counter - unicast key | 0-0:43.1.0.255 |
| 6 | COSEM logical device name | 0-0:42.0.0.255 |
| 7 | Device ID 1, manufacturing number | 0-0:96.1.0.255 |
| 8 | Device ID 2 | 0-0:96.1.1.255 |
| 9 | Device ID 3 | 0-0:96.1.2.255 |
| 10 | Device ID 4 | 0-0:96.1.3.255 |
| 11 | Device ID 5 | 0-0:96.1.4.255 |
| 12 | Device ID 6: IDIS certification number | 0-0:96.1.5.255 |
| 13 | Currently active energy tariff | 0-0:96.14.0.255 |
| 24 | Error Register14 | 0-0:97.97.0.255 |
| 25 | Alarm Register 1 | 0-0:97.98.0.255 |
| 26 | Alarm Register 2 | 0-0:97.98.1.255 |
| 27 | Alarm Filter | 0-0:97.98.10.255 |
| 28 | Alarm Filter 2 | 0-0:97.98.11.255 |
| 29 | Event Object - Standard Event Log | 0-0:96.11.0.255 |
| 31 | Event Object - Fraud Detection Log | 0-0:96.11.1.255 |
| 33 | Consumer Message Text | 0-0:96.13.0.255 |
| 34 | Consumer Message Code | 0-0:96.13.1.255 |
| 38 | Active firmware version | 1-0:0.2.0.255 |
| 39 | Active firmware version signature | 1-0:0.2.8.255 |
| 106 | Profile status - Load profile with period 1 | 0-0:96.10.1.255 |
| 108 | Profile status - Load profile with period 2 | 0-0:96.10.2.255 |
| 110 | Number of power failures in any phase | 0-0:96.7.21.255 |
| 111 | Number of long power failures in any phase | 0-0:96.7.9.255 |
| 116 | Number of voltage sags in phase L1 | 1-0:32.32.0.255 |
| 117 | Number of voltage sags in phase L2 | 1-0:52.32.0.255 |
| 118 | Number of voltage sags in phase L3 | 1-0:72.32.0.255 |
| 127 | Number of voltage swells in phase L1 | 1-0:32.36.0.255 |
| 128 | Number of voltage swells in phase L2 | 1-0:52.36.0.255 |
| 129 | Number of voltage swells in phase L3 | 1-0:72.36.0.255 |
| 139 | Event Object - Power Quality Log | 0-0:96.11.4.255 |
| 142 | Power Quality Profile status | 0-0:96.10.4.255 |
| 163 | Event Object - Communication Log | 0-0:96.11.5.255 |
| 165 | Event Object – Communication Details Log | 0-0:96.11.6.255 |
| 166 | Event Counter Object 1 – E-Meter Global Total | 0-0:96.15.0.255 |
| 167 | Event Counter Object 2 – E-Meter Billing Total | 0-0:96.15.1.255 |
| 168 | Event Counter Object 3 - E-Meter Load Profile Reading Total | 0-0:96.15.2.255 |

## IC 3 Register

| # | Name | OBIS |
|---|---|---|
| 15 | Clock Time Shift Limit | 1-0:0.9.11.255 |
| 40 | Active energy import (+A) | 1-0:1.8.0.255 |
| 41 | Active energy export (−A) | 1-0:2.8.0.255 |
| 42 | Active energy (|+A|+|-A|) Combined total | 1-0:15.8.0.255 |
| 43 | Active energy (|+A|-|-A|) Combined total | 1-0:16.8.0.255 |
| 44 | Reactive energy QI (+Ri) | 1-0:5.8.0.255 |
| 45 | Reactive energy QII (+Rc) | 1-0:6.8.0.255 |
| 46 | Reactive energy QIII (-Ri) | 1-0:7.8.0.255 |
| 47 | Reactive energy QIV (-Rc) | 1-0:8.8.0.255 |
| 48 | Reactive energy import (+R) (QI+QII) | 1-0:3.8.0.255 |
| 49 | Reactive energy export (-R) (QIII+QIV) | 1-0:4.8.0.255 |
| 50 | Active energy import (+A) rate 1 | 1-0:1.8.1.255 |
| 51 | Active energy import (+A) rate 2 | 1-0:1.8.2.255 |
| 52 | Active energy import (+A) rate 3 | 1-0:1.8.3.255 |
| 53 | Active energy import (+A) rate 4 | 1-0:1.8.4.255 |
| 54 | Active energy export (−A) rate 1 | 1-0:2.8.1.255 |
| 55 | Active energy export (−A) rate 2 | 1-0:2.8.2.255 |
| 56 | Active energy export (−A) rate 3 | 1-0:2.8.3.255 |
| 57 | Active energy export (−A) rate 4 | 1-0:2.8.4.255 |
| 58 | Reactive energy (+R) rate 1 | 1-0:3.8.1.255 |
| 59 | Reactive energy (+R) rate 2 | 1-0:3.8.2.255 |
| 60 | Reactive energy (+R) rate 3 | 1-0:3.8.3.255 |
| 61 | Reactive energy (+R) rate 4 | 1-0:3.8.4.255 |
| 62 | Reactive energy (-R) rate 1 | 1-0:4.8.1.255 |
| 63 | Reactive energy (-R) rate 2 | 1-0:4.8.2.255 |
| 64 | Reactive energy (-R) rate 3 | 1-0:4.8.3.255 |
| 65 | Reactive energy (-R) rate 4 | 1-0:4.8.4.255 |
| 66 | Reactive energy (QI) rate 1 | 1-0:5.8.1.255 |
| 67 | Reactive energy (QI) rate 2 | 1-0:5.8.2.255 |
| 68 | Reactive energy (QI) rate 3 | 1-0:5.8.3.255 |
| 69 | Reactive energy (QI) rate 4 | 1-0:5.8.4.255 |
| 70 | Reactive energy (QII) rate 1 | 1-0:6.8.1.255 |
| 71 | Reactive energy (QII) rate 2 | 1-0:6.8.2.255 |
| 72 | Reactive energy (QII) rate 3 | 1-0:6.8.3.255 |
| 73 | Reactive energy (QII) rate 4 | 1-0:6.8.4.255 |
| 74 | Reactive energy (QIII) rate 1 | 1-0:7.8.1.255 |
| 75 | Reactive energy (QIII) rate 2 | 1-0:7.8.2.255 |
| 76 | Reactive energy (QIII) rate 3 | 1-0:7.8.3.255 |
| 77 | Reactive energy (QIII) rate 4 | 1-0:7.8.4.255 |
| 78 | Reactive energy (QIV) rate 1 | 1-0:8.8.1.255 |
| 79 | Reactive energy (QIV) rate 2 | 1-0:8.8.2.255 |
| 80 | Reactive energy (QIV) rate 3 | 1-0:8.8.3.255 |
| 81 | Reactive energy (QIV) rate 4 | 1-0:8.8.4.255 |
| 112 | Time threshold for long power failure | 0-0:96.7.20.255 |
| 113 | Duration of last long power failure in any phase | 0-0:96.7.19.255 |
| 114 | Threshold for voltage sag | 1-0:12.31.0.255 |
| 115 | Time threshold for voltage sag | 1-0:12.43.0.255 |
| 119 | Duration of last voltage sag in phase L1 | 1-0:32.33.0.255 |
| 120 | Duration of last voltage sag in phase L2 | 1-0:52.33.0.255 |
| 121 | Duration of last voltage sag in phase L3 | 1-0:72.33.0.255 |
| 122 | Magnitude of last voltage sag in phase L1 | 1-0:32.34.0.255 |
| 123 | Magnitude of last voltage sag in phase L2 | 1-0:52.34.0.255 |
| 124 | Magnitude of last voltage sag in phase L3 | 1-0:72.34.0.255 |
| 125 | Threshold for voltage swell | 1-0:12.35.0.255 |
| 126 | Time threshold for voltage swell | 1-0:12.44.0.255 |
| 130 | Duration of last voltage swell in phase L1 | 1-0:32.37.0.255 |
| 131 | Duration of last voltage swell in phase L2 | 1-0:52.37.0.255 |
| 132 | Duration of last voltage swell in phase L3 | 1-0:72.37.0.255 |
| 133 | Magnitude of last voltage swell in phase L1 | 1-0:32.38.0.255 |
| 134 | Magnitude of last voltage swell in phase L2 | 1-0:52.38.0.255 |
| 135 | Magnitude of last voltage swell in phase L3 | 1-0:72.38.0.255 |
| 136 | Threshold for missing voltage (voltage cut) | 1-0:12.39.0.255 |
| 137 | Time threshold for voltage cut | 1-0:12.45.0.255 |
| 143 | Instantaneous voltage L1 | 1-0:32.7.0.255 |
| 144 | Average voltage L1 | 1-0:32.24.0.255 |
| 145 | Instantaneous current L1 | 1-0:31.7.0.255 |
| 146 | Average current L1 | 1-0:31.24.0.255 |
| 147 | Instantaneous voltage L2 | 1-0:52.7.0.255 |
| 148 | Average voltage L2 | 1-0:52.24.0.255 |
| 149 | Instantaneous current L2 | 1-0:51.7.0.255 |
| 150 | Average current L2 | 1-0:51.24.0.255 |
| 151 | Instantaneous voltage L3 | 1-0:72.7.0.255 |
| 152 | Average voltage L3 | 1-0:72.24.0.255 |
| 153 | Instantaneous current L3 | 1-0:71.7.0.255 |
| 154 | Average current L3 | 1-0:71.24.0.255 |
| 155 | Instantaneous current (sum over all phases) | 1-0:90.7.0.255 |
| 156 | Instantaneous active power (|+A|+|-A|) | 1-0:15.7.0.255 |
| 157 | Instantaneous active import power (+A) | 1-0:1.7.0.255 |
| 158 | Instantaneous active export power (-A) | 1-0:2.7.0.255 |
| 159 | Instantaneous reactive import power (+R) | 1-0:3.7.0.255 |
| 160 | Instantaneous reactive export power (-R) | 1-0:4.7.0.255 |

## IC 4 Extended register

| # | Name | OBIS |
|---|---|---|
| 86 | Maximum Demand Register 1 - Active energy import (+A) | 1-0:1.6.0.255 |
| 87 | Maximum Demand Register 2 - Active energy import (+A) - rate 1 | 1-0:1.6.1.255 |
| 88 | Maximum Demand Register 3 - Active energy import (+A) - rate 2 | 1-0:1.6.2.255 |
| 89 | Maximum Demand Register 4 - Active energy import (+A) - rate 3 | 1-0:1.6.3.255 |
| 90 | Maximum Demand Register 5 - Active energy import (+A) - rate 4 | 1-0:1.6.4.255 |
| 91 | Maximum Demand Register 6 - Active energy export (-A) | 1-0:2.6.0.255 |
| 92 | Maximum Demand Register 7 - Active energy export (-A) - rate 1 | 1-0:2.6.1.255 |
| 93 | Maximum Demand Register 8 - Active energy export (-A) - rate 2 | 1-0:2.6.2.255 |
| 94 | Maximum Demand Register 9 - Active energy export (-A) - rate 3 | 1-0:2.6.3.255 |
| 95 | Maximum Demand Register 10 - Active energy export (-A) - rate 4 | 1-0:2.6.4.255 |
| 96 | Maximum Demand Register 11 - Reactive energy import (+R) | 1-0:3.6.0.255 |
| 97 | Maximum Demand Register 12 - Reactive energy import (+R) - rate 1 | 1-0:3.6.1.255 |
| 98 | Maximum Demand Register 13 - Reactive energy import (+R) - rate 2 | 1-0:3.6.2.255 |
| 99 | Maximum Demand Register 14 - Reactive energy import (+R) - rate 3 | 1-0:3.6.3.255 |
| 100 | Maximum Demand Register 15 - Reactive energy import (+R) - rate 4 | 1-0:3.6.4.255 |
| 101 | Maximum Demand Register 16 - Reactive energy export (-R) | 1-0:4.6.0.255 |
| 102 | Maximum Demand Register 17 - Reactive energy export (-R) - rate 1 | 1-0:4.6.1.255 |
| 103 | Maximum Demand Register 18 - Reactive energy export (-R) - rate 2 | 1-0:4.6.2.255 |
| 104 | Maximum Demand Register 19 - Reactive energy export (-R) - rate 3 | 1-0:4.6.3.255 |
| 105 | Maximum Demand Register 20 - Reactive energy export (-R) - rate 4 | 1-0:4.6.4.255 |

## IC 5 Demand register

| # | Name | OBIS |
|---|---|---|
| 82 | Demand Register 1 - Active energy import (+A) | 1-0:1.4.0.255 |
| 83 | Demand Register 2 - Active energy export (−A) | 1-0:2.4.0.255 |
| 84 | Demand Register 3 - Reactive energy import (+R) | 1-0:3.4.0.255 |
| 85 | Demand Register 4 - Reactive energy export (-R) | 1-0:4.4.0.255 |

## IC 6 Register activation

| # | Name | OBIS |
|---|---|---|
| 18 | Register activation - Energy | 0-0:14.0.1.255 |
| 19 | Register activation - Maximum Demand | 0-0:14.0.2.255 |

## IC 7 Profile generic

| # | Name | OBIS |
|---|---|---|
| 23 | Data of billing period 1 | 0-0:98.1.0.255 |
| 30 | Standard Event Log | 0-0:99.98.0.255 |
| 32 | Fraud Detection Log | 0-0:99.98.1.255 |
| 107 | Load profile with period 1 i.e. General Load Profile | 1-0:99.1.0.255 |
| 109 | Load profile with period 2 i.e. Daily Values Profile | 1-0:99.2.0.255 |
| 138 | Power Failure Event Log | 1-0:99.97.0.255 |
| 140 | Power Quality Log | 0-0:99.98.4.255 |
| 141 | Power Quality Profile | 1-0:99.14.0.255 |
| 162 | Communication Log | 0-0:99.98.5.255 |
| 164 | Communication Details Log | 0-0:99.98.6.255 |

## IC 8 Clock

| # | Name | OBIS |
|---|---|---|
| 14 | Clock | 0-0:1.0.0.255 |

## IC 9 Script table

| # | Name | OBIS |
|---|---|---|
| 20 | Tariffication script table | 0-0:10.0.100.255 |
| 21 | Predefined Scripts - MDI reset / end of billing period | 0-0:10.0.1.255 |
| 37 | Predefined Scripts - Image activation | 0-0:10.0.107.255 |

## IC 11 Special days table

| # | Name | OBIS |
|---|---|---|
| 17 | Special Days Table | 0-0:11.0.0.255 |

## IC 15 Association LN

| # | Name | OBIS |
|---|---|---|
| 2 | Current association | 0-0:40.0.0.255 |

## IC 17 SAP assignment

| # | Name | OBIS |
|---|---|---|
| 1 | SAP Assignment | 0-0:41.0.0.255 |

## IC 18 Image transfer

| # | Name | OBIS |
|---|---|---|
| 35 | Image transfer | 0-0:44.0.0.255 |

## IC 19 IEC local port setup

| # | Name | OBIS |
|---|---|---|
| 171 | IDIS function control script table | 0-0:10.0.111.255 |

## IC 20 Activity calendar

| # | Name | OBIS |
|---|---|---|
| 16 | Activity Calendar | 0-0:13.0.0.255 |

## IC 22 Single action schedule

| # | Name | OBIS |
|---|---|---|
| 22 | End of billing period 1 scheduler | 0-0:15.0.0.255 |
| 36 | Image transfer activation scheduler | 0-0:15.0.2.255 |
| 170 | IDIS function control scheduler | 0-0:15.0.7.255 |

## IC 23 IEC HDLC setup

| # | Name | OBIS |
|---|---|---|
| 161 | IEC HDLC setup - HDLC Optical port | 0-0:22.0.0.255 |

## IC 64 Security setup

| # | Name | OBIS |
|---|---|---|
| 3 | Security setup | 0-0:43.0.0.255 |

## IC 122 IDIS function control

| # | Name | OBIS |
|---|---|---|
| 169 | IDIS function control | 0-0:44.1.0.255 |
