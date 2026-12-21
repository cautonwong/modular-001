/* Native C11 State Grid freeze-key map. */

int nd_obj_freeze_key(uint32_t oad, nd_freeze_key_t *key)
{
    if (key == NULL) {
        return -1;
    }
    key->scheme = (uint8_t)((oad >> 13) & 0x07);
    switch (oad & 0xFFFF0000u) {
    case 0x50020000u:
        key->kind = ND_FREEZE_MINUTE;
        break;
    case 0x50030000u:
        key->kind = ND_FREEZE_HOUR;
        key->scheme = 0;
        break;
    case 0x50040000u:
        key->kind = ND_FREEZE_DAY;
        key->scheme = 0;
        break;
    case 0x50060000u:
        key->kind = ND_FREEZE_MONTH;
        key->scheme = 0;
        break;
    case 0x50050000u:
        key->kind = ND_FREEZE_BILL;
        key->scheme = 0;
        break;
    case 0x50000000u:
        key->kind = ND_FREEZE_INSTANT;
        key->scheme = 0;
        break;
    default:
        return -1;
    }
    return 0;
}
