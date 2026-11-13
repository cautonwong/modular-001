
## IC 1 0-0:42.0.0.255 v0 COSEM logical device name (M/M)
- 1 logical_name : octet_string[6] | "00002A0000FF" | pub=Get pre=-- mgmt=Get
- 2 value : octet_string[16] |  | pub=Get pre=-- mgmt=Get             unique identification of the logical device

## IC 1 0-0:43.1.0.255 v0 Security - Receive frame counter - unicast key (M/M)
- 1 logical_name : octet_string[6] | "00002B0100FF" | pub=Get pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=Get pre=-- mgmt=Get

## IC 1 0-0:43.1.1.255 v0 Security - Receive frame counter - broadcast key (M/M)
- 1 logical_name : octet_string[6] | "00002B0101FF" | pub=Get pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=Get pre=-- mgmt=Get

## IC 1 0-0:96.1.0.255 v0 Device ID 1, manufacturing number (M/M)
- 1 logical_name : octet_string[6] | "0000600100FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..16] |  | pub=-- pre=-- mgmt=Get             E-meter serial number (Serial number of the device, handled by the

## IC 1 0-0:96.1.1.255 v0 Device ID 2 (M/M)
- 1 logical_name : octet_string[6] | "0000600101FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get,Set         E-meter equipment identifier

## IC 1 0-0:96.1.2.255 v0 Device ID 3 (M/M)
- 1 logical_name : octet_string[6] | "0000600102FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get,Set         function location

## IC 1 0-0:96.1.3.255 v0 Device ID 4 (M/M)
- 1 logical_name : octet_string[6] | "0000600103FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get,Set         location information

## IC 1 0-0:96.1.4.255 v0 Device ID 5 (M/M)
- 1 logical_name : octet_string[6] | "0000600104FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get,Set         no special meaning defined

## IC 1 0-0:96.1.5.255 v0 Device ID 6, IDIS certification number (M/M)
- 1 logical_name : octet_string[6] | "0000600105FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..16] |  | pub=-- pre=-- mgmt=Get             IDIS certification number

## IC 1 0-0:96.10.1.255 v0 Profile status - Load profile with period 1 (M/M)
- 1 logical_name : octet_string[6] | "0000600A01FF" | pub=-- pre=-- mgmt=Get
- 2 status : unsigned |  | pub=-- pre=-- mgmt=Get          bitmask :: {PDN,reserved,CAD,reserved,DST,DNV,CIV,ERR}

## IC 1 0-0:96.10.2.255 v0 Profile status - Load profile with period 2 (M/M)
- 1 logical_name : octet_string[6] | "0000600A02FF" | pub=-- pre=-- mgmt=Get
- 2 status : unsigned |  | pub=-- pre=-- mgmt=Get          bitmask :: {PDN,reserved,CAD,reserved,DST,DNV,CIV,ERR}

## IC 1 0-0:96.11.0.255 v0 Event Object - Standard Event Log (M/M)
- 1 logical_name : octet_string[6] | "0000600B00FF" | pub=-- pre=-- mgmt=Get
- 2 value : enum |  | pub=-- pre=-- mgmt=Get          event number (0 to 255); at first power up or if no events were yet generated

## IC 1 0-0:96.11.1.255 v0 Event Object - Fraud Detection Log (M/M)
- 1 logical_name : octet_string[6] | "0000600B01FF" | pub=-- pre=-- mgmt=Get
- 2 value : enum |  | pub=-- pre=-- mgmt=Get          event number (0 to 255); at first power up or if no events were yet generated

## IC 1 0-0:96.11.2.255 v0 Event Object - Disconnector Control log (M-D/M-D)
- 1 logical_name : octet_string[6] | "0000600B02FF" | pub=-- pre=-- mgmt=Get
- 2 value : enum |  | pub=-- pre=-- mgmt=Get          event number (0 to 255); at first power up or if no events were yet generated

## IC 1 0-0:96.11.3.255 v0 Event Object - M-Bus Event Log (M-M/M-M)
- 1 logical_name : octet_string[6] | "0000600B03FF" | pub=-- pre=-- mgmt=Get
- 2 value : enum |  | pub=-- pre=-- mgmt=Get          event number (0 to 255); at first power up or if no events were yet generated

## IC 1 0-0:96.11.4.255 v0 Event Object - Power Quality Log (M/M)
- 1 logical_name : octet_string[6] | "0000600B04FF" | pub=-- pre=-- mgmt=Get
- 2 value : enum |  | pub=-- pre=-- mgmt=Get          event number (0 to 255); at first power up or if no events were yet generated

## IC 1 0-0:96.11.5.255 v0 Event Object - Communication Log (M/M)
- 1 logical_name : octet_string[6] | "0000600B05FF" | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.11.6.255 v0 Event Object - Communication Details Log (M/M)
- 1 logical_name : octet_string[6] | "0000600B06FF" | pub=-- pre=-- mgmt=Get
- 2 value : enum |  | pub=-- pre=-- mgmt=Get          event number (0 to 255); at first power up or if no events were yet generated

## IC 1 0-0:96.13.0.255 v0 Consumer Message Text - Consumer Information (M/M)
- 1 logical_name : octet_string[6] | "0000600D00FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..1024] |  | pub=-- pre=Set mgmt=Get, Set     Message text sent to an external device without any further interpretation

## IC 1 0-0:96.13.1.255 v0 Consumer Message Code - Meter Display (M/M)
- 1 logical_name : octet_string[6] | "0000600D01FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..64] |  | pub=-- pre=Set mgmt=Get, Set     Message code to be shown on numeric display.

## IC 1 0-0:96.14.0.255 v0 Currently active energy tariff (M/M)
- 1 logical_name : octet_string[6] | "0000600E00FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..8] |  | pub=-- pre=-- mgmt=Get          currently active tariff = active_mask of register activation object (mask_name

## IC 1 0-0:96.15.0.255 v0 Event Counter Object 1 - E-Meter Maintenance Total (M/M)
- 1 logical_name : octet_string[6] | "0000600F00FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.15.1.255 v0 Event Counter Object 2 - E-Meter Configuration Total (M/M)
- 1 logical_name : octet_string[6] | "0000600F01FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.15.10.255 v0 Event Counter Object 11 – M-Bus Device 4 Billing Total (M-M/M-M)
- 1 logical_name : octet_string[6] | "0000600F0AFF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.15.11.255 v0 Event Counter Object 12 – M-Bus Device 4 Load Profile Reading Total (M-M/M-M)
- 1 logical_name : octet_string[6] | "0000600F0BFF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.15.2.255 v0 Event Counter Object 3 – E-Meter Billing Total (M/M)
- 1 logical_name : octet_string[6] | "0000600F02FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.15.3.255 v0 Event Counter Object 4 – E-Meter Load Profile Reading Total (M/M)
- 1 logical_name : octet_string[6] | "0000600F03FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.15.4.255 v0 Event Counter Object 5 – M-Bus Device 1 Billing Total (M-M/M-M)
- 1 logical_name : octet_string[6] | "0000600F04FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.15.5.255 v0 Event Counter Object 6 – M-Bus Device 1 Load Profile Reading Total (M-M/M-M)
- 1 logical_name : octet_string[6] | "0000600F05FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.15.6.255 v0 Event Counter Object 7 – M-Bus Device 2 Billing Total (M-M/M-M)
- 1 logical_name : octet_string[6] | "0000600F06FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.15.7.255 v0 Event Counter Object 8 – M-Bus Device 2 Load Profile Reading Total (M-M/M-M)
- 1 logical_name : octet_string[6] | "0000600F07FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.15.8.255 v0 Event Counter Object 9 – M-Bus Device 3 Billing Total (M-M/M-M)
- 1 logical_name : octet_string[6] | "0000600F08FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.15.9.255 v0 Event Counter Object 10 – M-Bus Device 3 Load Profile Reading Total (M-M/M-M)
- 1 logical_name : octet_string[6] | "0000600F09FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.7.21.255 v0 Number of power failures in any phase (M/M)
- 1 logical_name : octet_string[6] | "0000600715FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:96.7.9.255 v0 Number of long power failures in any phase (M/M)
- 1 logical_name : octet_string[6] | "0000600709FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-0:97.97.0.255 v0 Error Register (M/M)
- 1 logical_name : octet_string[6] | "0000616100FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set

## IC 1 0-0:97.98.0.255 v0 Alarm Register 1 (M/M)
- 1 logical_name : octet_string[6] | "0000616200FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set

## IC 1 0-0:97.98.1.255 v0 Alarm Register 2 (M/M)
- 1 logical_name : octet_string[6] | "0000616201FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set

## IC 1 0-0:97.98.10.255 v0 Alarm Filter 1 (M/M)
- 1 logical_name : octet_string[6] | "000061620AFF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     This filter defines, if an event is handled as an alarm when it appears

## IC 1 0-0:97.98.11.255 v0 Alarm Filter 2 (M/M)
- 1 logical_name : octet_string[6] | "000061620BFF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     This filter defines, if an event is handled as an alarm when it appears

## IC 1 0-0:97.98.20.255 v0 Alarm Descriptor 1 (M/M)
- 1 logical_name : octet_string[6] | "0000616214FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     Updated on Alarm register change i.e. on 0->1 transition of any of the bits in

## IC 1 0-0:97.98.21.255 v0 Alarm Descriptor 2 (M/M)
- 1 logical_name : octet_string[6] | "0000616215FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     Updated on Alarm register change i.e. on 0->1 transition of any of the bits in

## IC 1 0-1:96.1.0.255 v0 M-Bus Device ID 1 channel 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001600100FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get, Set

## IC 1 0-1:96.1.1.255 v0 M-Bus Device ID 2 channel 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001600101FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get, Set

## IC 1 0-1:96.10.3.255 v0 Profile status for M-Bus Master Load profile 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001600A03FF" | pub=-- pre=-- mgmt=Get
- 2 status : unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-1:96.11.4.255 v0 Event Objects - M-Bus Master Control logs 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001600B04FF" | pub=-- pre=-- mgmt=Get
- 2 value : enum |  | pub=-- pre=-- mgmt=Get          event number (0 to 255); at first power up or if no events were yet generated

## IC 1 0-2:96.1.0.255 v0 M-Bus Device ID 1 channel 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002600100FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get, Set

## IC 1 0-2:96.1.1.255 v0 M-Bus Device ID 2 channel 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002600101FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get, Set

## IC 1 0-2:96.10.3.255 v0 Profile status for M-Bus Master Load profile 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002600A03FF" | pub=-- pre=-- mgmt=Get
- 2 status : unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-2:96.11.4.255 v0 Event Objects - M-Bus Master Control logs 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002600B04FF" | pub=-- pre=-- mgmt=Get
- 2 value : enum |  | pub=-- pre=-- mgmt=Get          event number (0 to 255); at first power up or if no events were yet generated

## IC 1 0-3:96.1.0.255 v0 M-Bus Device ID 1 channel 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003600100FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get, Set

## IC 1 0-3:96.1.1.255 v0 M-Bus Device ID 2 channel 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003600101FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get, Set

## IC 1 0-3:96.10.3.255 v0 Profile status for M-Bus Master Load profile 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003600A03FF" | pub=-- pre=-- mgmt=Get
- 2 status : unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-3:96.11.4.255 v0 Event Objects - M-Bus Master Control logs 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003600B04FF" | pub=-- pre=-- mgmt=Get
- 2 value : enum |  | pub=-- pre=-- mgmt=Get          event number (0 to 255); at first power up or if no events were yet generated

## IC 1 0-4:96.1.0.255 v0 M-Bus Device ID 1 channel 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004600100FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get, Set

## IC 1 0-4:96.1.1.255 v0 M-Bus Device ID 2 channel 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004600101FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[0..48] |  | pub=-- pre=-- mgmt=Get, Set

## IC 1 0-4:96.10.3.255 v0 Profile status for M-Bus Master Load profile 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004600A03FF" | pub=-- pre=-- mgmt=Get
- 2 status : unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 0-4:96.11.4.255 v0 Event Objects - M-Bus Master Control logs 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004600B04FF" | pub=-- pre=-- mgmt=Get
- 2 value : enum |  | pub=-- pre=-- mgmt=Get          event number (0 to 255); at first power up or if no events were yet generated

## IC 1 1-0:0.2.0.255 v0 Active firmware identifier (M/M)
- 1 logical_name : octet_string[6] | "0100000200FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string |  | pub=-- pre=-- mgmt=Get

## IC 1 1-0:0.2.8.255 v0 Active firmware signature (M/M)
- 1 logical_name : octet_string[6] | "0100000208FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string |  | pub=-- pre=-- mgmt=Get

## IC 1 1-0:0.9.1.255 v0 Local Time (O/O)
- 1 logical_name : octet_string[6] | "0100000901FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[4] |  | pub=-- pre=-- mgmt=Get

## IC 1 1-0:0.9.2.255 v0 Local Date (O/O)
- 1 logical_name : octet_string[6] | "0100000902FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string[5] |  | pub=-- pre=-- mgmt=Get

## IC 1 1-0:32.32.0.255 v0 Number of voltage sags in phase L1 (M/M)
- 1 logical_name : octet_string[6] | "0100202000FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 1-0:32.36.0.255 v0 Number of voltage swells in phase L1 (M/M)
- 1 logical_name : octet_string[6] | "0100202400FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 1-0:52.32.0.255 v0 Number of voltage sags in phase L2 (NA/M)
- 1 logical_name : octet_string[6] | "0100342000FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 1-0:52.36.0.255 v0 Number of voltage swells in phase L2 (NA/M)
- 1 logical_name : octet_string[6] | "0100342400FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 1-0:72.32.0.255 v0 Number of voltage sags in phase L3 (NA/M)
- 1 logical_name : octet_string[6] | "0100482000FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 1-0:72.36.0.255 v0 Number of voltage swells in phase L3 (NA/M)
- 1 logical_name : octet_string[6] | "0100482400FF" | pub=-- pre=-- mgmt=Get

## IC 1 1-0:96.10.1.255 v0 Profile status - Power Quality Profile (M/M)
- 1 logical_name : octet_string[6] | "0100600A01FF" | pub=-- pre=-- mgmt=Get
- 2 value : unsigned |  | pub=-- pre=-- mgmt=Get

## IC 1 1-1:0.2.0.255 v0 Active firmware identifier 1 (O/O)
- 1 logical_name : octet_string[6] | "0101000200FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string |  | pub=-- pre=-- mgmt=Get

## IC 1 1-1:0.2.8.255 v0 Active firmware signature 1 (O/O)
- 1 logical_name : octet_string[6] | "0101000208FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string |  | pub=-- pre=-- mgmt=Get

## IC 1 1-2:0.2.0.255 v0 Active firmware identifier 2 (O/O)
- 1 logical_name : octet_string[6] | "0102000200FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string |  | pub=-- pre=-- mgmt=Get

## IC 1 1-2:0.2.8.255 v0 Active firmware signature 2 (O/O)
- 1 logical_name : octet_string[6] | "0102000208FF" | pub=-- pre=-- mgmt=Get
- 2 value : octet_string |  | pub=-- pre=-- mgmt=Get

## IC 3 0-0:96.7.19.255 v0 Duration of last long power failure in any phase (M/M)

## IC 3 0-0:96.7.20.255 v0 Time threshold for long power failure (M/M)
- 1 logical_name : octet_string[6] | "0000600714FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned | 180 | pub=-- pre=Set mgmt=Get, Set
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:0.8.2.255 v0 Measurement Period 3 for Instantaneous values (O/O)
- 1 logical_name : octet_string[6] | "0100000802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned | 600 | pub=-- pre=Set mgmt=Get, Set
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:0.9.11.255 v0 Clock Time Shift Limit (M/M)
- 1 logical_name : octet_string[6] | "010000090BFF" | pub=-- pre=-- mgmt=Get
- 2 value : unsigned | 60 | pub=-- pre=Set mgmt=Get, Set     Maximum allowed time shift without registration of a time shift event
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=

## IC 3 1-0:1.7.0.255 v0 Instantaneous active import power (+A) (M/M)
- 1 logical_name : octet_string[6] | "0100010700FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:1.8.0.255 v0 Active energy import (+A) (M/M)
- 1 logical_name : octet_string[6] | "0100010800FF" | pub=-- pre=-- mgmt=Get

## IC 3 1-0:1.8.1.255 v0 Active energy import (+A) rate 1 (M/M)
- 1 logical_name : octet_string[6] | "0100010801FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:1.8.2.255 v0 Active energy import (+A) rate 2 (M/M)
- 1 logical_name : octet_string[6] | "0100010802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get

## IC 3 1-0:1.8.3.255 v0 Active energy import (+A) rate 3 (M/M)
- 1 logical_name : octet_string[6] | "0100010803FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:1.8.4.255 v0 Active energy import (+A) rate 4 (M/M)
- 1 logical_name : octet_string[6] | "0100010804FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:10.7.0.255 v0 Instantaneous apparent export power (-VA) (O/O)
- 1 logical_name : octet_string[6] | "01000A0700FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:10.8.0.255 v0 Apparent energy export (-VA) (O/O)
- 1 logical_name : octet_string[6] | "01000A0800FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,31} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:10.8.1.255 v0 Apparent energy export (-VA) rate 1 (O/O)
- 1 logical_name : octet_string[6] | "01000A0801FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,31} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:10.8.2.255 v0 Apparent energy export (-VA) rate 2 (O/O)
- 1 logical_name : octet_string[6] | "01000A0802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,31} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:10.8.3.255 v0 Apparent energy export (-VA) rate 3 (O/O)
- 1 logical_name : octet_string[6] | "01000A0803FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,31} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:10.8.4.255 v0 Apparent energy export (-VA) rate 4 (O/O)
- 1 logical_name : octet_string[6] | "01000A0804FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,31} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:12.31.0.255 v0 Threshold for voltage sag (M/M)
- 1 logical_name : octet_string[6] | "01000C1F00FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned | 207 | pub=-- pre=Set mgmt=Get, Set
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:12.35.0.255 v0 Threshold for voltage swell (M/M)
- 1 logical_name : octet_string[6] | "01000C2300FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned | 253 | pub=-- pre=Set mgmt=Get, Set
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:12.39.0.255 v0 Threshold for missing voltage (voltage cut) (M/M)
- 1 logical_name : octet_string[6] | "01000C2700FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned | 103 | pub=-- pre=Set mgmt=Get, Set
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:12.43.0.255 v0 Time threshold for voltage sag (M/M)
- 1 logical_name : octet_string[6] | "01000C2B00FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned | 30 | pub=-- pre=Set mgmt=Get, Set
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:12.44.0.255 v0 Time threshold for voltage swell (M/M)
- 1 logical_name : octet_string[6] | "01000C2C00FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned | 30 | pub=-- pre=Set mgmt=Get, Set
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:12.45.0.255 v0 Time threshold for voltage cut (M/M)
- 1 logical_name : octet_string[6] | "01000C2D00FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned | 30 | pub=-- pre=Set mgmt=Get, Set
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:13.7.0.255 v0 Instantaneous Power factor (+A/+VA) (O/O)
- 1 logical_name : octet_string[6] | "01000D0700FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {-3,255} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:14.7.0.255 v0 Instantaneous net frequency; any phase (O/O)
- 1 logical_name : octet_string[6] | "01000E0700FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,44},{-1,44},{-2,44}) | pub=-- pre=-- mgmt=Get          scaler=0,-1 or-2, unit=Hz
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:15.7.0.255 v0 Instantaneous active power (|+A|+|-A|) (M/M)
- 1 logical_name : octet_string[6] | "01000F0700FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get          sum of all phases: |QI+QIV|+|QII+QIII|
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:15.8.0.255 v0 Active energy (|+A|+|-A|) (M/M)
- 1 logical_name : octet_string[6] | "01000F0800FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:15.8.1.255 v0 Active energy Combined total (|+A|+|-A|) rate 1 (O/O)
- 1 logical_name : octet_string[6] | "01000F0801FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:15.8.2.255 v0 Active energy Combined total (|+A|+|-A|) rate 2 (O/O)
- 1 logical_name : octet_string[6] | "01000F0802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:15.8.3.255 v0 Active energy Combined total (|+A|+|-A|) rate 3 (O/O)
- 1 logical_name : octet_string[6] | "01000F0803FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:15.8.4.255 v0 Active energy Combined total (|+A|+|-A|) rate 4 (O/O)
- 1 logical_name : octet_string[6] | "01000F0804FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:16.8.0.255 v0 Active energy (|+A|-|-A|) (M/M)
- 1 logical_name : octet_string[6] | "0100100800FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:2.7.0.255 v0 Instantaneous active export power (-A) (M/M)
- 1 logical_name : octet_string[6] | "0100020700FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:2.8.0.255 v0 Active energy export (−A) (M/M)
- 1 logical_name : octet_string[6] | "0100020800FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:2.8.1.255 v0 Active energy export (−A) rate 1 (M/M)
- 1 logical_name : octet_string[6] | "0100020801FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:2.8.2.255 v0 Active energy export (−A) rate 2 (M/M)
- 1 logical_name : octet_string[6] | "0100020802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:2.8.3.255 v0 Active energy export (−A) rate 3 (M/M)
- 1 logical_name : octet_string[6] | "0100020803FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:2.8.4.255 v0 Active energy export (−A) rate 4 (M/M)
- 1 logical_name : octet_string[6] | "0100020804FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,30} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:3.7.0.255 v0 Instantaneous reactive import power (+R) (M/M)
- 1 logical_name : octet_string[6] | "0100030700FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:3.8.0.255 v0 Reactive energy import (+R) (M/M)
- 1 logical_name : octet_string[6] | "0100030800FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:3.8.1.255 v0 Reactive energy (+R) rate 1 (M/M)
- 1 logical_name : octet_string[6] | "0100030801FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:3.8.2.255 v0 Reactive energy (+R) rate 2 (M/M)
- 1 logical_name : octet_string[6] | "0100030802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:3.8.3.255 v0 Reactive energy (+R) rate 3 (M/M)
- 1 logical_name : octet_string[6] | "0100030803FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:3.8.4.255 v0 Reactive energy (+R) rate 4 (M/M)
- 1 logical_name : octet_string[6] | "0100030804FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:31.24.0.255 v0 Average current L1 (M/M)
- 1 logical_name : octet_string[6] | "01001F1800FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get          10 minutes average
- 3 scaler_unit : scal_unit_type | choice({0,33},{-1,33},{-2,33}) | pub=-- pre=-- mgmt=Get          scaler=0,-1 or-2, unit=A
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:31.7.0.255 v0 Instantaneous current L1 (M/M)
- 1 logical_name : octet_string[6] | "01001F0700FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,33},{-1,33},{-2,33}) | pub=-- pre=-- mgmt=Get          scaler=0,-1 or-2, unit=A
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:32.24.0.255 v0 Average voltage L1 (M/M)
- 1 logical_name : octet_string[6] | "0100201800FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get          10 minutes average
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get          scaler=0 or-1, unit=V
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:32.33.0.255 v0 Duration of last voltage sag in phase L1 (M/M)
- 1 logical_name : octet_string[6] | "0100202100FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:32.34.0.255 v0 Magnitude of last voltage sag in phase L1 (M/M)
- 1 logical_name : octet_string[6] | "0100202200FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:32.37.0.255 v0 Duration of last voltage swell in phase L1 (M/M)
- 1 logical_name : octet_string[6] | "0100202500FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:32.38.0.255 v0 Magnitude of last voltage swell in phase L1 (M/M)
- 1 logical_name : octet_string[6] | "0100202600FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:32.7.0.255 v0 Instantaneous voltage L1 (M/M)
- 1 logical_name : octet_string[6] | "0100200700FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get          scaler=0 or-1, unit=V
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:4.7.0.255 v0 Instantaneous reactive export power (-R) (M/M)
- 1 logical_name : octet_string[6] | "0100040700FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:4.8.0.255 v0 Reactive energy export (-R) (M/M)
- 1 logical_name : octet_string[6] | "0100040800FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:4.8.1.255 v0 Reactive energy (-R) rate 1 (M/M)
- 1 logical_name : octet_string[6] | "0100040801FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:4.8.2.255 v0 Reactive energy (-R) rate 2 (M/M)
- 1 logical_name : octet_string[6] | "0100040802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:4.8.3.255 v0 Reactive energy (-R) rate 3 (M/M)
- 1 logical_name : octet_string[6] | "0100040803FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:4.8.4.255 v0 Reactive energy (-R) rate 4 (M/M)
- 1 logical_name : octet_string[6] | "0100040804FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:5.8.0.255 v0 Reactive energy QI (+Ri) (M/M)
- 1 logical_name : octet_string[6] | "0100050800FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:5.8.1.255 v0 Reactive energy (QI) rate 1 (O/O)

## IC 3 1-0:5.8.2.255 v0 Reactive energy (QI) rate 2 (O/O)
- 1 logical_name : octet_string[6] | "0100050802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:5.8.3.255 v0 Reactive energy (QI) rate 3 (O/O)
- 1 logical_name : octet_string[6] | "0100050803FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:5.8.4.255 v0 Reactive energy (QI) rate 4 (O/O)
- 1 logical_name : octet_string[6] | "0100050804FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:51.24.0.255 v0 Average current L2 (NA/M)
- 1 logical_name : octet_string[6] | "0100331800FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get          10 minutes
- 3 scaler_unit : scal_unit_type | choice({0,33},{-1,33},{-2,33}) | pub=-- pre=-- mgmt=Get          scaler=0,-1 or-2, unit=A
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:51.7.0.255 v0 Instantaneous current L2 (NA/M)
- 1 logical_name : octet_string[6] | "0100330700FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,33},{-1,33},{-2,33}) | pub=-- pre=-- mgmt=Get          scaler=0,-1 or-2, unit=A
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:52.24.0.255 v0 Average voltage L2 (NA/M)
- 1 logical_name : octet_string[6] | "0100341800FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get          10 minutes average
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get          scaler=0 or-1, unit=V
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:52.33.0.255 v0 Duration of last voltage sag in phase L2 (NA/M)
- 1 logical_name : octet_string[6] | "0100342100FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:52.34.0.255 v0 Magnitude of last voltage sag in phase L2 (NA/M)
- 1 logical_name : octet_string[6] | "0100342200FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:52.37.0.255 v0 Duration of last voltage swell in phase L2 (NA/M)
- 1 logical_name : octet_string[6] | "0100342500FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:52.38.0.255 v0 Magnitude of last voltage swell in phase L2 (NA/M)
- 1 logical_name : octet_string[6] | "0100342600FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:52.7.0.255 v0 Instantaneous voltage L2 (NA/M)
- 1 logical_name : octet_string[6] | "0100340700FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get          scaler=0 or-1, unit=V
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:6.8.0.255 v0 Reactive energy QII (+Rc) (M/M)
- 1 logical_name : octet_string[6] | "0100060800FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:6.8.1.255 v0 Reactive energy (QII) rate 1 (O/O)
- 1 logical_name : octet_string[6] | "0100060801FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:6.8.2.255 v0 Reactive energy (QII) rate 2 (O/O)
- 1 logical_name : octet_string[6] | "0100060802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:6.8.3.255 v0 Reactive energy (QII) rate 3 (O/O)
- 1 logical_name : octet_string[6] | "0100060803FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:6.8.4.255 v0 Reactive energy (QII) rate 4 (O/O)
- 1 logical_name : octet_string[6] | "0100060804FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:7.8.0.255 v0 Reactive energy QIII (-Ri) (M/M)
- 1 logical_name : octet_string[6] | "0100070800FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:7.8.1.255 v0 Reactive energy (QIII) rate 1 (O/O)
- 1 logical_name : octet_string[6] | "0100070801FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:7.8.2.255 v0 Reactive energy (QIII) rate 2 (O/O)
- 1 logical_name : octet_string[6] | "0100070802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:7.8.3.255 v0 Reactive energy (QIII) rate 3 (O/O)
- 1 logical_name : octet_string[6] | "0100070803FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:7.8.4.255 v0 Reactive energy (QIII) rate 4 (O/O)
- 1 logical_name : octet_string[6] | "0100070804FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:71.24.0.255 v0 Average current L3 (NA/M)
- 1 logical_name : octet_string[6] | "0100471800FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get          10 minutes
- 3 scaler_unit : scal_unit_type | choice({0,33},{-1,33},{-2,33}) | pub=-- pre=-- mgmt=Get          scaler=0,-1 or-2, unit=A
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:71.7.0.255 v0 Instantaneous current L3 (NA/M)
- 1 logical_name : octet_string[6] | "0100470700FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,33},{-1,33},{-2,33}) | pub=-- pre=-- mgmt=Get          scaler=0,-1 or-2, unit=A
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:72.24.0.255 v0 Average voltage L3 (NA/M)
- 1 logical_name : octet_string[6] | "0100481800FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get          10 minutes average voltage
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get          scaler=0 or-1, unit=V
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:72.33.0.255 v0 Duration of last voltage sag in phase L3 (NA/M)
- 1 logical_name : octet_string[6] | "0100482100FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:72.34.0.255 v0 Magnitude of last voltage sag in phase L3 (NA/M)
- 1 logical_name : octet_string[6] | "0100482200FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:72.37.0.255 v0 Duration of last voltage swell in phase L3 (NA/M)
- 1 logical_name : octet_string[6] | "0100482500FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,7} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:72.38.0.255 v0 Magnitude of last voltage swell in phase L3 (NA/M)
- 1 logical_name : octet_string[6] | "0100482600FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:72.7.0.255 v0 Instantaneous voltage L3 (NA/M)
- 1 logical_name : octet_string[6] | "0100480700FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | choice({0,35},{-1,35}) | pub=-- pre=-- mgmt=Get          scaler=0 or-1, unit=V
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:8.8.0.255 v0 Reactive energy QIV (-Rc) (M/M)
- 1 logical_name : octet_string[6] | "0100080800FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:8.8.1.255 v0 Reactive energy (QIV) rate 1 (O/O)
- 1 logical_name : octet_string[6] | "0100080801FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:8.8.2.255 v0 Reactive energy (QIV) rate 2 (O/O)
- 1 logical_name : octet_string[6] | "0100080802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:8.8.3.255 v0 Reactive energy (QIV) rate 3 (O/O)
- 1 logical_name : octet_string[6] | "0100080803FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get

## IC 3 1-0:8.8.4.255 v0 Reactive energy (QIV) rate 4 (O/O)
- 1 logical_name : octet_string[6] | "0100080804FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,32} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:9.7.0.255 v0 Instantaneous apparent import power (+VA) (O/O)
- 1 logical_name : octet_string[6] | "0100090700FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:9.8.0.255 v0 Apparent energy import (+VA) (O/O)
- 1 logical_name : octet_string[6] | "0100090800FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,31} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:9.8.1.255 v0 Apparent energy import (+VA) rate 1 (O/O)
- 1 logical_name : octet_string[6] | "0100090801FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,31} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:9.8.2.255 v0 Apparent energy import (+VA) rate 2 (O/O)
- 1 logical_name : octet_string[6] | "0100090802FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,31} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:9.8.3.255 v0 Apparent energy import (+VA) rate 3 (O/O)
- 1 logical_name : octet_string[6] | "0100090803FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,31} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:9.8.4.255 v0 Apparent energy import (+VA) rate 4 (O/O)
- 1 logical_name : octet_string[6] | "0100090804FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,31} | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 3 1-0:90.7.0.255 v0 Instantaneous current (sum over all phases) (M/M)
- 1 logical_name : octet_string[6] | "01005A0700FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get          total current (sum of all phases)
- 3 scaler_unit : scal_unit_type | choice({0,33},{-1,33},{-2,33}) | pub=-- pre=-- mgmt=Get          scaler=0,-1 or-2, unit=A
- 1 reset :  |  | pub=-- pre=-- mgmt=--

## IC 4 0-1:24.2.1.255 v0 M-Bus Value channel 1, instance 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180201FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-1:24.2.2.255 v0 M-Bus Value channel 1, instance 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180202FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-1:24.2.3.255 v0 M-Bus Value channel 1, instance 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180203FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-1:24.2.4.255 v0 M-Bus Value channel 1, instance 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180204FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-1:24.2.5.255 v0 M-Bus Value channel 1, instance 5 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180205FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-1:24.2.6.255 v0 M-Bus Value channel 1, instance 6 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180206FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)

## IC 4 0-1:24.2.7.255 v0 M-Bus Value channel 1, instance 7 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180207FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-1:24.2.8.255 v0 M-Bus Value channel 1, instance 8 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180208FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-2:24.2.1.255 v0 M-Bus Value channel 2, instance 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180201FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-2:24.2.2.255 v0 M-Bus Value channel 2, instance 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180202FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-2:24.2.3.255 v0 M-Bus Value channel 2, instance 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180203FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-2:24.2.4.255 v0 M-Bus Value channel 2, instance 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180204FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-2:24.2.5.255 v0 M-Bus Value channel 2, instance 5 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180205FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-2:24.2.6.255 v0 M-Bus Value channel 2, instance 6 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180206FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-2:24.2.7.255 v0 M-Bus Value channel 2, instance 7 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180207FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-2:24.2.8.255 v0 M-Bus Value channel 2, instance 8 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180208FF" | pub=-- pre=-- mgmt=Get

## IC 4 0-3:24.2.1.255 v0 M-Bus Value channel 3, instance 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180201FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-3:24.2.2.255 v0 M-Bus Value channel 3, instance 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180202FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-3:24.2.3.255 v0 M-Bus Value channel 3, instance 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180203FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-3:24.2.4.255 v0 M-Bus Value channel 3, instance 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180204FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-3:24.2.5.255 v0 M-Bus Value channel 3, instance 5 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180205FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-3:24.2.6.255 v0 M-Bus Value channel 3, instance 6 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180206FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-3:24.2.7.255 v0 M-Bus Value channel 3, instance 7 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180207FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-3:24.2.8.255 v0 M-Bus Value channel 3, instance 8 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180208FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-4:24.2.1.255 v0 M-Bus Value channel 4, instance 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180201FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-4:24.2.2.255 v0 M-Bus Value channel 4, instance 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180202FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-4:24.2.3.255 v0 M-Bus Value channel 4, instance 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180203FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-4:24.2.4.255 v0 M-Bus Value channel 4, instance 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180204FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-4:24.2.5.255 v0 M-Bus Value channel 4, instance 5 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180205FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-4:24.2.6.255 v0 M-Bus Value channel 4, instance 6 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180206FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-4:24.2.7.255 v0 M-Bus Value channel 4, instance 7 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180207FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 0-4:24.2.8.255 v0 M-Bus Value channel 4, instance 8 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180208FF" | pub=-- pre=-- mgmt=Get
- 2 value : choice(double_long,double_long_unsigned,octet_string) |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type |  | pub=-- pre=-- mgmt=Get, (Set)
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          time of last successful readout; format same as clock.time
- 1 reset :  |  | pub=-- pre=-- mgmt=(Action)

## IC 4 1-0:1.5.0.255 v0 Last Average Demand Register 1 - Active energy import (+A) (O/O)
- 1 logical_name : octet_string[6] | "0100010500FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 4 1-0:1.6.0.255 v0 Maximum Demand Register 1 - Active energy import (+A) (M/M)
- 1 logical_name : octet_string[6] | "0100010600FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:1.6.1.255 v0 Maximum Demand Register 2 - Active energy import (+A) - rate 1 (M/M)
- 1 logical_name : octet_string[6] | "0100010601FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:1.6.2.255 v0 Maximum Demand Register 3 - Active energy import (+A) - rate 2 (M/M)
- 1 logical_name : octet_string[6] | "0100010602FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:1.6.3.255 v0 Maximum Demand Register 4 - Active energy import (+A) - rate 3 (M/M)
- 1 logical_name : octet_string[6] | "0100010603FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:1.6.4.255 v0 Maximum Demand Register 5 - Active energy import (+A) - rate 4 (M/M)
- 1 logical_name : octet_string[6] | "0100010604FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:10.5.0.255 v0 Last Average Demand Register 6 - Apparent energy export (-VA) (O/O)
- 1 logical_name : octet_string[6] | "01000A0500FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:10.6.0.255 v0 Maximum Demand Register 26 - Apparent energy export (-VA) (O/O)
- 1 logical_name : octet_string[6] | "01000A0600FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:10.6.1.255 v0 Maximum Demand Register 27 - Apparent energy export (-VA) - rate 1 (O/O)
- 1 logical_name : octet_string[6] | "01000A0601FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get

## IC 4 1-0:10.6.2.255 v0 Maximum Demand Register 28 - Apparent energy export (-VA) - rate 2 (O/O)
- 1 logical_name : octet_string[6] | "01000A0602FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:10.6.3.255 v0 Maximum Demand Register 29 - Apparent energy export (-VA) - rate 3 (O/O)
- 1 logical_name : octet_string[6] | "01000A0603FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:10.6.4.255 v0 Maximum Demand Register 30 - Apparent energy export (-VA) - rate 4 (O/O)
- 1 logical_name : octet_string[6] | "01000A0604FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:13.3.0.255 v0 Minimum Power factor (+A/+VA) (O/O)
- 1 logical_name : octet_string[6] | "01000D0300FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {-3,255} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:13.5.0.255 v0 Last Average Power factor (+A/+VA) (O/O)
- 1 logical_name : octet_string[6] | "01000D0500FF" | pub=-- pre=-- mgmt=Get
- 2 value : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {-3,255} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get

## IC 4 1-0:2.5.0.255 v0 Last Average Demand Register 2 - Active energy export (−A) (O/O)
- 1 logical_name : octet_string[6] | "0100020500FF" | pub=-- pre=-- mgmt=Get          For the display purpose only
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get          For the display purpose only
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 1 reset : integer |  | pub=-- pre=-- mgmt=--           For the display purpose only

## IC 4 1-0:2.6.0.255 v0 Maximum Demand Register 6 - Active energy export (−A) (M/M)
- 1 logical_name : octet_string[6] | "0100020600FF" | pub=-- pre=-- mgmt=Get

## IC 4 1-0:2.6.1.255 v0 Maximum Demand Register 7 - Active energy export (−A) - rate 1 (M/M)
- 1 logical_name : octet_string[6] | "0100020601FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:2.6.2.255 v0 Maximum Demand Register 8 - Active energy export (−A) - rate 2 (M/M)
- 1 logical_name : octet_string[6] | "0100020602FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:2.6.3.255 v0 Maximum Demand Register 9 - Active energy export (−A) - rate 3 (M/M)
- 1 logical_name : octet_string[6] | "0100020603FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:2.6.4.255 v0 Maximum Demand Register 10 - Active energy export (−A) - rate 4 (M/M)
- 1 logical_name : octet_string[6] | "0100020604FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:3.5.0.255 v0 Last Average Demand Register 3 - Reactive energy import (+R) (O/O)
- 1 logical_name : octet_string[6] | "0100030500FF" | pub=-- pre=-- mgmt=Get          For the display purpose only
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get          For the display purpose only
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 1 reset : integer |  | pub=-- pre=-- mgmt=--           For the display purpose only

## IC 4 1-0:3.6.0.255 v0 Maximum Demand Register 11 - Reactive energy import (+R) (M/M)
- 1 logical_name : octet_string[6] | "0100030600FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          not use; return 0
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:3.6.1.255 v0 Maximum Demand Register 12 - Reactive energy import (+R) - rate 1 (M/M)
- 1 logical_name : octet_string[6] | "0100030601FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          not use; return 0
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:3.6.2.255 v0 Maximum Demand Register 13 - Reactive energy import (+R) - rate 2 (M/M)
- 1 logical_name : octet_string[6] | "0100030602FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          not use; return 0
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:3.6.3.255 v0 Maximum Demand Register 14 - Reactive energy import (+R) - rate 3 (M/M)
- 1 logical_name : octet_string[6] | "0100030603FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          not use; return 0
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:3.6.4.255 v0 Maximum Demand Register 15 - Reactive energy import (+R) - rate 4 (M/M)
- 1 logical_name : octet_string[6] | "0100030604FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          not use; return 0
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:4.5.0.255 v0 Last Average Demand Register 4 - Reactive energy export (-R) (O/O)
- 1 logical_name : octet_string[6] | "0100040500FF" | pub=-- pre=-- mgmt=Get          For the display purpose only
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get          For the display purpose only
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 1 reset : integer |  | pub=-- pre=-- mgmt=--           For the display purpose only

## IC 4 1-0:4.6.0.255 v0 Maximum Demand Register 16 - Reactive energy export (-R) (M/M)
- 1 logical_name : octet_string[6] | "0100040600FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          not use; return 0
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:4.6.1.255 v0 Maximum Demand Register 17 - Reactive energy export (-R) - rate 1 (M/M)

## IC 4 1-0:4.6.2.255 v0 Maximum Demand Register 18 - Reactive energy export (-R) - rate 2 (M/M)
- 1 logical_name : octet_string[6] | "0100040602FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          not use; return 0
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:4.6.3.255 v0 Maximum Demand Register 19 - Reactive energy export (-R) - rate 3 (M/M)
- 1 logical_name : octet_string[6] | "0100040603FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          not use; return 0
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:4.6.4.255 v0 Maximum Demand Register 20 - Reactive energy export (-R) - rate 4 (M/M)
- 1 logical_name : octet_string[6] | "0100040604FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          not use; return 0
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:9.5.0.255 v0 Last Average Demand Register 5 - Apparent energy import (+VA) (O/O)
- 1 logical_name : octet_string[6] | "0100090500FF" | pub=-- pre=-- mgmt=Get          For the display purpose only
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get          For the display purpose only
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get          For the display purpose only
- 1 reset : integer |  | pub=-- pre=-- mgmt=--           For the display purpose only

## IC 4 1-0:9.6.0.255 v0 Maximum Demand Register 21 - Apparent energy import (+VA) (O/O)
- 1 logical_name : octet_string[6] | "0100090600FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:9.6.1.255 v0 Maximum Demand Register 22 - Apparent energy import (+VA) - rate 1 (O/O)
- 1 logical_name : octet_string[6] | "0100090601FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:9.6.2.255 v0 Maximum Demand Register 23 - Apparent energy import (+VA) - rate 2 (O/O)
- 1 logical_name : octet_string[6] | "0100090602FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:9.6.3.255 v0 Maximum Demand Register 24 - Apparent energy import (+VA) - rate 3 (O/O)
- 1 logical_name : octet_string[6] | "0100090603FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 4 1-0:9.6.4.255 v0 Maximum Demand Register 25 - Apparent energy import (+VA) - rate 4 (O/O)
- 1 logical_name : octet_string[6] | "0100090604FF" | pub=-- pre=-- mgmt=Get
- 2 value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 4 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 5 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=--

## IC 5 1-0:1.24.0.255 v0 Average Import Power (+A) (M-D/M-D)
- 1 logical_name : octet_string[6] | "0100011800FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get
- 6 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 7 start_time_current : octet_string |  | pub=-- pre=-- mgmt=Get
- 8 period : double_long_unsigned | 60 | pub=-- pre=-- mgmt=Get
- 9 number_of_periods : long_unsigned | 15 | pub=-- pre=-- mgmt=Get, Set
- 1 reset :  |  | pub=-- pre=-- mgmt=--
- 2 next_period :  |  | pub=-- pre=-- mgmt=--

## IC 5 1-0:1.4.0.255 v0 Demand Register 1 - Active energy import (+A) (M/M)
- 1 logical_name : octet_string[6] | "0100010400FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get

## IC 5 1-0:10.4.0.255 v0 Demand Register 6 - Apparent energy export (-VA) (O/O)
- 1 logical_name : octet_string[6] | "01000A0400FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get
- 6 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 7 start_time_current : octet_string |  | pub=-- pre=-- mgmt=Get
- 8 period : double_long_unsigned | 900 | pub=-- pre=-- mgmt=Get, Set     Changing period of one instance will change the period of all instances
- 9 number_of_periods : long_unsigned | 1 | pub=-- pre=-- mgmt=Get, Set     Siliding demand optiona. Changing number_of_periods of one instance will
- 1 reset :  |  | pub=-- pre=-- mgmt=--
- 2 next_period :  |  | pub=-- pre=-- mgmt=--

## IC 5 1-0:15.24.0.255 v0 Average Total Power (|+A|+|-A|) (M-D/M-D)
- 1 logical_name : octet_string[6] | "01000F1800FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get
- 6 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 7 start_time_current : octet_string |  | pub=-- pre=-- mgmt=Get
- 8 period : double_long_unsigned | 60 | pub=-- pre=-- mgmt=Get
- 9 number_of_periods : long_unsigned | 15 | pub=-- pre=-- mgmt=Get, Set
- 1 reset :  |  | pub=-- pre=-- mgmt=--
- 2 next_period :  |  | pub=-- pre=-- mgmt=--

## IC 5 1-0:16.24.0.255 v0 Average Net Power (|+A|-|-A|) (O/O)
- 1 logical_name : octet_string[6] | "0100101800FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get
- 6 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 7 start_time_current : octet_string |  | pub=-- pre=-- mgmt=Get
- 8 period : double_long_unsigned | 60 | pub=-- pre=-- mgmt=Get
- 9 number_of_periods : long_unsigned | 15 | pub=-- pre=-- mgmt=Get, Set
- 1 reset :  |  | pub=-- pre=-- mgmt=--
- 2 next_period :  |  | pub=-- pre=-- mgmt=--

## IC 5 1-0:2.4.0.255 v0 Demand Register 2 - Active energy export (−A) (M/M)
- 1 logical_name : octet_string[6] | "0100020400FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | {0,27} | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get
- 6 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 7 start_time_current : octet_string |  | pub=-- pre=-- mgmt=Get
- 8 period : double_long_unsigned | 900 | pub=-- pre=-- mgmt=Get, Set     Changing period of one instance will change the period of all instances
- 9 number_of_periods : long_unsigned | 1 | pub=-- pre=-- mgmt=Get, Set     Siliding demand optiona. Changing number_of_periods of one instance will
- 1 reset :  |  | pub=-- pre=-- mgmt=--
- 2 next_period :  |  | pub=-- pre=-- mgmt=--

## IC 5 1-0:3.4.0.255 v0 Demand Register 3 - Reactive energy import (+R) (M/M)
- 1 logical_name : octet_string[6] | "0100030400FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get
- 6 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 7 start_time_current : octet_string |  | pub=-- pre=-- mgmt=Get
- 8 period : double_long_unsigned | 900 | pub=-- pre=-- mgmt=Get, Set     Changing period of one instance will change the period of all instances
- 9 number_of_periods : long_unsigned | 1 | pub=-- pre=-- mgmt=Get, Set     Siliding demand optiona. Changing number_of_periods of one instance will
- 1 reset :  |  | pub=-- pre=-- mgmt=--
- 2 next_period :  |  | pub=-- pre=-- mgmt=--

## IC 5 1-0:31.4.0.255 v0 Sliding Average current L1 (for fuse supervision) (M-D/M-D)
- 1 logical_name : octet_string[6] | "01001F0400FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | choice({0,33},{-1,33},{-2,33}) | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get
- 6 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 7 start_time_current : octet_string |  | pub=-- pre=-- mgmt=Get
- 8 period : double_long_unsigned | 1 | pub=-- pre=-- mgmt=Get
- 9 number_of_periods : long_unsigned | 90 | pub=-- pre=-- mgmt=Get, Set
- 1 reset :  |  | pub=-- pre=-- mgmt=--
- 2 next_period :  |  | pub=-- pre=-- mgmt=--

## IC 5 1-0:4.4.0.255 v0 Demand Register 4 - Reactive energy export (-R) (M/M)
- 1 logical_name : octet_string[6] | "0100040400FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | {0,29} | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get
- 6 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 7 start_time_current : octet_string |  | pub=-- pre=-- mgmt=Get
- 8 period : double_long_unsigned | 900 | pub=-- pre=-- mgmt=Get, Set     Changing period of one instance will change the period of all instances
- 9 number_of_periods : long_unsigned | 1 | pub=-- pre=-- mgmt=Get, Set     Siliding demand optiona. Changing number_of_periods of one instance will
- 1 reset :  |  | pub=-- pre=-- mgmt=--
- 2 next_period :  |  | pub=-- pre=-- mgmt=--

## IC 5 1-0:51.4.0.255 v0 Sliding Average current L2 (for fuse supervision) (NA/M-D)
- 1 logical_name : octet_string[6] | "0100330400FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | choice({0,33},{-1,33},{-2,33}) | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get
- 6 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 7 start_time_current : octet_string |  | pub=-- pre=-- mgmt=Get
- 8 period : double_long_unsigned | 1 | pub=-- pre=-- mgmt=Get
- 9 number_of_periods : long_unsigned | 90 | pub=-- pre=-- mgmt=Get, Set
- 1 reset :  |  | pub=-- pre=-- mgmt=--
- 2 next_period :  |  | pub=-- pre=-- mgmt=--

## IC 5 1-0:71.4.0.255 v0 Sliding Average current L3 (for fuse supervision) (NA/M-D)
- 1 logical_name : octet_string[6] | "0100470400FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | choice({0,33},{-1,33},{-2,33}) | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get
- 6 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 7 start_time_current : octet_string |  | pub=-- pre=-- mgmt=Get
- 8 period : double_long_unsigned | 1 | pub=-- pre=-- mgmt=Get
- 9 number_of_periods : long_unsigned | 90 | pub=-- pre=-- mgmt=Get, Set
- 1 reset :  |  | pub=-- pre=-- mgmt=--
- 2 next_period :  |  | pub=-- pre=-- mgmt=--

## IC 5 1-0:9.4.0.255 v0 Demand Register 5 - Apparent energy import (+VA) (O/O)
- 1 logical_name : octet_string[6] | "0100090400FF" | pub=-- pre=-- mgmt=Get
- 2 current_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 last_average_value : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 scaler_unit : scal_unit_type | {0,28} | pub=-- pre=-- mgmt=Get
- 5 status : unsigned | 0 | pub=-- pre=-- mgmt=Get
- 6 capture_time : octet_string |  | pub=-- pre=-- mgmt=Get
- 7 start_time_current : octet_string |  | pub=-- pre=-- mgmt=Get
- 8 period : double_long_unsigned | 900 | pub=-- pre=-- mgmt=Get, Set     Changing period of one instance will change the period of all instances
- 9 number_of_periods : long_unsigned | 1 | pub=-- pre=-- mgmt=Get, Set     Siliding demand optiona. Changing number_of_periods of one instance will
- 1 reset :  |  | pub=-- pre=-- mgmt=--
- 2 next_period :  |  | pub=-- pre=-- mgmt=--

## IC 6 0-0:14.0.1.255 v0 Register activation - Energy (M/M)
- 1 logical_name : octet_string[6] | "00000E0001FF" | pub=-- pre=-- mgmt=Get
- 2 register_assignment : array[32..*](register_assignment_item) |  | pub=-- pre=(Set) mgmt=Get, (Set)   Array size depends on the amount of rated registers supported; 32 mandatory,
- 3 mask_list : array[0..*] |  | pub=-- pre=Set mgmt=Get, Set
- 4 active_mask : octet_string[0..8] |  | pub=-- pre=-- mgmt=Get

## IC 6 0-0:14.0.2.255 v0 Register activation - Maximum Demand (M/M)
- 1 logical_name : octet_string[6] | "00000E0002FF" | pub=-- pre=-- mgmt=Get
- 2 register_assignment : array[16..*](register_assignment_item) |  | pub=-- pre=(Set) mgmt=Get, (Set)   Array size depends on the amount of rated registers supported; 16 mandatory,
- 3 mask_list : array[0..*] |  | pub=-- pre=Set mgmt=Get, Set
- 4 active_mask : octet_string[0..8] |  | pub=-- pre=-- mgmt=Get

## IC 7 0-0:98.1.0.255 v1 Data of billing period 1 (M/M)
- 1 logical_name : octet_string[6] | "0000620100FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range and entry

## IC 7 0-0:99.98.0.255 v1 Standard Event Log (M/M)
- 1 logical_name : octet_string[6] | "0000636200FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range
- 3 capture_objects : array[2](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, (Set)   clock;event code
- 4 capture_period : double_long_unsigned | 0 | pub=-- pre=-- mgmt=Get          asynchronously
- 5 sort_method : enum | 1 | pub=-- pre=-- mgmt=Get          unsorted (FIFO)
- 6 sort_object : capture_object_definition | {*,*-*:*.*.*.*,*,*} | pub=-- pre=-- mgmt=Get          unsorted
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [100..*] | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=Action

## IC 7 0-0:99.98.1.255 v1 Fraud Detection Log (M/M)
- 1 logical_name : octet_string[6] | "0000636201FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range
- 3 capture_objects : array[2](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, (Set)   clock;tamper event code
- 4 capture_period : double_long_unsigned | 0 | pub=-- pre=-- mgmt=Get          asynchronously
- 5 sort_method : enum | 1 | pub=-- pre=-- mgmt=Get          unsorted (FIFO)
- 6 sort_object : capture_object_definition | {*,*-*:*.*.*.*,*,*} | pub=-- pre=-- mgmt=Get          unsorted
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [30..*] | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=Action

## IC 7 0-0:99.98.2.255 v1 Disconnector Control Log (M-D/M-D)
- 1 logical_name : octet_string[6] | "0000636202FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range
- 3 capture_objects : array[2..3](capture_object_definition) | {{8, 0-0:1.0.0.255, 2, 0}, | pub=-- pre=-- mgmt=Get, (Set)   clock;control event code;limiter threshold
- 4 capture_period : double_long_unsigned | 0 | pub=-- pre=-- mgmt=Get          asynchronously
- 5 sort_method : enum | 1 | pub=-- pre=-- mgmt=Get          unsorted (FIFO)
- 6 sort_object : capture_object_definition | {*,*-*:*.*.*.*,*,*} | pub=-- pre=-- mgmt=Get          unsorted
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [10..*] | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=Action

## IC 7 0-0:99.98.3.255 v1 M-Bus Event Log (M-M/M-M)
- 1 logical_name : octet_string[6] | "0000636203FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range
- 3 capture_objects : array[2](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, (Set)   clock;event code
- 4 capture_period : double_long_unsigned | 0 | pub=-- pre=-- mgmt=Get          asynchronously
- 5 sort_method : enum | 1 | pub=-- pre=-- mgmt=Get          unsorted (FIFO)
- 6 sort_object : capture_object_definition | {*,*-*:*.*.*.*,*,*} | pub=-- pre=-- mgmt=Get          unsorted
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [10..*] | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=Action

## IC 7 0-0:99.98.4.255 v1 Power Quality Log (M/M)
- 1 logical_name : octet_string[6] | "0000636204FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range
- 3 capture_objects : array[2](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, (Set)   clock;event code
- 4 capture_period : double_long_unsigned | 0 | pub=-- pre=-- mgmt=Get          asynchronously
- 5 sort_method : enum | 1 | pub=-- pre=-- mgmt=Get          unsorted (FIFO)
- 6 sort_object : capture_object_definition | {*,*-*:*.*.*.*,*,*} | pub=-- pre=-- mgmt=Get          unsorted
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [100..*] | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=Action

## IC 7 0-0:99.98.5.255 v1 Communication Log (M/M)
- 1 logical_name : octet_string[6] | "0000636205FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range
- 3 capture_objects : array[2](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, (Set)   clock;communication event code
- 4 capture_period : double_long_unsigned | 0 | pub=-- pre=-- mgmt=Get          asynchronously
- 5 sort_method : enum | 1 | pub=-- pre=-- mgmt=Get          unsorted (FIFO)
- 6 sort_object : capture_object_definition | {*,*-*:*.*.*.*,*,*} | pub=-- pre=-- mgmt=Get          unsorted
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [100..*] | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=Action

## IC 7 0-0:99.98.6.255 v1 Communication Details Log (M/M)
- 1 logical_name : octet_string[6] | "0000636206FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range

## IC 7 0-1:24.3.0.255 v1 M-Bus Master Load profile for channel 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180300FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range and entry
- 3 capture_objects : array[2..*](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, Set     clock;AMR status; M-Bus Master value object;
- 4 capture_period : double_long_unsigned | 3600 | pub=-- pre=-- mgmt=Get, Set     every hour
- 5 sort_method : enum | choice(1,4) | pub=-- pre=-- mgmt=Get          unsorted (FIFO) or sorted (smallest)
- 6 sort_object : capture_object_definition | choice({*,*-*:*.*.*.*,*,*}, | pub=-- pre=-- mgmt=Get          unsorted or sorted by clock depending on choice in attr. sort_method i.e. if
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [240..*] | pub=-- pre=-- mgmt=Get          ≥10 days, optional set to restrict maximum capacity according to national laws
- 1 reset :  |  | pub=-- pre=-- mgmt=Action

## IC 7 0-1:24.5.0.255 v1 M-Bus Master Control log object 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180500FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range
- 3 capture_objects : array[2](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, (Set)   clock;control event code
- 4 capture_period : double_long_unsigned | 0 | pub=-- pre=-- mgmt=Get          asynchronously
- 5 sort_method : enum | 1 | pub=-- pre=-- mgmt=Get          unsorted (FIFO)
- 6 sort_object : capture_object_definition | {*,*-*:*.*.*.*,*,*} | pub=-- pre=-- mgmt=Get          unsorted
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [10..*] | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=Action

## IC 7 0-2:24.3.0.255 v1 M-Bus Master Load profile for channel 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180300FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range and entry
- 3 capture_objects : array[2..*](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, Set     clock;AMR status; M-Bus Master value object;
- 4 capture_period : double_long_unsigned | 3600 | pub=-- pre=-- mgmt=Get, Set     every hour
- 5 sort_method : enum | choice(1,4) | pub=-- pre=-- mgmt=Get          unsorted (FIFO) or sorted (smallest)
- 6 sort_object : capture_object_definition | choice({*,*-*:*.*.*.*,*,*}, | pub=-- pre=-- mgmt=Get          unsorted or sorted by clock depending on choice in attr. sort_method i.e. if
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [240..*] | pub=-- pre=-- mgmt=Get          ≥10 days, optional set to restrict maximum capacity according to national laws
- 1 reset :  |  | pub=-- pre=-- mgmt=Action

## IC 7 0-2:24.5.0.255 v1 M-Bus Master Control log object 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180500FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range
- 3 capture_objects : array[2](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, (Set)   clock;control event code
- 4 capture_period : double_long_unsigned | 0 | pub=-- pre=-- mgmt=Get          asynchronously
- 5 sort_method : enum | 1 | pub=-- pre=-- mgmt=Get          unsorted (FIFO)
- 6 sort_object : capture_object_definition | {*,*-*:*.*.*.*,*,*} | pub=-- pre=-- mgmt=Get          unsorted
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [10..*] | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=Action

## IC 7 0-3:24.3.0.255 v1 M-Bus Master Load profile for channel 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180300FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range and entry
- 3 capture_objects : array[2..*](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, Set     clock;AMR status; M-Bus Master value object;
- 4 capture_period : double_long_unsigned | 3600 | pub=-- pre=-- mgmt=Get, Set     every hour
- 5 sort_method : enum | choice(1,4) | pub=-- pre=-- mgmt=Get          unsorted (FIFO) or sorted (smallest)
- 6 sort_object : capture_object_definition | choice({*,*-*:*.*.*.*,*,*}, | pub=-- pre=-- mgmt=Get          unsorted or sorted by clock depending on choice in attr. sort_method i.e. if
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [240..*] | pub=-- pre=-- mgmt=Get          ≥10 days, optional set to restrict maximum capacity according to national laws
- 1 reset :  |  | pub=-- pre=-- mgmt=Action

## IC 7 0-3:24.5.0.255 v1 M-Bus Master Control log object 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180500FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range
- 3 capture_objects : array[2](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, (Set)   clock;control event code
- 4 capture_period : double_long_unsigned | 0 | pub=-- pre=-- mgmt=Get          asynchronously
- 5 sort_method : enum | 1 | pub=-- pre=-- mgmt=Get          unsorted (FIFO)
- 6 sort_object : capture_object_definition | {*,*-*:*.*.*.*,*,*} | pub=-- pre=-- mgmt=Get          unsorted
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [10..*] | pub=-- pre=-- mgmt=Get
- 1 reset :  |  | pub=-- pre=-- mgmt=Action

## IC 7 0-4:24.3.0.255 v1 M-Bus Master Load profile for channel 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180300FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range and entry

## IC 7 0-4:24.5.0.255 v1 M-Bus Master Control log object 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180500FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range

## IC 7 1-0:99.1.0.255 v1 Load profile with period 1 (M/M)
- 1 logical_name : octet_string[6] | "0100630100FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range and entry
- 3 capture_objects : array[2..*](capture_object_definition) | {{8,0-0:1.0.0.255,2,0},{1,0-0:96.10.1.255,2,0}, {3,1- | pub=-- pre=-- mgmt=Get, Set     clock;AMR profile status;
- 4 capture_period : double_long_unsigned | choice(300, 600, 900, 1800, 3600) | pub=-- pre=-- mgmt=Get, Set     15 minutes
- 5 sort_method : enum | choice(1,4) | pub=-- pre=-- mgmt=Get          unsorted (FIFO) or sorted (smallest)
- 6 sort_object : capture_object_definition | choice({*,*-*:*.*.*.*,*,*}, | pub=-- pre=-- mgmt=Get          unsorted or sorted by clock depending on choice in attr. sort_method i.e. if
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [960..*] | pub=-- pre=-- mgmt=Get, (Set)   ≥10 days, optional set to restrict maximum capacity according to national laws
- 1 reset :  |  | pub=-- pre=-- mgmt=Action

## IC 7 1-0:99.14.0.255 v1 Power Quality Profile (M/M)
- 1 logical_name : octet_string[6] | "0100630E00FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range

## IC 7 1-0:99.2.0.255 v1 Load profile with period 2 (M/M)
- 1 logical_name : octet_string[6] | "0100630200FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range and entry
- 3 capture_objects : array[2..*](capture_object_definition) | {{8,0-0:1.0.0.255,2,0},{1,0-0:96.10.2.255,2,0},{3,1- | pub=-- pre=-- mgmt=Get, Set     clock;AMR profile status; choice amongst rated registers, etc.
- 4 capture_period : double_long_unsigned | choice(86400, 300, 600, 900, 1800, 3600) | pub=-- pre=-- mgmt=Get, Set     daily
- 5 sort_method : enum | choice(1,4) | pub=-- pre=-- mgmt=Get          unsorted (FIFO) or sorted (smallest)
- 6 sort_object : capture_object_definition | choice({*,*-*:*.*.*.*,*,*}, | pub=-- pre=-- mgmt=Get          unsorted or sorted by clock depending on choice in attr. sort_method i.e. if
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [240..*] | pub=-- pre=-- mgmt=Get, (Set)   ≥10 days, optional set to restrict maximum capacity according to national laws
- 1 reset :  |  | pub=-- pre=-- mgmt=Action

## IC 7 1-0:99.97.0.255 v1 Power Failure Event Log (M/M)
- 1 logical_name : octet_string[6] | "0100636100FF" | pub=-- pre=-- mgmt=Get
- 2 buffer : array |  | pub=-- pre=-- mgmt=Get          selective access per range
- 3 capture_objects : array[2](capture_object_definition) | {{8,0-0:1.0.0.255,2,0}, | pub=-- pre=-- mgmt=Get, (Set)   clock;duration of long power failures in any phase
- 4 capture_period : double_long_unsigned | 0 | pub=-- pre=-- mgmt=Get          asynchronously
- 5 sort_method : enum | 1 | pub=-- pre=-- mgmt=Get          unsorted (FIFO)
- 6 sort_object : capture_object_definition | {*,*-*:*.*.*.*,*,*} | pub=-- pre=-- mgmt=Get          unsorted
- 7 entries_in_use : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 profile_entries : double_long_unsigned | [10..*] | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=Action

## IC 8 0-0:1.0.0.255 v0 Clock (M/M)
- 1 logical_name : octet_string[6] | "0000010000FF" | pub= pre= mgmt=Get
- 2 time : octet_string[12] |  | pub=-- pre=Set mgmt=Get, Set     Current date and time as local time, deviation can be handeled or set to
- 3 time_zone : long | -60 | pub=-- pre=Set mgmt=Get, Set
- 4 status : unsigned |  | pub=-- pre= mgmt=Get
- 5 daylights_savings_begin : octet_string[12] | "FFFF03FE07020000008000FF" | pub=-- pre=Set mgmt=Get, Set     last sunday in March at 02:00
- 6 daylights_savings_end : octet_string[12] | "FFFF0AFE07030000008000FF" | pub=-- pre=Set mgmt=Get, Set     last sunday in October at 03:00
- 7 daylights_savings_deviation : integer | 60 | pub=-- pre=Set mgmt=Get, Set
- 8 daylights_savings_enabled : boolean | 1 | pub=-- pre=Set mgmt=Get, Set
- 9 clock_base : enum | 1 | pub=-- pre= mgmt=Get          internal crystal (by default)

## IC 9 0-0:10.0.1.255 v0 Predefined Scripts - MDI reset / end of billing period (M/M)
- 1 logical_name : octet_string[6] | "00000A0001FF" | pub=-- pre=-- mgmt=Get
- 2 scripts : scripts |  | pub=-- pre=-- mgmt=(Get)        The attribute's access rights must be declared in CTI file. Allowed possibilities -
- 1 execute : long_unsigned | 1 | pub=-- pre=-- mgmt=Action       The activation of this scripts is performed by calling the execute() method to

## IC 9 0-0:10.0.100.255 v0 Tariffication script table (M/M)
- 1 logical_name : octet_string[6] | "00000A0064FF" | pub=-- pre=-- mgmt=Get
- 2 scripts : scripts | Choice( | pub=-- pre=-- mgmt=Get, Set     Set to be able to add also the tariff activation script for load management.
- 1 execute : long_unsigned |  | pub=-- pre=-- mgmt=(Action)     Execute typically not needed since tariffication always controlled only

## IC 9 0-0:10.0.103.255 v0 Load Mgmt script table (M-L/M-L)
- 1 logical_name : octet_string[6] | "00000A0067FF" | pub=-- pre=-- mgmt=Get
- 2 scripts : array[4..*](script9) | { | pub=-- pre=-- mgmt=Get          connect and disconnect methods of the load mgmt objects (relays), see also

## IC 9 0-0:10.0.106.255 v0 Disconnector script table (M-D/M-D)
- 1 logical_name : octet_string[6] | "00000A006AFF" | pub=-- pre=-- mgmt=Get
- 2 scripts : array[4](script9) | { | pub=-- pre=-- mgmt=Get          connect and disconnect scripts, 1 and 2 model local disconnection and local
- 1 execute : long_unsigned |  | pub=-- pre=-- mgmt=--           Executes the script specified in parameter data.

## IC 9 0-0:10.0.107.255 v0 Predefined Scripts - Image activation (M/M)
- 1 logical_name : octet_string[6] | "00000A006BFF" | pub=-- pre=-- mgmt=Get
- 2 scripts : scripts |  | pub=-- pre=-- mgmt=(Get)        The attribute's access rights must be declared in CTI file. Allowed possibilities -
- 1 execute : long_unsigned | 1 | pub=-- pre=-- mgmt=Action       The activation of this scripts is performed by calling the execute() method to

## IC 9 0-0:10.0.108.255 v0 Push script table (M/M)
- 1 logical_name : octet_string[6] | "00000A006CFF" | pub=-- pre=-- mgmt=Get

## IC 9 0-0:10.0.111.255 v0 IDIS function control script table (M/M)
- 1 logical_name : octet_string[6] | "00000A006FFF" | pub=-- pre=-- mgmt=Get
- 2 scripts : array[8](script9) | { | pub=-- pre=-- mgmt=Get          scripts to enable and disable the capturing of load profile 1 and 2 (opt-in, opt-
- 1 execute : long_unsigned |  | pub=-- pre=-- mgmt=--           Executes the script specified in parameter data.

## IC 9 0-1:10.0.106.255 v0 M-Bus Disconnector script table (M-M/M-M)
- 1 logical_name : octet_string[6] | "00010A006AFF" | pub=-- pre=-- mgmt=Get

## IC 9 0-1:10.0.111.255 v0 M-Bus function control script table (M-M/M-M)
- 1 logical_name : octet_string[6] | "00010A006FFF" | pub=-- pre=-- mgmt=Get
- 2 scripts : array[10](script9) | { | pub=-- pre=-- mgmt=Get          scripts to enable and disable the capturing of load profile 1 and 2 (opt-in, opt-
- 1 execute : long_unsigned |  | pub=-- pre=-- mgmt=--           Executes the script specified in parameter data.

## IC 11 0-0:11.0.0.255 v0 Special Days Table (M/M)
- 1 logical_name : octet_string[6] | "00000B0000FF" | pub=-- pre=-- mgmt=Get
- 2 entries : array[0..30] |  | pub=-- pre=Set mgmt=Get, Set

## IC 11 0-0:11.0.1.255 v0 Disconnect Control Special Days Table (M-D/M-D)
- 1 logical_name : octet_string[6] | "00000B0001FF" | pub=-- pre=-- mgmt=Get
- 2 entries : array[0..30] |  | pub=-- pre=Set mgmt=Get, Set

## IC 11 0-0:11.0.2.255 v0 Load Mgmt Special Days Table (M-L/M-L)
- 1 logical_name : octet_string[6] | "00000B0002FF" | pub=-- pre=-- mgmt=Get
- 2 entries : array[0..30] |  | pub=-- pre=Set mgmt=Get, Set

## IC 11 0-1:11.0.1.255 v0 M-Bus Disconnect Control Special Days Table (M-M/M-M)
- 1 logical_name : octet_string[6] | "00010B0001FF" | pub=-- pre=-- mgmt=Get
- 2 entries : array[0..30] |  | pub=-- pre=Set mgmt=Get, Set

## IC 15 0-0:40.0.0.255 v3 Current association (M/M)
- 1 logical_name : octet_string[6] | "0000280000FF" | pub=Get pre=-- mgmt=Get
- 2 object_list : object_list_type |  | pub=Get pre=-- mgmt=Get
- 3 associated_partners_id : associated_partners_type |  | pub=Get pre=-- mgmt=Get
- 4 application_context_name : application_context_name |  | pub=Get pre=-- mgmt=Get
- 5 xDLMS_context_info : xDLMS_context_type |  | pub=Get pre=-- mgmt=Get
- 6 authentication_mechanism_name : mechanism_name_structure |  | pub=Get pre=-- mgmt=Get, (Set)      Optionally Set can be used to restrict the next association to a specific
- 7 secret : octet_string |  | pub=-- pre=-- mgmt=(Set)           In case of using LLS one can use attr 7 of Current Assoc. to change the LLS PW
- 8 association_status : enum |  | pub=Get pre=-- mgmt=Get
- 9 security_setup_reference : octet_string[6] | "00002B0000FF" | pub=Get pre=-- mgmt=Get
- 10 user_list : array |  | pub=Get pre=-- mgmt=Get
- 11 current_user : struct(unsigned,visible_string) |  | pub=Get pre=-- mgmt=Get
- 1 reply_to_HLS_authentication :  |  | pub=-- pre=-- mgmt=Action
- 2 change_HLS_secret :  |  | pub=-- pre=-- mgmt=(Action)        For changing the HLS secret in case of using MD5 or SHA-1
- 3 add_object :  |  | pub=-- pre=-- mgmt=--
- 4 remove_object :  |  | pub=-- pre=-- mgmt=--
- 5 add_user :  |  | pub=-- pre=-- mgmt=--
- 6 remove_user :  |  | pub=-- pre=-- mgmt=--

## IC 17 0-0:41.0.0.255 v0 SAP Assignment (M/M)
- 1 logical_name : octet_string[6] | "0000290000FF" | pub=Get pre=-- mgmt=Get
- 2 SAP_assignment_list : asslist_type | {{1, *}} | pub=Get pre=-- mgmt=Get             One logical device, Server SAP 1
- 1 connect_logical_device :  |  | pub=-- pre=-- mgmt=--

## IC 18 0-0:44.0.0.255 v0 Image transfer (M/M)
- 1 logical_name : octet_string[6] | "00002C0000FF" | pub=-- pre=-- mgmt=Get
- 2 image_block_size : double_long_unsigned |  | pub=-- pre=-- mgmt=Get          block size in bytes
- 3 image_transferred_block_status : bit_string |  | pub=-- pre=-- mgmt=Get          each bit provides info abouot one individual image block
- 4 image_first not_transferred_block_number : double_long_unsigned |  | pub=-- pre=-- mgmt=Get          provides block number of the first missing block
- 5 image_transfer_enabled : boolean |  | pub=-- pre=-- mgmt=Get, Set     enabled or not; detail information in image_transfer_status
- 6 image_transfer status : enum |  | pub=-- pre=-- mgmt=Get          detailed status of image transfer process
- 7 image_to_activate_info : array |  | pub=-- pre=-- mgmt=Get
- 1 image_transfer_initiate : struct(octet_string,double_long_unsigned) |  | pub=-- pre=-- mgmt=Action       initiates the transfer process; includes data in format
- 2 image_block_transfer : struct(double_long_unsigned,octet_string,) |  | pub=-- pre=Action mgmt=Action       transfers one single block; includes data in format
- 3 image_verify : integer |  | pub=-- pre=-- mgmt=Action       verifies the integrity before activation; result can be
- 4 image_activate : integer |  | pub=-- pre=-- mgmt=Action       activates the transferred and verified image; result can be

## IC 19 0-0:20.0.0.255 v1 IEC local port setup - IEC Optical port (O/O)
- 1 logical_name : octet_string[6] | "0000140000FF" | pub=-- pre=-- mgmt=Get
- 2 default_mode : enum |  | pub=-- pre=Set mgmt=Get, Set
- 3 default_baud : enum |  | pub=-- pre=Set mgmt=Get, Set
- 4 prop_baud : enum |  | pub=-- pre=Set mgmt=Get, Set
- 5 response_time : enum |  | pub=-- pre=Set mgmt=Get, Set
- 6 device_addr : octet_string |  | pub=-- pre=Set mgmt=Get, Set
- 7 pass_p1 : octet_string |  | pub=-- pre=Set mgmt=Set
- 8 pass_p2 : octet_string |  | pub=-- pre=Set mgmt=Set

## IC 20 0-0:13.0.0.255 v0 Activity Calendar (M/M)

## IC 20 0-0:13.0.1.255 v0 Disconnect Control Activity Calendar (M-D/M-D)
- 1 logical_name : octet_string[6] | "00000D0001FF" | pub=-- pre=-- mgmt=Get
- 2 calendar_name_active : octet_string[0..8] |  | pub=-- pre=-- mgmt=Get
- 3 season_profile_active : array[0..*] |  | pub=-- pre=-- mgmt=Get
- 4 week_profile_table_active : array[0..*] |  | pub=-- pre=-- mgmt=Get
- 5 day_profile_table_active : array[0..*] |  | pub=-- pre=-- mgmt=Get
- 6 calendar_name_passive : octet_string[0..8] |  | pub=-- pre=Set mgmt=Get, Set
- 7 season_profile_passive : array[0..*] |  | pub=-- pre=Set mgmt=Get, Set
- 8 week_profile_table_passive : array[0..*] |  | pub=-- pre=Set mgmt=Get, Set
- 9 day_profile_table_passive : array[0..*] |  | pub=-- pre=Set mgmt=Get, Set
- 10 activate_passive_calendar_time : octet_string[12] |  | pub=-- pre=Set mgmt=Get, Set
- 1 activate_passive_calendar : integer |  | pub=-- pre=(Action) mgmt=(Action)

## IC 20 0-0:13.0.2.255 v0 Load Mgmt Activity Calendar (M-L/M-L)
- 1 logical_name : octet_string[6] | "00000D0002FF" | pub=-- pre=-- mgmt=Get
- 2 calendar_name_active : octet_string[0..8] |  | pub=-- pre=-- mgmt=Get
- 3 season_profile_active : array[0..*] |  | pub=-- pre=-- mgmt=Get
- 4 week_profile_table_active : array[0..*] |  | pub=-- pre=-- mgmt=Get
- 5 day_profile_table_active : array[0..*] |  | pub=-- pre=-- mgmt=Get
- 6 calendar_name_passive : octet_string[0..8] |  | pub=-- pre=Set mgmt=Get, Set
- 7 season_profile_passive : array[0..*] |  | pub=-- pre=Set mgmt=Get, Set
- 8 week_profile_table_passive : array[0..*] |  | pub=-- pre=Set mgmt=Get, Set
- 9 day_profile_table_passive : array[0..*] |  | pub=-- pre=Set mgmt=Get, Set
- 10 activate_passive_calendar_time : octet_string[12] |  | pub=-- pre=Set mgmt=Get, Set
- 1 activate_passive_calendar : integer |  | pub=-- pre=(Action) mgmt=(Action)

## IC 20 0-1:13.0.1.255 v0 M-Bus Disconnect Control Activity Calendar (M-M/M-M)
- 1 logical_name : octet_string[6] | "00010D0001FF" | pub=-- pre=-- mgmt=Get
- 2 calendar_name_active : octet_string[0..8] |  | pub=-- pre=-- mgmt=Get
- 3 season_profile_active : array[0..*] |  | pub=-- pre=-- mgmt=Get
- 4 week_profile_table_active : array[0..*] |  | pub=-- pre=-- mgmt=Get
- 5 day_profile_table_active : array[0..*] |  | pub=-- pre=-- mgmt=Get
- 6 calendar_name_passive : octet_string[0..8] |  | pub=-- pre=Set mgmt=Get, Set
- 7 season_profile_passive : array[0..*] |  | pub=-- pre=Set mgmt=Get, Set
- 8 week_profile_table_passive : array[0..*] |  | pub=-- pre=Set mgmt=Get, Set
- 9 day_profile_table_passive : array[0..*] |  | pub=-- pre=Set mgmt=Get, Set
- 10 activate_passive_calendar_time : octet_string[12] |  | pub=-- pre=Set mgmt=Get, Set
- 1 activate_passive_calendar : integer |  | pub=-- pre=(Action) mgmt=(Action)

## IC 21 0-0:16.1.0.255 v0 Alarm Monitor 1 (M/M)
- 1 logical_name : octet_string[6] | "0000100100FF" | pub=-- pre=-- mgmt=Get
- 2 thresholds : array[1](double_long_unsigned) | {0} | pub=-- pre=-- mgmt=Get          Monitored value is Alarm descriptor 1. Value 0 in threshold means if any of the
- 3 monitored_value : value_definition | {1, 0-0:97.98.20.255, 2} | pub=-- pre=-- mgmt=Get
- 4 actions : array[1](action_set) | {{{0-0:10.0.108.255,4} , {0-0:10.0.108.255,0}}} | pub=-- pre=-- mgmt=Get, Set     triggers push on alarm in case of occurence, no action is triggered in case the

## IC 21 0-0:16.1.1.255 v0 Alarm Monitor 2 (M/M)
- 1 logical_name : octet_string[6] | "0000100101FF" | pub=-- pre=-- mgmt=Get
- 2 thresholds : array[1](double_long_unsigned) | {0} | pub=-- pre=-- mgmt=Get          Monitored value is Alarm descriptor 2. Value 0 in threshold means if any of the
- 3 monitored_value : value_definition | {1, 0-0:97.98.21.255, 2} | pub=-- pre=-- mgmt=Get
- 4 actions : array[1](action_set) | {{{0-0:10.0.108.255,4} , {0-0:10.0.108.255,0}}} | pub=-- pre=-- mgmt=Get, Set     triggers push on alarm in case of occurence, no action is triggered in case the

## IC 21 1-0:31.4.0.255 v0 Supervision monitor 1 - Fuse supervision L1 (M-D/M-D)
- 1 logical_name : octet_string[6] | "01001F0400FF" | pub=-- pre=-- mgmt=Get
- 2 thresholds : array[1] |  | pub=-- pre=-- mgmt=Get, Set     The threshold is of the same type as the monitored attribute of the referenced
- 3 monitored_value : value_definition | {5, 1-0:31.4.0.255, 2} | pub=-- pre=-- mgmt=Get, Set     Instantaneous value current per phase or average current for supervision
- 4 actions : array[1](action_set) | choice( | pub=-- pre=-- mgmt=Get, Set

## IC 21 1-0:51.4.0.255 v0 Supervision monitor 2 - Fuse supervision L2 (NA/M-D)
- 1 logical_name : octet_string[6] | "0100330400FF" | pub=-- pre=-- mgmt=Get
- 2 thresholds : array[1] |  | pub=-- pre=-- mgmt=Get, Set     The threshold is of the same type as the monitored attribute of the referenced
- 3 monitored_value : value_definition | {5, 1-0:51.4.0.255, 2} | pub=-- pre=-- mgmt=Get, Set     Instantaneous value current per phase or average current for supervision
- 4 actions : array[1](action_set) | choice( | pub=-- pre=-- mgmt=Get, Set

## IC 21 1-0:71.4.0.255 v0 Supervision monitor 3 - Fuse supervision L3 (NA/M-D)
- 1 logical_name : octet_string[6] | "0100470400FF" | pub=-- pre=-- mgmt=Get
- 2 thresholds : array[1] |  | pub=-- pre=-- mgmt=Get, Set     The threshold is of the same type as the monitored attribute of the referenced
- 3 monitored_value : value_definition | {5, 1-0:71.4.0.255, 2} | pub=-- pre=-- mgmt=Get, Set     Instantaneous value current per phase or average current for supervision
- 4 actions : array[1](action_set) | choice( | pub=-- pre=-- mgmt=Get, Set

## IC 22 0-0:15.0.0.255 v0 End of billing period 1 scheduler (M/M)
- 1 logical_name : octet_string[6] | "00000F0000FF" | pub=-- pre=-- mgmt=Get
- 2 executed_script : script22 | {0-0:10.0.1.255,1} | pub=-- pre=-- mgmt=Get          "MDI reset / end of billing period"
- 3 type : enum | 1 | pub=-- pre=-- mgmt=Get, (Set)    1 is mandatory (Other are optional.
- 4 execution_time : array[0..1](execution_time_date) |  | pub=-- pre=-- mgmt=Get, Set     at midnight (or any other time) of the first day of every month; the execution

## IC 22 0-0:15.0.1.255 v0 Disconnect control scheduler (M-D/M-D)
- 1 logical_name : octet_string[6] | "00000F0001FF" | pub=-- pre=-- mgmt=Get
- 2 executed_script : script22 | {0-0:10.0.106.255, [1..4]} | pub=-- pre=-- mgmt=Get, Set     Connect or disconnect script of disconnector script table (0-0:10.0.106.255)
- 3 type : enum | 1 | pub=-- pre=-- mgmt=Get, (Set)    1 is mandatory (others are optional.
- 4 execution_time : array[0..1](execution_time_date) |  | pub=-- pre=-- mgmt=Get, Set     dedicated timepoint for connection or disconnection; the execution can be

## IC 22 0-0:15.0.2.255 v0 Image transfer activation scheduler (M/M)
- 1 logical_name : octet_string[6] | "00000F0002FF" | pub=-- pre=-- mgmt=Get
- 2 executed_script : script22 | {0-0:10.0.107.255,1} | pub=-- pre=-- mgmt=Get, (Set)   activate image
- 3 type : enum | 1 | pub=-- pre=-- mgmt=Get, (Set)    1 is mandatory (Other are optional.
- 4 execution_time : array[0..1](execution_time_date) |  | pub=-- pre=-- mgmt=Get, Set     the execution can be disabled with writing empty array or {{"FFFFFFFF",

## IC 22 0-0:15.0.7.255 v0 IDIS function control scheduler (M/M)
- 1 logical_name : octet_string[6] | "00000F0007FF" | pub=-- pre=-- mgmt=Get
- 2 executed_script : script22 | {0-0:10.0.111.255, [1..8]} | pub=-- pre=-- mgmt=Get, Set
- 3 type : enum | 1 | pub=-- pre=-- mgmt=Get, (Set)    1 is mandatory (others are optional.
- 4 execution_time : array[0..1](execution_time_date) |  | pub=-- pre=-- mgmt=Get, Set     dedicated timepoint for enabling and disabling functions; the execution can be

## IC 22 0-1:15.0.1.255 v0 M-Bus Disconnect control scheduler (M-M/M-M)
- 1 logical_name : octet_string[6] | "00010F0001FF" | pub=-- pre=-- mgmt=Get
- 2 executed_script : script22 | {0-1:10.0.106.255, [1..16]} | pub=-- pre=-- mgmt=Get, Set
- 3 type : enum | 1 | pub=-- pre=-- mgmt=Get, (Set)    1 is mandatory (Other are optional.
- 4 execution_time : array[0..1](execution_time_date) | {{"FFFFFFFF", "FFFFFFFFFF"}} | pub=-- pre=-- mgmt=Get, Set     dedicated timepoint for connection or disconnection

## IC 22 0-1:15.0.4.255 v0 Push action scheduler - Interval_1 (M/M)
- 1 logical_name : octet_string[6] | "00010F0004FF" | pub=-- pre=-- mgmt=Get
- 2 executed_script : script22 | {0-0:10.0.108.255,1} | pub=-- pre=-- mgmt=Get, (Set)
- 3 type : enum | 5 | pub=-- pre=-- mgmt=Get, (Set)
- 4 execution_time : array[0..*](execution_time_date) |  | pub=-- pre=-- mgmt=Get, Set

## IC 22 0-1:15.0.7.255 v0 M-Bus function control scheduler (M-M/M-M)
- 1 logical_name : octet_string[6] | "00010F0007FF" | pub=-- pre=-- mgmt=Get
- 2 executed_script : script22 | {0-1:10.0.111.255, [1..10]} | pub=-- pre=-- mgmt=Get, Set
- 3 type : enum | 1 | pub=-- pre=-- mgmt=Get, (Set)    1 is mandatory (others are optional.
- 4 execution_time : array[0..1](execution_time_date) |  | pub=-- pre=-- mgmt=Get, Set     dedicated timepoint for enabling and disabling functions; the execution can be

## IC 22 0-2:15.0.4.255 v0 Push action scheduler - Interval_2 (M/M)
- 1 logical_name : octet_string[6] | "00020F0004FF" | pub=-- pre=-- mgmt=Get
- 2 executed_script : script22 | {0-0:10.0.108.255,2} | pub=-- pre=-- mgmt=Get, (Set)
- 3 type : enum | 5 | pub=-- pre=-- mgmt=Get, (Set)
- 4 execution_time : array[0..*](execution_time_date) |  | pub=-- pre=-- mgmt=Get, Set

## IC 22 0-3:15.0.4.255 v0 Push action scheduler - Interval_3 (M/M)
- 1 logical_name : octet_string[6] | "00030F0004FF" | pub=-- pre=-- mgmt=Get
- 2 executed_script : script22 | {0-0:10.0.108.255,3} | pub=-- pre=-- mgmt=Get, (Set)
- 3 type : enum | 5 | pub=-- pre=-- mgmt=Get, (Set)
- 4 execution_time : array[0..*](execution_time_date) |  | pub=-- pre=-- mgmt=Get, Set

## IC 22 0-4:15.0.4.255 v0 Push action scheduler - Consumer Information (M-C/M-C)
- 1 logical_name : octet_string[6] | "00040F0004FF" | pub=-- pre=-- mgmt=Get
- 2 executed_script : script22 | {0-0:10.0.108.255,8} | pub=-- pre=-- mgmt=Get, (Set)
- 3 type : enum | 5 | pub=-- pre=-- mgmt=Get, (Set)
- 4 execution_time : array[0..*](execution_time_date) | { | pub=-- pre=-- mgmt=Get, Set     By default push every 15 seconds

## IC 23 0-0:22.0.0.255 v1 IEC HDLC setup - HDLC Optical port (M/M)
- 1 logical_name : octet_string[6] | "0000160000FF" | pub=-- pre=-- mgmt=Get
- 2 comm_speed : enum | 5 | pub=-- pre=Set mgmt=Get, Set
- 3 window_size_transmit : unsigned | 1 | pub=-- pre=Set mgmt=Get, Set
- 4 window_size_receive : unsigned | 1 | pub=-- pre=Set mgmt=Get, Set
- 5 max_info_field_lenght_transmit : long_unsigned | [32..2030] | pub=-- pre=Set mgmt=Get, Set
- 6 max_info_field_lenght_receive : long_unsigned | [32..2030] | pub=-- pre=Set mgmt=Get, Set
- 7 inter_octet_time_out : long_unsigned | [20..6000] | pub=-- pre=Set mgmt=Get, Set
- 8 inactivity_time_out : long_unsigned |  | pub=-- pre=Set mgmt=Get, Set
- 9 device_address : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set

## IC 23 0-1:22.0.0.255 v1 IEC HDLC setup - Consumer Information Interface (M-C/M-C)
- 1 logical_name : octet_string[6] | "0001160000FF" | pub=-- pre=-- mgmt=Get
- 2 comm_speed : enum |  | pub=-- pre=Set mgmt=Get, Set
- 3 window_size_transmit : unsigned |  | pub=-- pre=Set mgmt=Get, Set
- 4 window_size_receive : unsigned |  | pub=-- pre=Set mgmt=Get, Set
- 5 max_info_field_lenght_transmit : long_unsigned |  | pub=-- pre=Set mgmt=Get, Set
- 6 max_info_field_lenght_receive : long_unsigned |  | pub=-- pre=Set mgmt=Get, Set
- 7 inter_octet_time_out : long_unsigned |  | pub=-- pre=Set mgmt=Get, Set
- 8 inactivity_time_out : long_unsigned |  | pub=-- pre=Set mgmt=Get, Set
- 9 device_address : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set

## IC 27 0-0:2.0.0.255 v1 Modem configuration (M-G/M-G)
- 1 logical_name : octet_string[6] | "0000020000FF" | pub=-- pre=-- mgmt=Get
- 2 comm_speed : enum |  | pub=-- pre=-- mgmt=Get, Set
- 3 initialization_string : array |  | pub=-- pre=-- mgmt=Get, Set
- 4 modem_profile : array |  | pub=-- pre=-- mgmt=Get, Set

## IC 28 0-0:2.2.0.255 v2 Auto answer (M-G/M-G)
- 1 logical_name : octet_string[6] | "0000020200FF" | pub=-- pre=-- mgmt=Get
- 2 mode : enum |  | pub=-- pre=-- mgmt=Get, Set
- 3 listening_window : array[0..*] |  | pub=-- pre=-- mgmt=Get, Set     Array[0] equals always listening
- 4 status : enum |  | pub=-- pre=-- mgmt=Get, Set
- 5 number_of_calls : unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 6 number_of_rings : nr_rings_type |  | pub=-- pre=-- mgmt=Get, Set
- 7 list_of_allowed_callers : array[0..*](list_of_allowed_callers_element) |  | pub=-- pre=-- mgmt=Get, Set     phone number is an ASCII coded octet-string of phone number length

## IC 29 0-0:2.1.0.255 v2 Auto connect (M/M)
- 1 logical_name : octet_string[6] | "0000020100FF" | pub=-- pre=-- mgmt=Get
- 2 mode : enum | 101 | pub=-- pre=-- mgmt=Get, Set
- 3 repetitions : unsigned | 0 | pub=-- pre=-- mgmt=Get, Set
- 4 repetition_delay : long_unsigned | 0 | pub=-- pre=-- mgmt=Get, Set
- 5 calling_window : array[0..*](window_element) |  | pub=-- pre=-- mgmt=Get, Set
- 6 destination_list : array[0..*] |  | pub=-- pre=-- mgmt=Get, (Set)
- 1 connect : integer |  | pub=-- pre=-- mgmt=Action

## IC 40 0-0:25.9.0.255 v1 Push setup - On Connectivity (M/M)
- 1 logical_name : octet_string[6] | "0000190900FF" | pub=-- pre=-- mgmt=Get
- 2 push_object_list : array[0..*](capture_object_definition) |  | pub=-- pre=-- mgmt=Get, Set
- 3 send_destination_and_method : send_destination_and_method_type | {[0..4],*,0} | pub=-- pre=-- mgmt=Get, Set
- 4 communication_window : array[0..*](window_element) |  | pub=-- pre=-- mgmt=Get, Set
- 5 randomisation_start_interval : long_unsigned | 0 | pub=-- pre=-- mgmt=Get, Set     Randomiztion time in seconds, 0 = no randomization at start of the first
- 6 number_of_retries : unsigned |  | pub=-- pre=-- mgmt=Get, Set     Max number of repetitions of unsuccessful push
- 7 repetition_delay : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     Delay in seconds between repetitions
- 8 port_reference : octet_string[0..6] |  | pub=-- pre=-- mgmt=Get, Set
- 9 push_client_SAP : integer |  | pub=-- pre=-- mgmt=Get, Set
- 10 push_protection_parameters : array | {} | pub=-- pre=-- mgmt=Get, Set
- 11 gateway_prefix : octet_string | {} | pub= pre= mgmt=
- 1 push : integer |  | pub=-- pre=Action mgmt=Action

## IC 40 0-1:25.9.0.255 v1 Push setup - Interval_1 (M/M)
- 1 logical_name : octet_string[6] | "0001190900FF" | pub=-- pre=-- mgmt=Get
- 2 push_object_list : array[0..*](capture_object_definition) |  | pub=-- pre=-- mgmt=Get, Set
- 3 send_destination_and_method : send_destination_and_method_type | {[0..4],*,0} | pub=-- pre=-- mgmt=Get, Set
- 4 communication_window : array[0..*](window_element) |  | pub=-- pre=-- mgmt=Get, Set
- 5 randomisation_start_interval : long_unsigned | 0 | pub=-- pre=-- mgmt=Get, Set     Randomiztion time in seconds, 0 = no randomization at start of the first
- 6 number_of_retries : unsigned |  | pub=-- pre=-- mgmt=Get, Set     Max number of repetitions of unsuccessful push
- 7 repetition_delay : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     Delay in seconds between repetitions
- 8 port_reference : octet_string[0..6] |  | pub=-- pre=-- mgmt=Get, Set
- 9 push_client_SAP : integer |  | pub=-- pre=-- mgmt=Get, Set
- 10 push_protection_parameters : array | {} | pub=-- pre=-- mgmt=Get, Set
- 11 gateway_prefix : octet_string | {} | pub= pre= mgmt=
- 1 push : integer |  | pub=-- pre=Action mgmt=Action

## IC 40 0-2:25.9.0.255 v1 Push setup - Interval_2 (M/M)
- 1 logical_name : octet_string[6] | "0002190900FF" | pub=-- pre=-- mgmt=Get
- 2 push_object_list : array[0..*](capture_object_definition) |  | pub=-- pre=-- mgmt=Get, Set
- 3 send_destination_and_method : send_destination_and_method_type | {[0..4],*,0} | pub=-- pre=-- mgmt=Get, Set
- 4 communication_window : array[0..*](window_element) |  | pub=-- pre=-- mgmt=Get, Set
- 5 randomisation_start_interval : long_unsigned | 0 | pub=-- pre=-- mgmt=Get, Set     Randomiztion time in seconds, 0 = no randomization at start of the first
- 6 number_of_retries : unsigned |  | pub=-- pre=-- mgmt=Get, Set     Max number of repetitions of unsuccessful push
- 7 repetition_delay : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     Delay in seconds between repetitions

## IC 40 0-3:25.9.0.255 v1 Push setup - Interval_3 (M/M)
- 1 logical_name : octet_string[6] | "0003190900FF" | pub=-- pre=-- mgmt=Get
- 2 push_object_list : array[0..*](capture_object_definition) |  | pub=-- pre=-- mgmt=Get, Set
- 3 send_destination_and_method : send_destination_and_method_type | {[0..4],*,0} | pub=-- pre=-- mgmt=Get, Set
- 4 communication_window : array[0..*](window_element) |  | pub=-- pre=-- mgmt=Get, Set
- 5 randomisation_start_interval : long_unsigned | 0 | pub=-- pre=-- mgmt=Get, Set     Randomiztion time in seconds, 0 = no randomization at start of the first
- 6 number_of_retries : unsigned |  | pub=-- pre=-- mgmt=Get, Set     Max number of repetitions of unsuccessful push
- 7 repetition_delay : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     Delay in seconds between repetitions
- 8 port_reference : octet_string[0..6] |  | pub=-- pre=-- mgmt=Get, Set
- 9 push_client_SAP : integer |  | pub=-- pre=-- mgmt=Get, Set
- 10 push_protection_parameters : array | {} | pub=-- pre=-- mgmt=Get, Set
- 11 gateway_prefix : octet_string | {} | pub= pre= mgmt=
- 1 push : integer |  | pub=-- pre=Action mgmt=Action

## IC 40 0-4:25.9.0.255 v1 Push setup - On Alarm (M/M)
- 1 logical_name : octet_string[6] | "0004190900FF" | pub=-- pre=-- mgmt=Get
- 2 push_object_list : array[0..*](capture_object_definition) |  | pub=-- pre=-- mgmt=Get, Set
- 3 send_destination_and_method : send_destination_and_method_type | {[0..4],*,0} | pub=-- pre=-- mgmt=Get, Set
- 4 communication_window : array[0..*](window_element) |  | pub=-- pre=-- mgmt=Get, Set
- 5 randomisation_start_interval : long_unsigned | 0 | pub=-- pre=-- mgmt=Get, Set     Randomiztion time in seconds, 0 = no randomization at start of the first
- 6 number_of_retries : unsigned |  | pub=-- pre=-- mgmt=Get, Set     Max number of repetitions of unsuccessful push
- 7 repetition_delay : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     Delay in seconds between repetitions
- 8 port_reference : octet_string[0..6] |  | pub=-- pre=-- mgmt=Get, Set
- 9 push_client_SAP : integer |  | pub=-- pre=-- mgmt=Get, Set
- 10 push_protection_parameters : array | {} | pub=-- pre=-- mgmt=Get, Set
- 11 gateway_prefix : octet_string | {} | pub= pre= mgmt=
- 1 push : integer |  | pub=-- pre=Action mgmt=Action

## IC 40 0-5:25.9.0.255 v1 Push setup - On Power down (O/O)
- 1 logical_name : octet_string[6] | "0005190900FF" | pub=-- pre=-- mgmt=Get
- 2 push_object_list : array[0..*](capture_object_definition) |  | pub=-- pre=-- mgmt=Get, Set
- 3 send_destination_and_method : send_destination_and_method_type | {[0..4],*,0} | pub=-- pre=-- mgmt=Get, Set
- 4 communication_window : array[0..*](window_element) |  | pub=-- pre=-- mgmt=Get, Set
- 5 randomisation_start_interval : long_unsigned | 0 | pub=-- pre=-- mgmt=Get, Set     Randomiztion time in seconds, 0 = no randomization at start of the first
- 6 number_of_retries : unsigned |  | pub=-- pre=-- mgmt=Get, Set     Max number of repetitions of unsuccessful push
- 7 repetition_delay : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     Delay in seconds between repetitions
- 8 port_reference : octet_string[0..6] |  | pub=-- pre=-- mgmt=Get, Set
- 9 push_client_SAP : integer |  | pub=-- pre=-- mgmt=Get, Set
- 10 push_protection_parameters : array | {} | pub=-- pre=-- mgmt=Get, Set
- 11 gateway_prefix : octet_string | {} | pub= pre= mgmt=
- 1 push : integer |  | pub=-- pre=Action mgmt=Action

## IC 40 0-6:25.9.0.255 v1 Push setup - Consumer Information (M-C/M-C)
- 1 logical_name : octet_string[6] | "0006190900FF" | pub=-- pre=-- mgmt=Get
- 2 push_object_list : array[0..*](object_definition) |  | pub=-- pre=-- mgmt=Get, Set
- 3 send_destination_and_method : send_destination_and_method_type | {5,"0001160000FF",0} | pub=-- pre=-- mgmt=Get, Set
- 4 communication_window : array[0..*](window_element) |  | pub=-- pre=-- mgmt=Get, Set
- 5 randomisation_start_interval : long_unsigned | 0 | pub=-- pre=-- mgmt=Get, Set     Randomiztion time in seconds, 0 = no randomization at start of the first
- 6 number_of_retries : unsigned |  | pub=-- pre=-- mgmt=Get, Set     Max number of repetitions of unsuccessful push
- 7 repetition_delay : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     Delay in seconds between repetitions
- 8 port_reference : octet_string[0..6] |  | pub=-- pre=-- mgmt=Get, Set
- 9 push_client_SAP : integer |  | pub=-- pre=-- mgmt=Get, Set
- 10 push_protection_parameters : array | {} | pub=-- pre=-- mgmt=Get, Set
- 11 gateway_prefix : octet_string | {} | pub= pre= mgmt=
- 1 push : integer |  | pub=-- pre=Action mgmt=Action

## IC 40 0-7:25.9.0.255 v1 Push setup - On Installation (M/M)
- 1 logical_name : octet_string[6] | "0007190900FF" | pub=-- pre=-- mgmt=Get
- 2 push_object_list : array[0..*](capture_object_definition) |  | pub=-- pre=-- mgmt=Get, Set
- 3 send_destination_and_method : send_destination_and_method_type | {[0..4],*,0} | pub=-- pre=-- mgmt=Get, Set
- 4 communication_window : array[0..*](window_element) |  | pub=-- pre=-- mgmt=Get, Set
- 5 randomisation_start_interval : long_unsigned | 0 | pub=-- pre=-- mgmt=Get, Set     Randomiztion time in seconds, 0 = no randomization at start of the first
- 6 number_of_retries : unsigned |  | pub=-- pre=-- mgmt=Get, Set     Max number of repetitions of unsuccessful push
- 7 repetition_delay : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set     Delay in seconds between repetitions
- 8 port_reference : octet_string[0..6] |  | pub=-- pre=-- mgmt=Get, Set
- 9 push_client_SAP : integer |  | pub=-- pre=-- mgmt=Get, Set
- 10 push_protection_parameters : array | {} | pub=-- pre=-- mgmt=Get, Set
- 11 gateway_prefix : octet_string | {} | pub= pre= mgmt=
- 1 push : integer |  | pub=-- pre=Action mgmt=Action

## IC 41 0-0:25.0.0.255 v0 TCP-UDP setup (M/M)
- 1 logical_name : octet_string[6] | "0000190000FF" | pub=-- pre=-- mgmt=Get
- 2 TCP-UDP_port : long_unsigned | choice(4059, 61616) | pub=-- pre=-- mgmt=Get, Set
- 3 IP_reference : octet_string[6] | Choice(0-0:25.1.0.255,0-0:25.7.0.255) | pub=-- pre=-- mgmt=Get, (Set)   optional set to allow switching from IPv4 to IPv6
- 4 MSS : long_unsigned | 1280 | pub=-- pre=-- mgmt=Get, Set
- 5 nb_of_sim_conn : unsigned | 1 | pub=-- pre=-- mgmt=Get, Set
- 6 inactivity_time_out : long_unsigned | 180 | pub=-- pre=-- mgmt=Get, Set

## IC 42 0-0:25.1.0.255 v0 IPv4 setup (M-I4/M-I4)
- 1 logical_name : octet_string[6] | "0000190100FF" | pub=-- pre=-- mgmt=Get
- 2 DL_reference : octet_string[6] | Choice(0-0:25.3.0.255, 0-0:25.2.0.255) | pub=-- pre=-- mgmt=Get, Set
- 3 IP_address : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 4 multicast_IP_address : array[0..*] |  | pub=-- pre=-- mgmt=Get, Set
- 5 IP_options : array[0..*] |  | pub=-- pre=-- mgmt=Get, Set
- 6 subnet_mask : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 7 gateway_IP_address : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 8 use_DHCP_flag : boolean |  | pub=-- pre=-- mgmt=Get, Set
- 9 primary_DNS_address : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 10 secondary_DNS_address : double_long_unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 1 add_mc_IP_address : double_long_unsigned |  | pub=-- pre=-- mgmt=--
- 2 delete_mc_IP_address : double_long_unsigned |  | pub=-- pre=-- mgmt=--
- 3 get_nbof_mc_IP_addresses : unsigned |  | pub=-- pre=-- mgmt=--

## IC 43 0-0:25.2.0.255 v0 MAC address setup M-E|M-G3 M-E|M-G3 (/)
- 1 logical_name : octet_string[6] | "0000190200FF" | pub=-- pre=-- mgmt=Get
- 2 MAC_address : octet_string |  | pub=-- pre=-- mgmt=Get

## IC 44 0-0:25.3.0.255 v0 PPP setup (M-G/M-G)
- 1 logical_name : octet_string[6] | "0000190300FF" | pub=-- pre=-- mgmt=Get
- 2 PHY_refernce : octet_string[6] | 0-0:25.4.0.255 | pub=-- pre=-- mgmt=Get, Set
- 3 LCP_options : array[1..8](LCP_options_element) | { {3, 4, 0xC023},... } | pub=-- pre=-- mgmt=Get, Set     { LCP-option-type := Auth-Prot, LCP-Option-Length := 2, LCP-option-data :=
- 4 IPCP_options : array[1..5](IPCP_options_element) | { {2, 4, 0x0000},... } | pub=-- pre=-- mgmt=Get, Set     { IPCP-option-type := IP-comp-prot, IPCP-option-Length := 2, IPCP-option-data
- 5 PPP_authentication : PPP_authentication_type |  | pub=-- pre=-- mgmt=Get, Set     {

## IC 45 0-0:25.4.0.255 v0 GPRS modem setup (M-G/M-G)
- 1 logical_name : octet_string[6] | "0000190400FF" | pub=-- pre=-- mgmt=Get
- 2 APN : octet_string[0..64] |  | pub=-- pre=-- mgmt=Get, Set     An APN with a size of 64 bytes at least is supported, i.e. [0.64] is mandatoty
- 3 PIN_code : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 4 quality_of_service : quality_of_service_type |  | pub=-- pre=-- mgmt=Get, Set

## IC 47 0-0:25.6.0.255 v0 GSM Diagonstic (M-G/M-G)
- 1 logical_name : octet_string[6] | "0000190600FF" | pub=-- pre=-- mgmt=Get
- 2 operator : visible_string |  | pub=-- pre=-- mgmt=Get
- 3 status : enum |  | pub=-- pre=-- mgmt=Get
- 4 cs_attachment : enum |  | pub=-- pre=-- mgmt=Get
- 5 ps_status : enum |  | pub=-- pre=-- mgmt=Get
- 6 cell_info : struct(double_long_unsigned,long_unsigned,unsigned,u |  | pub=-- pre=-- mgmt=Get
- 7 adjacent_cells : array |  | pub=-- pre=-- mgmt=Get

## IC 48 0-0:25.7.0.255 v0 IPv6 setup (M-I6/M-I6)
- 1 logical_name : octet_string[6] | "0000190700FF" | pub=-- pre=-- mgmt=Get
- 2 DL_reference : octet_string[6] | Choice(0-0:25.3.0.255, 0-0:25.2.0.255) | pub=-- pre=-- mgmt=Get, Set
- 3 address_config_mode : enum | 0 | pub=-- pre=-- mgmt=Get, Set
- 4 unicast_IPv6_addresses : array[0..*](IPv6_address) |  | pub=-- pre=-- mgmt=Get, Set
- 5 multicast_IPv6_addresses : array[0..*](IPv6_address) |  | pub=-- pre=-- mgmt=Get, Set
- 6 gateway_IPv6_address : array[0..*](IPv6_address) |  | pub=-- pre=-- mgmt=Get, Set
- 7 primary_DNS_address : IPv6_address |  | pub=-- pre=-- mgmt=Get, Set
- 8 secondary_DNS_address : IPv6_address |  | pub=-- pre=-- mgmt=Get, Set
- 9 traffic_class : unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 10 neighbor_discovery_setup : array[0..*](neighbour_discovery_setup_element) |  | pub=-- pre=-- mgmt=Get, Set
- 1 add_IPv6_address : IPv6_address_entry |  | pub=-- pre=-- mgmt=Action
- 2 remove_IPv6_address : IPv6_address_entry |  | pub=-- pre=-- mgmt=Action

## IC 64 0-0:43.0.0.255 v1 Security setup (M/M)
- 1 logical_name : octet_string[6] | "00002B0000FF" | pub=-- pre=-- mgmt=Get
- 2 security_policy : enum |  | pub=-- pre=-- mgmt=Get,Set
- 3 security_suite : enum | 0 | pub=-- pre=-- mgmt=Get,Set         0 = AES-GCM-128/AES-128
- 4 client_system_title : octet_string[8] |  | pub=-- pre=-- mgmt=Get
- 5 server_system_title : octet_string[8] |  | pub=-- pre=-- mgmt=Get
- 6 certificates : octet_string[8] |  | pub=-- pre=-- mgmt=Get
- 1 security_activate : enum |  | pub=-- pre=-- mgmt=Action
- 2 global_key_transfer : key_data |  | pub=-- pre=-- mgmt=Action
- 3 key_agreement : key_data |  | pub=-- pre=-- mgmt=Action
- 4 generate_key_pair : key_data |  | pub=-- pre=-- mgmt=Action
- 5 generate_certificate_request : key_data |  | pub=-- pre=-- mgmt=Action
- 6 import_certificate : key_data |  | pub=-- pre=-- mgmt=Action
- 7 export_certificate : key_data |  | pub=-- pre=-- mgmt=Action
- 8 remove_certificate : key_data |  | pub=-- pre=-- mgmt=Action

## IC 64 0-0:43.0.1.255 v0 Security setup - Consumer Information (M-C/M-C)
- 1 logical_name : octet_string[6] | "00002B0001FF" | pub=-- pre=-- mgmt=Get
- 2 security_policy : enum | 3 | pub=-- pre=-- mgmt=Get,Set
- 3 security_suite : enum | 0 | pub=-- pre=-- mgmt=Get,Set      0 = AES-GCM-128/AES-128
- 4 client_system_title : octet_string[8] |  | pub=-- pre=-- mgmt=Get
- 5 server_system_title : octet_string[8] |  | pub=-- pre=-- mgmt=Get
- 1 security_activate : enum |  | pub=-- pre=-- mgmt=Action
- 2 global_key_transfer : key_data |  | pub=-- pre=-- mgmt=Action

## IC 70 0-0:96.3.10.255 v0 Disconnect control (M-D/M-D)
- 1 logical_name : octet_string[6] | "000060030AFF" | pub=-- pre=-- mgmt=Get
- 2 output_state : boolean |  | pub=-- pre=-- mgmt=Get
- 3 control_state : enum |  | pub=-- pre=-- mgmt=Get
- 4 control_mode : enum |  | pub=-- pre=-- mgmt=Get, Set     if only one conrol mode is available set is not allowed.
- 1 remote_disconnect : integer |  | pub=-- pre=-- mgmt=Action
- 2 remote_connect : integer |  | pub=-- pre=-- mgmt=Action

## IC 70 0-1:24.4.0.255 v0 M-Bus Master Disconnect control object 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180400FF" | pub=-- pre=-- mgmt=Get
- 2 output_state : boolean |  | pub=-- pre=-- mgmt=Get
- 3 control_state : enum |  | pub=-- pre=-- mgmt=Get
- 4 control_mode : enum |  | pub=-- pre=Set mgmt=Get, Set
- 1 remote_disconnect : integer |  | pub=-- pre=-- mgmt=Action
- 2 remote_connect : integer |  | pub=-- pre=-- mgmt=Action

## IC 70 0-1:96.3.10.255 v0 Load Mgmt - Relay control 1 (M-L/M-L)
- 1 logical_name : octet_string[6] | "000160030AFF" | pub=-- pre=-- mgmt=Get
- 2 output_state : boolean |  | pub=-- pre=-- mgmt=Get
- 3 control_state : enum |  | pub=-- pre=-- mgmt=Get
- 4 control_mode : enum | 6 | pub=-- pre=-- mgmt=Get, (Set)   If only one control mode is supported then control mode shall be 6. If more
- 1 remote_disconnect : integer |  | pub=-- pre=-- mgmt=Action
- 2 remote_connect : integer |  | pub=-- pre=-- mgmt=Action

## IC 70 0-2:24.4.0.255 v0 M-Bus Master Disconnect control object 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180400FF" | pub=-- pre=-- mgmt=Get
- 2 output_state : boolean |  | pub=-- pre=-- mgmt=Get
- 3 control_state : enum |  | pub=-- pre=-- mgmt=Get
- 4 control_mode : enum |  | pub=-- pre=Set mgmt=Get, Set
- 1 remote_disconnect : integer |  | pub=-- pre=-- mgmt=Action
- 2 remote_connect : integer |  | pub=-- pre=-- mgmt=Action

## IC 70 0-2:96.3.10.255 v0 Load Mgmt - Relay control 2 (O/O)
- 1 logical_name : octet_string[6] | "000260030AFF" | pub=-- pre=-- mgmt=Get
- 2 output_state : boolean |  | pub=-- pre=-- mgmt=Get
- 3 control_state : enum |  | pub=-- pre=-- mgmt=Get
- 4 control_mode : enum | 6 | pub=-- pre=-- mgmt=Get, (Set)   If only one control mode is supported then control mode shall be 6. If more
- 1 remote_disconnect : integer |  | pub=-- pre=-- mgmt=Action
- 2 remote_connect : integer |  | pub=-- pre=-- mgmt=Action

## IC 70 0-3:24.4.0.255 v0 M-Bus Master Disconnect control object 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180400FF" | pub=-- pre=-- mgmt=Get
- 2 output_state : boolean |  | pub=-- pre=-- mgmt=Get
- 3 control_state : enum |  | pub=-- pre=-- mgmt=Get
- 4 control_mode : enum |  | pub=-- pre=Set mgmt=Get, Set
- 1 remote_disconnect : integer |  | pub=-- pre=-- mgmt=Action
- 2 remote_connect : integer |  | pub=-- pre=-- mgmt=Action

## IC 70 0-4:24.4.0.255 v0 M-Bus Master Disconnect control object 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180400FF" | pub=-- pre=-- mgmt=Get
- 2 output_state : boolean |  | pub=-- pre=-- mgmt=Get
- 3 control_state : enum |  | pub=-- pre=-- mgmt=Get
- 4 control_mode : enum |  | pub=-- pre=Set mgmt=Get, Set
- 1 remote_disconnect : integer |  | pub=-- pre=-- mgmt=Action
- 2 remote_connect : integer |  | pub=-- pre=-- mgmt=Action

## IC 71 0-0:17.0.0.255 v0 Limiter (M-D/M-D)
- 1 logical_name : octet_string[6] | "0000110000FF" | pub=-- pre=-- mgmt=Get
- 2 monitored_value : value_definition | choice( | pub=-- pre=-- mgmt=Get, Set     instantaneous current or sliding demand
- 3 threshold_active : threshold |  | pub=-- pre=-- mgmt=Get
- 4 threshold_normal : threshold |  | pub=-- pre=-- mgmt=Get, Set
- 5 treshold_emergency : threshold |  | pub=-- pre=-- mgmt=Get, Set
- 6 min_over_threshold_duration : double_long_unsigned | 180 | pub=-- pre=-- mgmt=Get, Set
- 7 min_under_threshold_duration : double_long_unsigned | 180 | pub=-- pre=-- mgmt=Get, Set
- 8 emergency_profile : emergency_profile_type |  | pub=-- pre=-- mgmt=Get, Set
- 9 emergency_profile_group_id_list : array |  | pub=-- pre=-- mgmt=Get, Set
- 10 emergency_profile_active : boolean |  | pub=-- pre=-- mgmt=Get
- 11 actions : action_set | choice( | pub=-- pre=-- mgmt=Get, (Set)

## IC 72 0-1:24.1.0.255 v1 M-Bus client channel 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0001180100FF" | pub=-- pre=-- mgmt=Get
- 2 mbus_port_reference : octet_string[6] | choice(0-0:24.6.0.255, 0-1:24.6.0.255) | pub=-- pre=-- mgmt=Get, Set
- 3 capture_definition : array |  | pub=-- pre=-- mgmt=Get, Set
- 4 capture_period : double_long_unsigned |  | pub=-- pre=Set mgmt=Get, Set
- 5 primary_address : unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 6 identification_number : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 7 manufacturer_id : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 version : unsigned |  | pub=-- pre=-- mgmt=Get
- 9 device_type : unsigned |  | pub=-- pre=-- mgmt=Get
- 10 access_number : unsigned |  | pub=-- pre=-- mgmt=Get
- 11 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 12 alarm : unsigned |  | pub=-- pre=-- mgmt=Get
- 13 configuration : long-unsigned |  | pub=-- pre=-- mgmt=Get
- 14 encryption_key_status : enum |  | pub=-- pre=-- mgmt=Get
- 1 slave_install : unsigned |  | pub=-- pre=-- mgmt=Action
- 2 slave_deinstall : unsigned |  | pub=-- pre=-- mgmt=Action
- 3 capture : integer |  | pub=-- pre=-- mgmt=(Action)
- 4 reset_alarm : integer |  | pub=-- pre=-- mgmt=(Action)
- 5 synchronize_clock : integer |  | pub=-- pre=-- mgmt=(Action)
- 6 data_send : array |  | pub=-- pre=-- mgmt=(Action)
- 7 set_encryption_key : octet_string |  | pub=-- pre=-- mgmt=Action
- 8 transfer_key : octet_string |  | pub=-- pre=-- mgmt=Action

## IC 72 0-2:24.1.0.255 v1 M-Bus client channel 2 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0002180100FF" | pub=-- pre=-- mgmt=Get
- 2 mbus_port_reference : octet_string[6] | choice(0-0:24.6.0.255, 0-1:24.6.0.255) | pub=-- pre=-- mgmt=Get, Set
- 3 capture_definition : array |  | pub=-- pre=-- mgmt=Get, Set
- 4 capture_period : double_long_unsigned |  | pub=-- pre=Set mgmt=Get, Set
- 5 primary_address : unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 6 identification_number : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 7 manufacturer_id : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 version : unsigned |  | pub=-- pre=-- mgmt=Get
- 9 device_type : unsigned |  | pub=-- pre=-- mgmt=Get
- 10 access_number : unsigned |  | pub=-- pre=-- mgmt=Get
- 11 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 12 alarm : unsigned |  | pub=-- pre=-- mgmt=Get
- 13 configuration : long-unsigned |  | pub=-- pre=-- mgmt=Get
- 14 encryption_key_status : enum |  | pub=-- pre=-- mgmt=Get
- 1 slave_install : unsigned |  | pub=-- pre=-- mgmt=Action
- 2 slave_deinstall : unsigned |  | pub=-- pre=-- mgmt=Action
- 3 capture : integer |  | pub=-- pre=-- mgmt=(Action)
- 4 reset_alarm : integer |  | pub=-- pre=-- mgmt=(Action)
- 5 synchronize_clock : integer |  | pub=-- pre=-- mgmt=(Action)
- 6 data_send : array |  | pub=-- pre=-- mgmt=(Action)
- 7 set_encryption_key : octet_string |  | pub=-- pre=-- mgmt=Action
- 8 transfer_key : octet_string |  | pub=-- pre=-- mgmt=Action

## IC 72 0-3:24.1.0.255 v0 M-Bus client channel 3 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0003180100FF" | pub=-- pre=-- mgmt=Get
- 2 mbus_port_reference : octet_string[6] | choice(0-0:24.6.0.255, 0-1:24.6.0.255) | pub=-- pre=-- mgmt=Get, Set
- 3 capture_definition : array |  | pub=-- pre=-- mgmt=Get, Set
- 4 capture_period : double_long_unsigned |  | pub=-- pre=Set mgmt=Get, Set
- 5 primary_address : unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 6 identification_number : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 7 manufacturer_id : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 version : unsigned |  | pub=-- pre=-- mgmt=Get
- 9 device_type : unsigned |  | pub=-- pre=-- mgmt=Get
- 10 access_number : unsigned |  | pub=-- pre=-- mgmt=Get

## IC 72 0-4:24.1.0.255 v0 M-Bus client channel 4 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0004180100FF" | pub=-- pre=-- mgmt=Get
- 2 mbus_port_reference : octet_string[6] | choice(0-0:24.6.0.255, 0-1:24.6.0.255) | pub=-- pre=-- mgmt=Get, Set
- 3 capture_definition : array |  | pub=-- pre=-- mgmt=Get, Set
- 4 capture_period : double_long_unsigned |  | pub=-- pre=Set mgmt=Get, Set
- 5 primary_address : unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 6 identification_number : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 7 manufacturer_id : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 version : unsigned |  | pub=-- pre=-- mgmt=Get
- 9 device_type : unsigned |  | pub=-- pre=-- mgmt=Get
- 10 access_number : unsigned |  | pub=-- pre=-- mgmt=Get
- 11 status : unsigned |  | pub=-- pre=-- mgmt=Get
- 12 alarm : unsigned |  | pub=-- pre=-- mgmt=Get
- 13 configuration : long-unsigned |  | pub=-- pre=-- mgmt=Get
- 14 encryption_key_status : enum |  | pub=-- pre=-- mgmt=Get
- 1 slave_install : unsigned |  | pub=-- pre=-- mgmt=Action
- 2 slave_deinstall : unsigned |  | pub=-- pre=-- mgmt=Action
- 3 capture : integer |  | pub=-- pre=-- mgmt=(Action)
- 4 reset_alarm : integer |  | pub=-- pre=-- mgmt=(Action)
- 5 synchronize_clock : integer |  | pub=-- pre=-- mgmt=(Action)
- 6 data_send : array |  | pub=-- pre=-- mgmt=(Action)
- 7 set_encryption_key : octet_string |  | pub=-- pre=-- mgmt=Action
- 8 transfer_key : octet_string |  | pub=-- pre=-- mgmt=Action

## IC 74 0-0:24.6.0.255 v0 M-Bus master port setup 1 (M-M/M-M)
- 1 logical_name : octet_string[6] | "0000180600FF" | pub=-- pre=-- mgmt=Get
- 2 comm_speed : enum | 3 | pub=-- pre=-- mgmt=Get          3== 2400 bps fix

## IC 74 0-1:24.6.0.255 v0 M-Bus master port setup 2 (O/O)
- 1 logical_name : octet_string[6] | "0001180600FF" | pub=-- pre=-- mgmt=Get
- 2 comm_speed : enum |  | pub=-- pre=-- mgmt=Get          (0) 300 bps, (1) 600 bps, (2) 1200 bps, (3) 2400 bps, (4) 4800 bps, (5) 9600 bps,

## IC 90 0-0:29.0.0.255 v1 G3-PLC MAC layer counters (M-G3/M-G3)
- 1 logical_name : octet_string[6] | "00001D0000FF" | pub=-- pre=-- mgmt=Get
- 2 mac_Tx_data_packet_count : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 mac_Rx_data_packet_count : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 mac_Tx_cmd_packet_count : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 5 mac_Rx_cmd_packet_count : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 6 mac_CSMA_fail_count : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 7 mac_CSMA_no_ACK_count : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 8 mac_bad_CRC_count : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 9 mac_Tx_data_broadcast_count : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 10 mac_Rx_data_broadcast_count : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 1 reset : integer |  | pub=-- pre=-- mgmt=Action

## IC 91 0-0:29.1.0.255 v1 G3-PLC MAC setup (M-G3/M-G3)
- 1 logical_name : octet_string[6] | "00001D0100FF" | pub=-- pre=-- mgmt=Get
- 2 mac_short_address : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 3 mac_RC_coord : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 4 mac_PAN_id : long_unsigned |  | pub=-- pre=-- mgmt=Get
- 5 mac_key_table : array |  | pub=-- pre=-- mgmt=Set
- 6 mac_frame_counter : double_long_unsigned |  | pub=-- pre=-- mgmt=Get
- 7 mac_tone_mask : bit_string | "\000000000000000000000000000000000000111111111111111 | pub=-- pre=-- mgmt=Get, Set
- 8 mac_TMR_TTL : unsigned | 2 | pub=-- pre=Set mgmt=Get, Set
- 9 mac_max_frame_retries : unsigned | 5 | pub=-- pre=Set mgmt=Get, Set
- 10 mac_neighbour_table_entry_TTL : unsigned | 255 | pub=-- pre=Set mgmt=Get, Set
- 11 mac_neighbour_table : array |  | pub=-- pre=-- mgmt=Get
- 12 mac_high_priority_window_size : unsigned | 7 | pub=-- pre=Set mgmt=Get, Set
- 13 mac_CSMA_fairness_limit : unsigned | 25 | pub=-- pre=Set mgmt=Get, Set
- 14 mac_beacon_randomization_window_length : unsigned | 12 | pub=-- pre=Set mgmt=Get, Set
- 15 mac_A : unsigned | 8 | pub=-- pre=Set mgmt=Get, Set
- 16 mac_K : unsigned | 5 | pub=-- pre=Set mgmt=Get, Set
- 17 mac_min_CW_attempts : unsigned | 10 | pub=-- pre=Set mgmt=Get, Set
- 18 mac_cenelec_legacy_mode : unsigned | 1 | pub=-- pre=-- mgmt=Get
- 19 mac_FCC_legacy_mode : unsigned | 1 | pub=-- pre=-- mgmt=Get
- 20 mac_max_BE : unsigned | 8 | pub=-- pre=Set mgmt=Get, Set
- 21 mac_max_CSMA_backoffs : unsigned | 50 | pub=-- pre=Set mgmt=Get, Set
- 22 mac_min_BE : unsigned | 3 | pub=-- pre=Set mgmt=Get, Set
- 1 mac_get_neighbour_table_entry : long_unsigned |  | pub=-- pre=-- mgmt=Action

## IC 92 0-0:29.2.0.255 v1 G3-PLC MAC 6LoWPAN adaptation layer setup (M-G3/M-G3)
- 1 logical_name : octet_string[6] | "00001D0200FF" | pub=-- pre=-- mgmt=Get
- 2 adp_max_hops : unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 3 adp_weak_LQI_value : unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 4 adp_security_level : unsigned | 5 | pub=-- pre=-- mgmt=Get, Set     keys must be defined: Shall we define defaults or add it to CTI file ?
- 5 adp_prefix_table : array |  | pub=-- pre=-- mgmt=Get
- 6 adp_routing_configuration : array |  | pub=-- pre=-- mgmt=Get, Set
- 7 adp_broadcast_log_table_entry_TTL : long_unsigned | 2 | pub=-- pre=-- mgmt=Get, Set
- 8 adp_routing_table : array |  | pub=-- pre=-- mgmt=Get
- 9 adp_context_information_table : array |  | pub=-- pre=-- mgmt=Get
- 10 adp_blacklist_table : array |  | pub=-- pre=-- mgmt=Get
- 11 adp_broadcast_log_table : array |  | pub=-- pre=-- mgmt=Get
- 12 adp_group_table : array |  | pub=-- pre=-- mgmt=Get
- 13 adp_max_join_wait_time : long_unsigned | 20 | pub=-- pre=-- mgmt=Get, Set
- 14 adp_path_discovery_time : unsigned | 40 | pub=-- pre=-- mgmt=Get, Set
- 15 adp_active_key_index : unsigned |  | pub=-- pre=-- mgmt=Get
- 16 adp_metric_type : unsigned | 0x0F | pub=-- pre=-- mgmt=Get, Set
- 17 adp_coord_short_address : long_unsigned | 0x0000 | pub=-- pre=-- mgmt=Get, Set
- 18 adp_disable_default_routing : boolean | 0 | pub=-- pre=-- mgmt=Get, Set
- 19 adp_device_type : enum | 0 | pub=-- pre=-- mgmt=Get, Set

## IC 100 0-0:25.10.0.255 v0 NTP setup (O/O)
- 1 logical_name : octet_string[6] | "0000190A00FF" | pub=-- pre=-- mgmt=Get
- 2 activated : boolean | 0 | pub=-- pre=Set mgmt=Get, Set
- 3 server_address : octet_string[0..*] |  | pub=-- pre=-- mgmt=Get, Set
- 4 server_port : long_unsigned |  | pub=-- pre=-- mgmt=Get, Set
- 5 authentication_method : enum | 1 | pub=-- pre=-- mgmt=Get, Set     Only "no secret" or "shared secrets" supported.
- 6 authentication_keys : array |  | pub=-- pre=-- mgmt=Set
- 7 client_key : octet_string[0..*] |  | pub=-- pre=-- mgmt=Set
- 1 synchronize_time : integer |  | pub=-- pre=Action mgmt=Action
- 2 add_authentication_key :  |  | pub=-- pre=-- mgmt=--
- 3 delete _authentication_key :  |  | pub=-- pre=-- mgmt=--

## IC 122 0-0:44.1.0.255 v0 IDIS function control (M/M)
- 1 logical_name : octet_string[6] | "00002C0100FF" | pub=-- pre=-- mgmt=Get
- 2 activation_status : array |  | pub=-- pre=-- mgmt=Get
- 3 function_list : array[3](functional_block) | { | pub=-- pre=-- mgmt=Get
- 1 set_function_status :  | array | pub=-- pre=-- mgmt=Action

## IC 122 0-1:44.1.0.255 v0 M-Bus function control (M-M/M-M)
- 1 logical_name : octet_string[6] | "00012C0100FF" | pub=-- pre=-- mgmt=Get
- 2 activation_status : array |  | pub=-- pre=-- mgmt=Get
- 3 function_list : array[4](functional_block) | { | pub=-- pre=-- mgmt=Get
- 1 set_function_status :  | array | pub=-- pre=-- mgmt=Action
