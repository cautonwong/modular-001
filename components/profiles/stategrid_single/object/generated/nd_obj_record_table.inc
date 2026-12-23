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

static const uint32_t *const k_record_heads[] = {
    head_t0, head_t1, head_t4, head_t3, head_t5, head_t6, head_freez, head_t9,
};

static const nd_obj_record_t nd_obj_records[] = {
    { .oi=0x2015u, .head=0u, .capture_len=0u, .period_len=0u, .depth_len=0u, .flags=0x0002u },
    { .oi=0x3005u, .head=1u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x0CB4u },
    { .oi=0x3011u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x14B4u },
    { .oi=0x3012u, .head=2u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3013u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3015u, .head=3u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3016u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3017u, .head=4u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3018u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3019u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x301Au, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x301Bu, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x04B4u },
    { .oi=0x301Fu, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3020u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3021u, .head=5u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3022u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3024u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3025u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3026u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3027u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3028u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3029u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x302Bu, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x18B4u },
    { .oi=0x302Cu, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x10B4u },
    { .oi=0x302Eu, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x302Fu, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x08B4u },
    { .oi=0x303Cu, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B4u },
    { .oi=0x3040u, .head=0u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x1CB4u },
    { .oi=0x5000u, .head=6u, .capture_len=61u, .period_len=3u, .depth_len=2u, .flags=0x00B5u },
    { .oi=0x5002u, .head=6u, .capture_len=61u, .period_len=24u, .depth_len=30u, .flags=0x02F9u },
    { .oi=0x5003u, .head=6u, .capture_len=61u, .period_len=3u, .depth_len=2u, .flags=0x0109u },
    { .oi=0x5004u, .head=6u, .capture_len=61u, .period_len=3u, .depth_len=2u, .flags=0x0109u },
    { .oi=0x5005u, .head=6u, .capture_len=61u, .period_len=3u, .depth_len=2u, .flags=0x00B5u },
    { .oi=0x5006u, .head=6u, .capture_len=61u, .period_len=3u, .depth_len=2u, .flags=0x0109u },
    { .oi=0x5008u, .head=6u, .capture_len=61u, .period_len=3u, .depth_len=2u, .flags=0x00B5u },
    { .oi=0x5009u, .head=6u, .capture_len=61u, .period_len=3u, .depth_len=2u, .flags=0x00B5u },
    { .oi=0x500Au, .head=6u, .capture_len=61u, .period_len=3u, .depth_len=2u, .flags=0x00B5u },
    { .oi=0x500Bu, .head=6u, .capture_len=61u, .period_len=3u, .depth_len=2u, .flags=0x00B5u },
    { .oi=0x5011u, .head=6u, .capture_len=61u, .period_len=3u, .depth_len=2u, .flags=0x00B5u },
    { .oi=0xFF31u, .head=7u, .capture_len=61u, .period_len=0u, .depth_len=0u, .flags=0x00B7u },
};

static const uint8_t k_rec_id_off[7] = { 0u, 29u, 46u, 65u, 80u, 95u, 108u };
static const uint8_t k_rec_id_stream[121] = {
    0x00u, 0x16u, 0xFFu, 0x03u, 0x04u, 0xFFu, 0x07u, 0x02u, 0x04u, 0xFFu, 0x0Au, 0x02u, 0xFFu, 0x04u, 0x04u, 0x02u,
    0x9Eu, 0x02u, 0x23u, 0x10u, 0xFFu, 0x03u, 0x02u, 0x04u, 0xFFu, 0x04u, 0x02u, 0x97u, 0x02u, 0x00u, 0xCCu, 0x05u,
    0xFFu, 0x1Au, 0x02u, 0x91u, 0x01u, 0x15u, 0xFFu, 0x04u, 0x02u, 0x04u, 0xFFu, 0x04u, 0x02u, 0x64u, 0x00u, 0xF0u,
    0x06u, 0xFFu, 0x1Au, 0x02u, 0xD9u, 0x01u, 0x23u, 0x10u, 0xFFu, 0x03u, 0x02u, 0x04u, 0xFFu, 0x04u, 0x02u, 0xDEu,
    0x01u, 0xFFu, 0x1Cu, 0x00u, 0x88u, 0x05u, 0x15u, 0xFFu, 0x04u, 0x02u, 0x04u, 0xFFu, 0x04u, 0x02u, 0x85u, 0x05u,
    0xFFu, 0x1Cu, 0x00u, 0xA2u, 0x05u, 0x15u, 0xFFu, 0x04u, 0x02u, 0x04u, 0xFFu, 0x04u, 0x02u, 0x9Fu, 0x05u, 0x00u,
    0x82u, 0x06u, 0xFFu, 0x1Au, 0x02u, 0xB5u, 0x06u, 0xFFu, 0x0Au, 0x00u, 0x86u, 0x06u, 0xB7u, 0x03u, 0x35u, 0xFFu,
    0x1Au, 0x02u, 0xEBu, 0x06u, 0xFFu, 0x0Au, 0x00u, 0xBCu, 0x06u,
};

static const nd_obj_record_t *nd_obj_record_lookup(uint16_t oi)
{
    for (unsigned int i = 0;
         i < sizeof(nd_obj_records) / sizeof(nd_obj_records[0]); i++) {
        if (nd_obj_records[i].oi == oi) {
            return &nd_obj_records[i];
        }
    }
    return NULL;
}
