/* Native C11 DL/T 645 record column table (retired generator baseline).
 *
 * The first element of each oads/lens array is the item count/total;
 * the remaining elements are the requested 645 columns in wire order. */

enum {
    ND_SG645_GUARD_NONE = 0,
    ND_SG645_GUARD_SETTLEMENT = 1,
    ND_SG645_GUARD_OVER_CURRENT = 2,
    ND_SG645_GUARD_SWITCH = 3,
    ND_SG645_GUARD_PROGRAM_BLOCK = 4,
    ND_SG645_GUARD_POWER_OFF = 5,
    ND_SG645_GUARD_SWITCH_ERR = 6,
    ND_SG645_GUARD_POWER_ABNORMAL = 7,
    ND_SG645_GUARD_HOUR_FREEZE = 8,
    ND_SG645_GUARD_DAY_FREEZE = 9,
    ND_SG645_GUARD_TARIFF_BIT3 = 10,
    ND_SG645_GUARD_LOAD_COLUMN = 11,
};

static const uint32_t nd_sg645_day_freeze_oads[] =
    { 0x0000000Du,0x20210200u,0x00100200u,0x00200200u,0xEEEEAA01u,0xEEEEAA01u,0xEEEEAA01u,
      0xEEEEAA01u,0xEEEEAA01u,0xEEEEAA01u,0xEEEEAA01u,0xEEEEAA01u,0x20040200u,0x20050200u };
static const uint16_t nd_sg645_day_freeze_lens[] =
    { 0x010Du,0x0005u,0x8034u,0x8034u,0x8034u,0x8034u,0x8034u,0x8034u,0x8034u,0x8034u,0x8068u,
      0x8068u,0x000Cu,0x000Cu };
static const uint16_t nd_sg645_day_freeze_package_lens[] =
    { 0x0005u,0x8034u,0x8034u,0xC034u,0xC034u,0xC034u,0xC034u,0xC034u,0xC034u,0xC068u,0xC068u,
      0x0018u };

static const uint32_t nd_sg645_hour_freeze_oads[] =
    { 0x00000003u,0x20210200u,0x00100201u,0x00200201u };
static const uint16_t nd_sg645_hour_freeze_lens[] =
    { 0x000Du,0x0005u,0x0004u,0x0004u };
static const uint16_t nd_sg645_hour_freeze_package_lens[] =
    { 0x0005u,0x0004u,0x0004u };

static const uint32_t nd_sg645_over_current_oads[] =
    { 0x00000031u,0x201E0200u,0x00102201u,0x00202201u,0xEEEE0004u,0xEEEE0004u,0x00102201u,
      0x00202201u,0xEEEE0004u,0xEEEE0004u,0x20002201u,0x20012201u,0x20042202u,0x20052202u,
      0x200A2202u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0x20002202u,0x20012202u,
      0x20042203u,0x20052203u,0x200A2203u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,
      0x20002203u,0x20012203u,0x20042204u,0x20052204u,0x200A2204u,0x20200200u,0x00108201u,
      0x00208201u,0xEEEE0004u,0xEEEE0004u,0x00108201u,0x00208201u,0xEEEE0004u,0xEEEE0004u,
      0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,
      0xEEEE0004u };
static const uint16_t nd_sg645_over_current_lens[] =
    { 0x00B3u,0x0006u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0002u,
      0x0003u,0x0003u,0x0003u,0x0002u,0x0004u,0x0004u,0x0004u,0x0004u,0x0002u,0x0003u,0x0003u,
      0x0003u,0x0002u,0x0004u,0x0004u,0x0004u,0x0004u,0x0002u,0x0003u,0x0003u,0x0003u,0x0002u,
      0x0006u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,
      0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u };

static const uint32_t nd_sg645_cover_open_oads[] =
    { 0x0000000Eu,0x201E0200u,0x20200200u,0x00102201u,0x00202201u,0xEEEE0004u,0xEEEE0004u,
      0xEEEE0004u,0xEEEE0004u,0x00108201u,0x00208201u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,
      0xEEEE0004u };
static const uint16_t nd_sg645_cover_open_lens[] =
    { 0x003Cu,0x0006u,0x0006u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,
      0x0004u,0x0004u,0x0004u,0x0004u };

static const uint32_t nd_sg645_power_off_oads[] =
    { 0x00000002u,0x201E0200u,0x20200200u };
static const uint16_t nd_sg645_power_off_lens[] =
    { 0x000Cu,0x0006u,0x0006u };

static const uint32_t nd_sg645_switch_off_oads[] =
    { 0x00000008u,0x201E0200u,0xEEEE0004u,0x00102201u,0x00202201u,0xEEEE0004u,0xEEEE0004u,
      0xEEEE0004u,0xEEEE0004u };
static const uint16_t nd_sg645_switch_off_lens[] =
    { 0x0022u,0x0006u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u };

static const uint32_t nd_sg645_switch_on_oads[] =
    { 0x00000008u,0x201E0200u,0xEEEE0004u,0x00102201u,0x00202201u,0xEEEE0004u,0xEEEE0004u,
      0xEEEE0004u,0xEEEE0004u };
static const uint16_t nd_sg645_switch_on_lens[] =
    { 0x0022u,0x0006u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u };

static const uint32_t nd_sg645_bill_day_write_oads[] =
    { 0x00000003u,0x201E0200u,0xEEEE0004u,0x41162200u };
static const uint16_t nd_sg645_bill_day_write_lens[] =
    { 0x0010u,0x0006u,0x0004u,0x0006u };

static const uint32_t nd_sg645_act_comb_write_oads[] =
    { 0x00000003u,0x201E0200u,0xEEEE0004u,0x41122200u };
static const uint16_t nd_sg645_act_comb_write_lens[] =
    { 0x000Bu,0x0006u,0x0004u,0x0001u };

static const uint32_t nd_sg645_week_tab_write_oads[] =
    { 0x00000003u,0x201E0200u,0xEEEE0004u,0x40132200u };
static const uint16_t nd_sg645_week_tab_write_lens[] =
    { 0x000Bu,0x0006u,0x0004u,0x0001u };

static const uint32_t nd_sg645_set_time_oads[] =
    { 0x00000003u,0xEEEE0004u,0x201E0200u,0x20200200u };
static const uint16_t nd_sg645_set_time_lens[] =
    { 0x0010u,0x0004u,0x0006u,0x0006u };

static const uint32_t nd_sg645_event_clear_oads[] =
    { 0x00000003u,0x201E0200u,0xEEEE0004u,0x330C0206u };
static const uint16_t nd_sg645_event_clear_lens[] =
    { 0x000Eu,0x0006u,0x0004u,0x0004u };

static const uint32_t nd_sg645_meter_clear_oads[] =
    { 0x0000001Au,0x201E0200u,0xEEEE0004u,0x00102201u,0x00202201u,0xEEEE0004u,0xEEEE0004u,
      0xEEEE0004u,0xEEEE0004u,0x00102201u,0x00202201u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,
      0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,
      0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u,0xEEEE0004u };
static const uint16_t nd_sg645_meter_clear_lens[] =
    { 0x006Au,0x0006u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,
      0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,0x0004u,
      0x0004u,0x0004u,0x0004u,0x0004u,0x0004u };

static const uint32_t nd_sg645_switch_err_oads[] =
    { 0x00000007u,0x201E0200u,0x20200200u,0xF2052201u,0x00102201u,0x00202201u,0x00108201u,
      0x00208201u };
static const uint16_t nd_sg645_switch_err_lens[] =
    { 0x001Du,0x0006u,0x0006u,0x0001u,0x0004u,0x0004u,0x0004u,0x0004u };

static const uint32_t nd_sg645_power_abnormal_oads[] =
    { 0x00000004u,0x201E0200u,0x20200200u,0x00102201u,0x00202201u };
static const uint16_t nd_sg645_power_abnormal_lens[] =
    { 0x0014u,0x0006u,0x0006u,0x0004u,0x0004u };

static const uint32_t nd_sg645_meter_wr_645_oads[] =
    { 0x00000003u,0x201E0200u,0xFFFE0001u,0xFFFE0000u };
static const uint16_t nd_sg645_meter_wr_645_lens[] =
    { 0x0032u,0x0006u,0x0004u,0x0028u };

static const uint32_t nd_sg645_load_voltage_oads[] =
    { 0x00000003u,0x20000201u,0x20000202u,0x20000203u };
static const uint16_t nd_sg645_load_voltage_lens[] =
    { 0x0006u,0x0002u,0x0002u,0x0002u };

static const uint32_t nd_sg645_load_current_oads[] =
    { 0x00000003u,0x20010201u,0x20010202u,0x20010203u };
static const uint16_t nd_sg645_load_current_lens[] =
    { 0x0009u,0x0003u,0x0003u,0x0003u };

static const uint32_t nd_sg645_load_power_oads[] =
    { 0x00000004u,0x20040201u,0x20040202u,0x20040203u,0x20040204u };
static const uint16_t nd_sg645_load_power_lens[] =
    { 0x000Cu,0x0004u,0x0004u,0x0004u,0x0004u };

static const uint32_t nd_sg645_load_pf_oads[] =
    { 0x00000004u,0x200A0201u,0x200A0202u,0x200A0203u,0x200A0204u };
static const uint16_t nd_sg645_load_pf_lens[] =
    { 0x0008u,0x0002u,0x0002u,0x0002u,0x0002u };

static const uint32_t nd_sg645_load_energy_oads[] =
    { 0x00000004u,0x00100201u,0x00200201u,0xEEEE0004u,0xEEEE0004u };
static const uint16_t nd_sg645_load_energy_lens[] =
    { 0x000Cu,0x0004u,0x0004u,0x0004u,0x0004u };

typedef struct nd_sg645_record_row {
    uint32_t mask;
    uint32_t value;
    uint32_t record;
    const uint32_t *columns;
    const uint16_t *column_len;
    const uint16_t *package_len;
    uint16_t package_num;
    uint8_t di1;
    uint8_t package;
    uint8_t mark_bit;
    uint8_t guard;
} nd_sg645_record_row_t;

static const nd_sg645_record_row_t nd_sg645_record_rows[] = {
    { .mask = 0xFF000000u, .value = 0x00000000u, .record = 0x50050200u,
      .columns = NULL,
      .column_len = NULL,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0xFF, .guard = ND_SG645_GUARD_SETTLEMENT },
    { .mask = 0xFF000000u, .value = 0x19000000u, .record = 0x30050700u,
      .columns = nd_sg645_over_current_oads,
      .column_len = nd_sg645_over_current_lens,
      .package_len = NULL,
      .package_num = 1, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_OVER_CURRENT },
    { .mask = 0xFF000000u, .value = 0x1E000000u, .record = 0x30200200u,
      .columns = nd_sg645_switch_on_oads,
      .column_len = nd_sg645_switch_on_lens,
      .package_len = NULL,
      .package_num = 1, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_SWITCH },
    { .mask = 0xFF000000u, .value = 0x1D000000u, .record = 0x301F0200u,
      .columns = nd_sg645_switch_off_oads,
      .column_len = nd_sg645_switch_off_lens,
      .package_len = NULL,
      .package_num = 1, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_SWITCH },
    { .mask = 0xFFFFFF00u, .value = 0x03300D00u, .record = 0x301B0200u,
      .columns = nd_sg645_cover_open_oads,
      .column_len = nd_sg645_cover_open_lens,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_PROGRAM_BLOCK },
    { .mask = 0xFFFFFF00u, .value = 0x03300C00u, .record = 0x301A0200u,
      .columns = nd_sg645_bill_day_write_oads,
      .column_len = nd_sg645_bill_day_write_lens,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_PROGRAM_BLOCK },
    { .mask = 0xFFFFFF00u, .value = 0x03300900u, .record = 0x30220200u,
      .columns = nd_sg645_act_comb_write_oads,
      .column_len = nd_sg645_act_comb_write_lens,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_PROGRAM_BLOCK },
    { .mask = 0xFFFFFF00u, .value = 0x03300700u, .record = 0x30190200u,
      .columns = nd_sg645_week_tab_write_oads,
      .column_len = nd_sg645_week_tab_write_lens,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_PROGRAM_BLOCK },
    { .mask = 0xFFFFFF00u, .value = 0x03300400u, .record = 0x30160200u,
      .columns = nd_sg645_set_time_oads,
      .column_len = nd_sg645_set_time_lens,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_PROGRAM_BLOCK },
    { .mask = 0xFFFFFF00u, .value = 0x03300300u, .record = 0x30150200u,
      .columns = nd_sg645_event_clear_oads,
      .column_len = nd_sg645_event_clear_lens,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_PROGRAM_BLOCK },
    { .mask = 0xFFFFFF00u, .value = 0x03300100u, .record = 0x30130200u,
      .columns = nd_sg645_meter_clear_oads,
      .column_len = nd_sg645_meter_clear_lens,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_PROGRAM_BLOCK },
    { .mask = 0xFFFFFF00u, .value = 0x03300000u, .record = 0xFF310000u,
      .columns = nd_sg645_meter_wr_645_oads,
      .column_len = nd_sg645_meter_wr_645_lens,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_PROGRAM_BLOCK },
    { .mask = 0xFFFF0000u, .value = 0x03110000u, .record = 0x30110200u,
      .columns = nd_sg645_power_off_oads,
      .column_len = nd_sg645_power_off_lens,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_POWER_OFF },
    { .mask = 0xFFFF0000u, .value = 0x03360000u, .record = 0x302B0200u,
      .columns = nd_sg645_switch_err_oads,
      .column_len = nd_sg645_switch_err_lens,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_SWITCH_ERR },
    { .mask = 0xFFFF0000u, .value = 0x03370000u, .record = 0x302C0200u,
      .columns = nd_sg645_power_abnormal_oads,
      .column_len = nd_sg645_power_abnormal_lens,
      .package_len = NULL,
      .package_num = 0, .di1 = 0xFF, .package = 0,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_POWER_ABNORMAL },
    { .mask = 0xFFFF0000u, .value = 0x05040000u, .record = 0x50030200u,
      .columns = nd_sg645_hour_freeze_oads,
      .column_len = nd_sg645_hour_freeze_lens,
      .package_len = nd_sg645_hour_freeze_package_lens,
      .package_num = 3, .di1 = 0xFF, .package = 1,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_HOUR_FREEZE },
    { .mask = 0xFFFF0000u, .value = 0x05010000u, .record = 0x50000200u,
      .columns = nd_sg645_day_freeze_oads,
      .column_len = nd_sg645_day_freeze_lens,
      .package_len = nd_sg645_day_freeze_package_lens,
      .package_num = 12, .di1 = 0xFF, .package = 1,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_DAY_FREEZE },
    { .mask = 0xFFFF0000u, .value = 0x05020000u, .record = 0x50080200u,
      .columns = nd_sg645_day_freeze_oads,
      .column_len = nd_sg645_day_freeze_lens,
      .package_len = nd_sg645_day_freeze_package_lens,
      .package_num = 12, .di1 = 0xFF, .package = 1,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_DAY_FREEZE },
    { .mask = 0xFFFF0000u, .value = 0x05030000u, .record = 0x50090200u,
      .columns = nd_sg645_day_freeze_oads,
      .column_len = nd_sg645_day_freeze_lens,
      .package_len = nd_sg645_day_freeze_package_lens,
      .package_num = 12, .di1 = 0xFF, .package = 1,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_DAY_FREEZE },
    { .mask = 0xFFFF0000u, .value = 0x05060000u, .record = 0x50040200u,
      .columns = nd_sg645_day_freeze_oads,
      .column_len = nd_sg645_day_freeze_lens,
      .package_len = nd_sg645_day_freeze_package_lens,
      .package_num = 12, .di1 = 0xFF, .package = 1,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_DAY_FREEZE },
    { .mask = 0xFFFF0000u, .value = 0x05050000u, .record = 0x500A0200u,
      .columns = nd_sg645_day_freeze_oads,
      .column_len = nd_sg645_day_freeze_lens,
      .package_len = nd_sg645_day_freeze_package_lens,
      .package_num = 12, .di1 = 0xFF, .package = 1,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_TARIFF_BIT3 },
    { .mask = 0xFFFF0000u, .value = 0x05070000u, .record = 0x500B0200u,
      .columns = nd_sg645_day_freeze_oads,
      .column_len = nd_sg645_day_freeze_lens,
      .package_len = nd_sg645_day_freeze_package_lens,
      .package_num = 12, .di1 = 0xFF, .package = 1,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_TARIFF_BIT3 },
    { .mask = 0xFFFF0000u, .value = 0x06100000u, .record = 0x50020200u,
      .columns = nd_sg645_load_voltage_oads,
      .column_len = nd_sg645_load_voltage_lens,
      .package_len = NULL,
      .package_num = 1, .di1 = 0x01, .package = 2,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_LOAD_COLUMN },
    { .mask = 0xFFFF0000u, .value = 0x06100000u, .record = 0x50020200u,
      .columns = nd_sg645_load_current_oads,
      .column_len = nd_sg645_load_current_lens,
      .package_len = NULL,
      .package_num = 1, .di1 = 0x02, .package = 2,
      .mark_bit = 0x00, .guard = ND_SG645_GUARD_LOAD_COLUMN },
    { .mask = 0xFFFF0000u, .value = 0x06100000u, .record = 0x50020200u,
      .columns = nd_sg645_load_power_oads,
      .column_len = nd_sg645_load_power_lens,
      .package_len = NULL,
      .package_num = 255, .di1 = 0x03, .package = 2,
      .mark_bit = 0x01, .guard = ND_SG645_GUARD_LOAD_COLUMN },
    { .mask = 0xFFFF0000u, .value = 0x06100000u, .record = 0x50020200u,
      .columns = nd_sg645_load_pf_oads,
      .column_len = nd_sg645_load_pf_lens,
      .package_len = NULL,
      .package_num = 255, .di1 = 0x05, .package = 2,
      .mark_bit = 0x02, .guard = ND_SG645_GUARD_LOAD_COLUMN },
    { .mask = 0xFFFF0000u, .value = 0x06100000u, .record = 0x50020200u,
      .columns = nd_sg645_load_energy_oads,
      .column_len = nd_sg645_load_energy_lens,
      .package_len = NULL,
      .package_num = 1, .di1 = 0x06, .package = 2,
      .mark_bit = 0x03, .guard = ND_SG645_GUARD_LOAD_COLUMN },
};
