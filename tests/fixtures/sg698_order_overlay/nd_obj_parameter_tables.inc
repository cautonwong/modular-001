/* Native C11 State Grid object metadata table (nd_obj_parameter_tables.inc); invariants locked by C tests. */
#define ND_OBJ_PARAM_ITEM_COUNT 16u
#define ND_OBJ_PARAM_4300_ITEM_COUNT 10u

static const param_item_t param_items[ND_OBJ_PARAM_ITEM_COUNT] = {
    { ND_OBJ_SRC_PARAM_BEFOR_SET_TIME, BeforSetT_Time, 7u },
    { ND_OBJ_SRC_PARAM_AFTER_SET_TIME, AfterSetT_Time, 7u },
    { ND_OBJ_SRC_PARAM_LOCATION1, Meter_Location1, 10u },
    { ND_OBJ_SRC_PARAM_LOCATION2, Meter_Location2, 10u },
    { ND_OBJ_SRC_PARAM_LOCATION3, Meter_Location3, 5u },
    { ND_OBJ_SRC_SEASONDAY_PARA, SeasonDay_Para, 1u },
    { ND_OBJ_SRC_HOLIDAY_TABLE, HoliDay_Table, 6u },
    { ND_OBJ_SRC_PARAM_BEFOR_SET_SEASON, BeforSet_SeasonT, 114u },
    { ND_OBJ_SRC_SEASON_TABLE0, Season_Table0, 3u },
    { ND_OBJ_SRC_SEASON_TABLE1, Season_Table1, 3u },
    { ND_OBJ_SRC_DAY_TABLE00, Day_Table00, 42u },
    { ND_OBJ_SRC_DAY_TABLE10, Day_Table10, 42u },
    { ND_OBJ_SRC_PARAM_BEFOR_SET_BALANCE, BeforSet_Balance, 20u },
    { ND_OBJ_SRC_BALANCE_TIME, Balance_Time, 2u },
    { ND_OBJ_SRC_PARAM_4013_22, BeforSet_WeekTab, 2u },
    { ND_OBJ_SRC_PARAM_4112_22, BeforSet_ActCom, 3u },
};

static const param_get4300_item_t param_get4300_items[ND_OBJ_PARAM_4300_ITEM_COUNT] = {
    { 0x0301u, TYPE_visible_string, 5u, Factory_No },
    { 0x0302u, TYPE_visible_string, 4u, Version_SoftWare },
    { 0x0303u, TYPE_visible_string, 6u, Date_SoftWare },
    { 0x0304u, TYPE_visible_string, 4u, Version_HardWare },
    { 0x0305u, TYPE_visible_string, 6u, Date_HardWare },
    { 0x0306u, TYPE_visible_string, 8u, Extend_Info },
    { 0x0400u, TYPE_date_time_s, 7u, Produced_Date },
    { 0x0700u, TYPE_bool, 1u, FollowReport_en },
    { 0x0800u, TYPE_bool, 1u, ActiveReport_en },
    { 0x0900u, TYPE_bool, 1u, Comm_Master_en },
};

_Static_assert(ND_OBJ_PARAM_ITEM_COUNT > 0u,
               "parameter item table must not be empty");
_Static_assert(ND_OBJ_PARAM_4300_ITEM_COUNT > 0u,
               "parameter 4300 table must not be empty");
