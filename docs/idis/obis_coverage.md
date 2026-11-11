# IDIS P3 OBIS 覆盖报告

冲突、非法字段和拼写错误都是备注，不是最终裁决。开发时按计划 1.4 节的工作假设推进，等供应商确认后改表项。

- 全局唯一 OBIS：362
- 对象模型主表：353
- 扩展 D/M：97
- IP profile 表 7：171
- IP profile 表 8-11：30
- 仅 IP profile：4
- 冲突：4
- 非法字段：4
- 拼写错误：1
- 未归类引用：0
- 通配模式：24

## 冲突 OBIS

- `0-0:10.0.111.255` IC 9,19 IDIS function control script table (IP profile Table 7 prints IC 19; object model and the name require IC 9)
- `1-0:31.4.0.255` IC 21/5 Supervision monitor 1 - Fuse supervision L1 / Sliding Average current L1 (for fuse supervision) ()
- `1-0:51.4.0.255` IC 21/5 Supervision monitor 2 - Fuse supervision L2 / Sliding Average current L2 (for fuse supervision) ()
- `1-0:71.4.0.255` IC 21/5 Supervision monitor 3 - Fuse supervision L3 / Sliding Average current L3 (for fuse supervision) ()

## 非法字段

- `0-1:24.2.5.256` IC 4 M-Bus Value channel 1, instance 5 / OBIS with invalid field 256 (field 256 is invalid; corrected row uses 0-1:24.2.5.255)
- `0-1:24.2.6.256` IC 4 M-Bus Value channel 1, instance 6 / OBIS with invalid field 256 (field 256 is invalid; corrected row uses 0-1:24.2.6.255)
- `0-1:24.2.7.256` IC 4 M-Bus Value channel 1, instance 7 / OBIS with invalid field 256 (field 256 is invalid; corrected row uses 0-1:24.2.7.255)
- `0-1:24.2.8.256` IC 4 M-Bus Value channel 1, instance 8 / OBIS with invalid field 256 (field 256 is invalid; corrected row uses 0-1:24.2.8.255)

## 拼写错误

- `0-0:2.2.1.255` IC 29 Auto connect (IP profile 8.3 typo) (IP profile 8.3 typo; object model has 0-0:2.1.0.255)

## 仅 IP profile

- `0-0:21.0.1.255` IC 7 General display (IP profile 6.11.2)
- `0-0:21.0.2.255` IC 7 Alternate display (IP profile 6.11.2)
- `0-0:96.10.4.255` IC 1 Power Quality Profile status (object model prints 1-0:96.10.1.255; use this OBIS)
- `0-1:20.0.0.255` IC 19 IEC local port setup - consumer information interface (IP profile 6.11.1.2.1)

## 未归类引用


## 通配模式

- `*-*:*.*.*.*` IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt page 11
- `*-*:*.*.*.*` IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt page 13
- `*-*:*.*.*.*` IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt page 14
- `*-*:*.*.*.*` IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt page 15
- `*-*:*.*.*.*` IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt page 25
- `*-*:*.*.*.*` IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt page 27
- `*-*:*.*.*.*` IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt page 28
- `*-*:*.*.*.*` IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt page 36
- `*-*:*.*.*.*` IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt page 37
- `*-*:*.*.*.*` IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt page 38
- `*-*:*.*.*.*` IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt page 39
- `0-X9:15.0.1.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 37
- `0-X:13.0.1.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 37
- `0-X:11.0.1.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 37
- `1-0:X.32.0.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 43
- `1-0:X.36.0.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 43
- `1-0:X.33.0.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 43
- `1-0:X.37.0.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 43
- `1-0:X.34.0.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 44
- `1-0:X.38.0.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 44
- `1-0:X.24.0.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 44
- `0-B:24.3.0.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 61
- `0-B:15.0.6.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 75
- `0-B:10.0.110.255` IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt page 75
