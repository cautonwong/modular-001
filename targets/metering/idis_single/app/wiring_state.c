#include "wiring_state.h"

/* Static .bss for the wiring units, in one non-LTO object so the linker map
 * attributes the bytes to this file. The four structs stay separate; there is
 * no aggregate context spanning the product. */
idis_comm_state_t g_idis_comm_state;
idis_metering_state_t g_idis_metering_state;
idis_storage_state_t g_idis_storage_state;
idis_power_state_t g_idis_power_state;
