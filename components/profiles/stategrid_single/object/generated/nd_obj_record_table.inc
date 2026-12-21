/* Native C11 State Grid record catalog table. */

enum {
    ND_OBJ_ACC_NONE = 0,
    ND_OBJ_ACC_COVER_OPEN_S,
    ND_OBJ_ACC_EMU_ERR_S,
    ND_OBJ_ACC_OVER_CURRENT_AS,
    ND_OBJ_ACC_POWER_ABNORMAL_S,
    ND_OBJ_ACC_POWER_OFF_S,
    ND_OBJ_ACC_SWITCH_ERR_S,
    ND_OBJ_ACC_ZERO_LINE_ERR_S,
};

static const nd_obj_record_t nd_obj_records[] = {
    /* 0x2015 */ {
        .oi = 0x2015, .kind = ND_OBJ_RECORD_REPORT_MODE,
        .save_device = 0, .save_block = 0, .scheme = 0,
        .save_id = 0, .capture_id = 0, .seq_id = 0,
        .period_id = 0, .depth_id = 0, .report_flag_id = 0,
        .report_mode_id = Follow2015_RptMode,
        .capture_len = 0, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3005 */ {
        .oi = 0x3005, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = OverCurrentAS, .capture_id = OverCurrentAS_oad, .seq_id = OverCurrentAS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = OverCurrentAS_RptFlag,
        .report_mode_id = OverCurrentAS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t1, .acc_time = ND_OBJ_ACC_OVER_CURRENT_AS,
    },
    /* 0x3011 */ {
        .oi = 0x3011, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = PowerOffS, .capture_id = PowerOffS_oad, .seq_id = PowerOffS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = PowerOffS_RptFlag,
        .report_mode_id = PowerOffS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_POWER_OFF_S,
    },
    /* 0x3012 */ {
        .oi = 0x3012, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = MeterWrS, .capture_id = MeterWrS_oad, .seq_id = MeterWrS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = MeterWrS_RptFlag,
        .report_mode_id = MeterWrS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t4, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3013 */ {
        .oi = 0x3013, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = MeterClrS, .capture_id = MeterClrS_oad, .seq_id = MeterClrS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = MeterClrS_RptFlag,
        .report_mode_id = MeterClrS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3015 */ {
        .oi = 0x3015, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = EventClrS, .capture_id = EventClrS_oad, .seq_id = EventClrS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = EventClrS_RptFlag,
        .report_mode_id = EventClrS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t3, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3016 */ {
        .oi = 0x3016, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = EventClrS+1, .capture_id = EventClrS_oad+1, .seq_id = EventClrS_seq+1,
        .period_id = 0, .depth_id = 0, .report_flag_id = EventClrS_RptFlag+1,
        .report_mode_id = EventClrS_RptMode+1,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3017 */ {
        .oi = 0x3017, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = DayTabWrS, .capture_id = DayTabWrS_oad, .seq_id = DayTabWrS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = DayTabWrS_RptFlag,
        .report_mode_id = DayTabWrS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t5, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3018 */ {
        .oi = 0x3018, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = EventClrS+3, .capture_id = EventClrS_oad+3, .seq_id = EventClrS_seq+3,
        .period_id = 0, .depth_id = 0, .report_flag_id = EventClrS_RptFlag+3,
        .report_mode_id = EventClrS_RptMode+3,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3019 */ {
        .oi = 0x3019, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = EventClrS+4, .capture_id = EventClrS_oad+4, .seq_id = EventClrS_seq+4,
        .period_id = 0, .depth_id = 0, .report_flag_id = EventClrS_RptFlag+4,
        .report_mode_id = EventClrS_RptMode+4,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x301A */ {
        .oi = 0x301A, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = EventClrS+5, .capture_id = EventClrS_oad+5, .seq_id = EventClrS_seq+5,
        .period_id = 0, .depth_id = 0, .report_flag_id = EventClrS_RptFlag+5,
        .report_mode_id = EventClrS_RptMode+5,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x301B */ {
        .oi = 0x301B, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = CoverOpenS, .capture_id = CoverOpenS_oad, .seq_id = CoverOpenS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = CoverOpenS_RptFlag,
        .report_mode_id = CoverOpenS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_COVER_OPEN_S,
    },
    /* 0x301F */ {
        .oi = 0x301F, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = SwitchOffS, .capture_id = SwitchOffS_oad, .seq_id = SwitchOffS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = SwitchOffS_RptFlag,
        .report_mode_id = SwitchOffS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3020 */ {
        .oi = 0x3020, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = SwitchOffS+1, .capture_id = SwitchOffS_oad+1, .seq_id = SwitchOffS_seq+1,
        .period_id = 0, .depth_id = 0, .report_flag_id = SwitchOffS_RptFlag+1,
        .report_mode_id = SwitchOffS_RptMode+1,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3021 */ {
        .oi = 0x3021, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = HolidayWrS, .capture_id = HolidayWrS_oad, .seq_id = HolidayWrS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = HolidayWrS_RptFlag,
        .report_mode_id = HolidayWrS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t6, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3022 */ {
        .oi = 0x3022, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = SwitchOffS+3, .capture_id = SwitchOffS_oad+3, .seq_id = SwitchOffS_seq+3,
        .period_id = 0, .depth_id = 0, .report_flag_id = SwitchOffS_RptFlag+3,
        .report_mode_id = SwitchOffS_RptMode+3,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3024 */ {
        .oi = 0x3024, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = FeeTabWrS, .capture_id = FeeTabWrS_oad, .seq_id = FeeTabWrS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = FeeTabWrS_RptFlag,
        .report_mode_id = FeeTabWrS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3025 */ {
        .oi = 0x3025, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = FeeTabWrS+1, .capture_id = FeeTabWrS_oad+1, .seq_id = FeeTabWrS_seq+1,
        .period_id = 0, .depth_id = 0, .report_flag_id = FeeTabWrS_RptFlag+1,
        .report_mode_id = FeeTabWrS_RptMode+1,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3026 */ {
        .oi = 0x3026, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = FeeTabWrS+2, .capture_id = FeeTabWrS_oad+2, .seq_id = FeeTabWrS_seq+2,
        .period_id = 0, .depth_id = 0, .report_flag_id = FeeTabWrS_RptFlag+2,
        .report_mode_id = FeeTabWrS_RptMode+2,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3027 */ {
        .oi = 0x3027, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = FeeTabWrS+3, .capture_id = FeeTabWrS_oad+3, .seq_id = FeeTabWrS_seq+3,
        .period_id = 0, .depth_id = 0, .report_flag_id = FeeTabWrS_RptFlag+3,
        .report_mode_id = FeeTabWrS_RptMode+3,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3028 */ {
        .oi = 0x3028, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = FeeTabWrS+4, .capture_id = FeeTabWrS_oad+4, .seq_id = FeeTabWrS_seq+4,
        .period_id = 0, .depth_id = 0, .report_flag_id = FeeTabWrS_RptFlag+4,
        .report_mode_id = FeeTabWrS_RptMode+4,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3029 */ {
        .oi = 0x3029, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = FeeTabWrS+5, .capture_id = FeeTabWrS_oad+5, .seq_id = FeeTabWrS_seq+5,
        .period_id = 0, .depth_id = 0, .report_flag_id = FeeTabWrS_RptFlag+5,
        .report_mode_id = FeeTabWrS_RptMode+5,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x302B */ {
        .oi = 0x302B, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = SwitchErrS, .capture_id = SwitchErrS_oad, .seq_id = SwitchErrS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = SwitchErrS_RptFlag,
        .report_mode_id = SwitchErrS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_SWITCH_ERR_S,
    },
    /* 0x302C */ {
        .oi = 0x302C, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = PowerAbnormalS, .capture_id = PowerAbnormalS_oad, .seq_id = PowerAbnormalS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = PowerAbnormalS_RptFlag,
        .report_mode_id = PowerAbnormalS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_POWER_ABNORMAL_S,
    },
    /* 0x302E */ {
        .oi = 0x302E, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = RTCErrS, .capture_id = RTCErrS_oad, .seq_id = RTCErrS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = RTCErrS_RptFlag,
        .report_mode_id = RTCErrS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x302F */ {
        .oi = 0x302F, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = EmuErrS, .capture_id = EmuErrS_oad, .seq_id = EmuErrS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = EmuErrS_RptFlag,
        .report_mode_id = EmuErrS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_EMU_ERR_S,
    },
    /* 0x303C */ {
        .oi = 0x303C, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = BroadcastTimeS, .capture_id = BroadcastTimeS_oad, .seq_id = BroadcastTimeS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = BroadcastTimeS_RptFlag,
        .report_mode_id = BroadcastTimeS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x3040 */ {
        .oi = 0x3040, .kind = ND_OBJ_RECORD_EVENT,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = ZeroLineErrS, .capture_id = ZeroLineErrS_oad, .seq_id = ZeroLineErrS_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = ZeroLineErrS_RptFlag,
        .report_mode_id = ZeroLineErrS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t0, .acc_time = ND_OBJ_ACC_ZERO_LINE_ERR_S,
    },
    /* 0x5000 */ {
        .oi = 0x5000, .kind = ND_OBJ_RECORD_FREEZE,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = InstantFreeze, .capture_id = InstantFreeze_oad, .seq_id = InstantFreeze_seq,
        .period_id = InstantFreeze_period, .depth_id = InstantFreeze_depth, .report_flag_id = 0,
        .report_mode_id = 0,
        .capture_len = 61, .period_len = 3, .depth_len = 2,
        .record_head = head_freez, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x5002 */ {
        .oi = 0x5002, .kind = ND_OBJ_RECORD_FREEZE,
        .save_device = DEV_FLASH, .save_block = mbase_block_event_flash1, .scheme = 1,
        .save_id = MinuteFreeze1, .capture_id = MinuteFreeze_oad, .seq_id = MinuteFreeze1_seq,
        .period_id = MinuteFreeze_period, .depth_id = MinuteFreeze_depth, .report_flag_id = 0,
        .report_mode_id = 0,
        .capture_len = 61, .period_len = 24, .depth_len = 30,
        .record_head = head_freez, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x5003 */ {
        .oi = 0x5003, .kind = ND_OBJ_RECORD_FREEZE,
        .save_device = DEV_FLASH, .save_block = mbase_block_event_flash2, .scheme = 0,
        .save_id = HourFreeze, .capture_id = HourFreeze_oad, .seq_id = HourFreeze_seq,
        .period_id = HourFreeze_period, .depth_id = HourFreeze_depth, .report_flag_id = 0,
        .report_mode_id = 0,
        .capture_len = 61, .period_len = 3, .depth_len = 2,
        .record_head = head_freez, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x5004 */ {
        .oi = 0x5004, .kind = ND_OBJ_RECORD_FREEZE,
        .save_device = DEV_FLASH, .save_block = mbase_block_event_flash2, .scheme = 0,
        .save_id = HourFreeze+1, .capture_id = HourFreeze_oad+1, .seq_id = HourFreeze_seq+1,
        .period_id = HourFreeze_period+1, .depth_id = HourFreeze_depth+1, .report_flag_id = 0,
        .report_mode_id = 0,
        .capture_len = 61, .period_len = 3, .depth_len = 2,
        .record_head = head_freez, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x5005 */ {
        .oi = 0x5005, .kind = ND_OBJ_RECORD_FREEZE,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = BillFreeze, .capture_id = BillFreeze_oad, .seq_id = BillFreeze_seq,
        .period_id = BillFreeze_period, .depth_id = BillFreeze_depth, .report_flag_id = 0,
        .report_mode_id = 0,
        .capture_len = 61, .period_len = 3, .depth_len = 2,
        .record_head = head_freez, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x5006 */ {
        .oi = 0x5006, .kind = ND_OBJ_RECORD_FREEZE,
        .save_device = DEV_FLASH, .save_block = mbase_block_event_flash2, .scheme = 0,
        .save_id = HourFreeze+3, .capture_id = HourFreeze_oad+3, .seq_id = HourFreeze_seq+3,
        .period_id = HourFreeze_period+3, .depth_id = HourFreeze_depth+3, .report_flag_id = 0,
        .report_mode_id = 0,
        .capture_len = 61, .period_len = 3, .depth_len = 2,
        .record_head = head_freez, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x5008 */ {
        .oi = 0x5008, .kind = ND_OBJ_RECORD_FREEZE,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = HourFreeze+5, .capture_id = HourFreeze_oad+5, .seq_id = HourFreeze_seq+5,
        .period_id = HourFreeze_period+5, .depth_id = HourFreeze_depth+5, .report_flag_id = 0,
        .report_mode_id = 0,
        .capture_len = 61, .period_len = 3, .depth_len = 2,
        .record_head = head_freez, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x5009 */ {
        .oi = 0x5009, .kind = ND_OBJ_RECORD_FREEZE,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = HourFreeze+6, .capture_id = HourFreeze_oad+6, .seq_id = HourFreeze_seq+6,
        .period_id = HourFreeze_period+6, .depth_id = HourFreeze_depth+6, .report_flag_id = 0,
        .report_mode_id = 0,
        .capture_len = 61, .period_len = 3, .depth_len = 2,
        .record_head = head_freez, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x500A */ {
        .oi = 0x500A, .kind = ND_OBJ_RECORD_FREEZE,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = HourFreeze+7, .capture_id = HourFreeze_oad+7, .seq_id = HourFreeze_seq+7,
        .period_id = HourFreeze_period+7, .depth_id = HourFreeze_depth+7, .report_flag_id = 0,
        .report_mode_id = 0,
        .capture_len = 61, .period_len = 3, .depth_len = 2,
        .record_head = head_freez, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x500B */ {
        .oi = 0x500B, .kind = ND_OBJ_RECORD_FREEZE,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = HourFreeze+8, .capture_id = HourFreeze_oad+8, .seq_id = HourFreeze_seq+8,
        .period_id = HourFreeze_period+8, .depth_id = HourFreeze_depth+8, .report_flag_id = 0,
        .report_mode_id = 0,
        .capture_len = 61, .period_len = 3, .depth_len = 2,
        .record_head = head_freez, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0x5011 */ {
        .oi = 0x5011, .kind = ND_OBJ_RECORD_FREEZE,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = StepBillFreeze, .capture_id = StepBillFreeze_oad, .seq_id = StepBillFreeze_seq,
        .period_id = StepBillFreeze_period, .depth_id = StepBillFreeze_depth, .report_flag_id = 0,
        .report_mode_id = 0,
        .capture_len = 61, .period_len = 3, .depth_len = 2,
        .record_head = head_freez, .acc_time = ND_OBJ_ACC_NONE,
    },
    /* 0xFF31 */ {
        .oi = 0xFF31, .kind = ND_OBJ_RECORD_FACTORY,
        .save_device = DEV_EEPROM, .save_block = mbase_block_event, .scheme = 0,
        .save_id = MeterWr645S, .capture_id = MeterWrS_oad, .seq_id = MeterWr645S_seq,
        .period_id = 0, .depth_id = 0, .report_flag_id = MeterWrS_RptFlag,
        .report_mode_id = MeterWrS_RptMode,
        .capture_len = 61, .period_len = 0, .depth_len = 0,
        .record_head = head_t9, .acc_time = ND_OBJ_ACC_NONE,
    },
};

static const nd_obj_record_t *nd_obj_record_lookup(uint16_t oi)
{
    switch (oi) {
    case 0x2015: return &nd_obj_records[0];
    case 0x3005: return &nd_obj_records[1];
    case 0x3011: return &nd_obj_records[2];
    case 0x3012: return &nd_obj_records[3];
    case 0x3013: return &nd_obj_records[4];
    case 0x3015: return &nd_obj_records[5];
    case 0x3016: return &nd_obj_records[6];
    case 0x3017: return &nd_obj_records[7];
    case 0x3018: return &nd_obj_records[8];
    case 0x3019: return &nd_obj_records[9];
    case 0x301A: return &nd_obj_records[10];
    case 0x301B: return &nd_obj_records[11];
    case 0x301F: return &nd_obj_records[12];
    case 0x3020: return &nd_obj_records[13];
    case 0x3021: return &nd_obj_records[14];
    case 0x3022: return &nd_obj_records[15];
    case 0x3024: return &nd_obj_records[16];
    case 0x3025: return &nd_obj_records[17];
    case 0x3026: return &nd_obj_records[18];
    case 0x3027: return &nd_obj_records[19];
    case 0x3028: return &nd_obj_records[20];
    case 0x3029: return &nd_obj_records[21];
    case 0x302B: return &nd_obj_records[22];
    case 0x302C: return &nd_obj_records[23];
    case 0x302E: return &nd_obj_records[24];
    case 0x302F: return &nd_obj_records[25];
    case 0x303C: return &nd_obj_records[26];
    case 0x3040: return &nd_obj_records[27];
    case 0x5000: return &nd_obj_records[28];
    case 0x5002: return &nd_obj_records[29];
    case 0x5003: return &nd_obj_records[30];
    case 0x5004: return &nd_obj_records[31];
    case 0x5005: return &nd_obj_records[32];
    case 0x5006: return &nd_obj_records[33];
    case 0x5008: return &nd_obj_records[34];
    case 0x5009: return &nd_obj_records[35];
    case 0x500A: return &nd_obj_records[36];
    case 0x500B: return &nd_obj_records[37];
    case 0x5011: return &nd_obj_records[38];
    case 0xFF31: return &nd_obj_records[39];
    default: return NULL;
    }
}
