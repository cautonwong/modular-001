/* Native C11 State Grid capture OAD table. */

#define ND_OBJ_CAPTURE_OAD_COUNT 59u

static const uint32_t nd_obj_capture_oads[] = {
    0x201E0200u,
    0x20200200u,
    0x20210200u,
    0x20220200u,
    0x20230200u,
    0x20240200u,
    0x30050700u,
    0x30110200u,
    0x30120200u,
    0x30130200u,
    0x30150200u,
    0x30160200u,
    0x30170200u,
    0x30180200u,
    0x30190200u,
    0x301A0200u,
    0x301B0200u,
    0x301F0200u,
    0x30200200u,
    0x30210200u,
    0x30220200u,
    0x30240200u,
    0x30250200u,
    0x30260200u,
    0x30270200u,
    0x30280200u,
    0x30290200u,
    0x302B0200u,
    0x302C0200u,
    0x302E0200u,
    0x302F0200u,
    0x303C0200u,
    0x30400200u,
    0x33000200u,
    0x33020206u,
    0x330C0206u,
    0x33100206u,
    0x33100207u,
    0x33100208u,
    0x33100209u,
    0x33110206u,
    0x33140206u,
    0x33140207u,
    0x33150206u,
    0x33150207u,
    0x50000200u,
    0x50020200u,
    0x50030200u,
    0x50040200u,
    0x50050200u,
    0x50060200u,
    0x50080200u,
    0x50090200u,
    0x500A0200u,
    0x500B0200u,
    0x50110200u,
    0xFF310000u,
    0xFFFE0000u,
    0xFFFE0001u,
};

int nd_obj_capture_oad_supported(uint32_t oad)
{
    uint32_t key = oad & 0xFFFF1FFFu;
    uint16_t low = 0;
    uint16_t high = ND_OBJ_CAPTURE_OAD_COUNT;

    while (low < high) {
        uint16_t mid = (uint16_t)((low + high) / 2);
        if (nd_obj_capture_oads[mid] < key) {
            low = (uint16_t)(mid + 1);
        } else {
            high = mid;
        }
    }
    return low < ND_OBJ_CAPTURE_OAD_COUNT && nd_obj_capture_oads[low] == key;
}
