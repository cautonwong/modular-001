# IDIS 成员矩阵与 Blue Book 类定义对照

按接口类版本逐项对照。Blue Book 标为可选的 method 可以被 IDIS 省略。

## IC 1 v0
- 同编号不同名字：[(2, 'value', 'status')]

## IC 6 v0
- Blue Book 有、矩阵没有的方法：[(1, 'add_register', 'optional'), (2, 'add_mask', 'optional'), (3, 'delete_mask', 'optional')]

## IC 7 v1
- Blue Book 有、矩阵没有的方法：[(3, 'reserved from previous', 'optional'), (4, 'reserved from previous', 'optional')]

## IC 8 v0
- Blue Book 有、矩阵没有的方法：[(1, 'adjust_to_quarter', 'optional'), (2, 'adjust_to_measuring_period', 'optional'), (3, 'adjust_to_minute', 'optional'), (4, 'adjust_to_preset_time', 'optional'), (5, 'preset_adjusting_time', 'optional'), (6, 'shift_time', 'optional')]
- 同编号不同名字：[(5, 'daylight_savings_begin', 'daylights_savings_begin'), (6, 'daylight_savings_end', 'daylights_savings_end'), (7, 'daylight_savings_deviation', 'daylights_savings_deviation'), (8, 'daylight_savings_enabled', 'daylights_savings_enabled')]

## IC 11 v0
- Blue Book 有、矩阵没有的方法：[(1, 'insert', 'optional'), (2, 'delete', 'optional')]

## IC 15 v3

Blue Book 没有这个版本的类定义，跳过。

## IC 17 v0

Blue Book 没有这个版本的类定义，跳过。

## IC 18 v0
- 同编号不同名字：[(3, 'image_transferred_blocks_status', 'image_transferred_block_status'), (4, 'image_first_not_transferred_block_', 'image_first not_transferred_block_number'), (6, 'image_transfer_status', 'image_transfer status')]

## IC 19 v0
- 同编号不同名字：[(9, 'pass_w5', 'pass_p3')]

## IC 19 v1
- 同编号不同名字：[(9, 'pass_w5', 'pass_p3')]

## IC 20 v0
- 同编号不同名字：[(9, 'day_profile_table_passiv e', 'day_profile_table_passive')]

## IC 23 v1
- 同编号不同名字：[(5, 'max_info_field_length_transmit', 'max_info_field_lenght_transmit'), (6, 'max_info_field_length_receive', 'max_info_field_lenght_receive')]

## IC 40 v1
- 矩阵有、Blue Book 没有的属性：[(11, 'gateway_prefix')]

## IC 41 v0
- 矩阵有、Blue Book 没有的属性：[(2, 'TCP-UDP_port')]

## IC 44 v0
- 同编号不同名字：[(2, 'PHY_reference', 'PHY_refernce')]

## IC 48 v0
- 同编号不同名字：[(6, 'gateway_IPv6_addresses', 'gateway_IPv6_address')]

## IC 64 v1
- 同编号不同名字：[(2, 'key_transfer', 'global_key_transfer')]

## IC 70 v0
- 同编号不同名字：[(2, 'remote_reconnect', 'remote_connect')]

## IC 71 v0
- 同编号不同名字：[(5, 'threshold_emergency', 'treshold_emergency')]

## IC 72 v0
- 矩阵有、Blue Book 没有的属性：[(13, 'configuration'), (14, 'encryption_key_status')]

## IC 91 v1
- 同编号不同名字：[(14, 'mac_beacon_randomization_', 'mac_beacon_randomization_window_length'), (1, 'mac_get_neighbour_table_ent ry', 'mac_get_neighbour_table_entry')]

## IC 92 v1
- 矩阵有、Blue Book 没有的属性：[(7, 'adp_broadcast_log_table_entry_TTL'), (9, 'adp_context_information_table')]

## IC 100 v0
- 同编号不同名字：[(1, 'synchronize', 'synchronize_time'), (3, 'delete_authentication_key', 'delete _authentication_key')]

## IC 122 v0
- Blue Book 有、矩阵没有的方法：[(2, 'add_function', 'optional'), (3, 'remove_function', 'optional')]
