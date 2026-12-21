/* Native C11 State Grid object metadata table (nd_obj_variable_scalers.inc); invariants locked by C tests. */
#define ND_OBJ_VARIABLE_SCALER_COUNT 15u

static const struct {
    uint16_t oi;
    int8_t convert;
    uint8_t unit;
} variable_scalers[ND_OBJ_VARIABLE_SCALER_COUNT] = {
    { 0x2000, -2, unit_Hz },
    { 0x2001, -3, unit_A },
    { 0x2004, -1, unit_W },
    { 0x2006, -1, unit_VA },
    { 0x2007, -1, unit_W },
    { 0x200A, -3, unit_undefined },
    { 0x200F, -2, unit_Hz },
    { 0x2010, -1, unit_tempture },
    { 0x2011, -2, unit_V },
    { 0x2013, 0, unit_minute },
    { 0x2014, 0, unit_undefined },
    { 0x2015, 0, 0 },
    { 0x2031, -2, unit_kWh },
    { 0x2040, 0, unit_undefined },
    { 0x2041, 0, unit_undefined },
};

_Static_assert(ND_OBJ_VARIABLE_SCALER_COUNT > 0u,
               "variable scalers table must not be empty");
