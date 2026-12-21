/* Native C11 State Grid object metadata table (nd_obj_prepaid_oi.inc); invariants locked by C tests. */
#define ND_OBJ_PREPAID_OI_COUNT 27u

static const uint16_t prepaid_oi[ND_OBJ_PREPAID_OI_COUNT] = {
    0x201Bu, 0x201Cu, 0x202Cu, 0x202Du, 0x202Eu, 0x2032u,
    0x3024u, 0x3025u, 0x3027u, 0x3028u, 0x3029u, 0x400Au, 0x400Bu,
    0x400Du, 0x4018u, 0x4019u, 0x401Au, 0x401Bu, 0x401Eu, 0x401Fu,
    0x4020u, 0x4021u, 0x4022u, 0x500Au, 0x500Bu, 0x5011u, 0x2099u,
};

_Static_assert(ND_OBJ_PREPAID_OI_COUNT > 0u,
               "prepaid OI table must not be empty");
