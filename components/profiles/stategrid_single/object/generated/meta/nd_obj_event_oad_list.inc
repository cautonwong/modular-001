/* Native C11 State Grid object metadata table (nd_obj_event_oad_list.inc); invariants locked by C tests. */
#define ND_OBJ_EVENT_OAD_COUNT 23u

static const uint32_t event_oad_list[ND_OBJ_EVENT_OAD_COUNT] = {
    0x30050700u, 0x30110200u, 0x30120200u, 0x30130200u, 0x30150200u, 0x30160200u,
    0x30170200u, 0x30180200u, 0x30190200u, 0x301A0200u, 0x301B0200u, 0x301F0200u,
    0x30200200u, 0x30210200u, 0x30220200u, 0x30260200u, 0x302B0200u, 0x302C0200u,
    0x302E0200u, 0x302F0200u, 0x303C0200u, 0x30400200u, 0xFF310000u,
};

_Static_assert(ND_OBJ_EVENT_OAD_COUNT > 0u,
               "event OAD table must not be empty");
