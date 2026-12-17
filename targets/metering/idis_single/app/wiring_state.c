#include "wiring_state.h"

/* One restricted composition-root root aggregate for the product state.
 * The existing linker symbol is retained to avoid adding a new mutable global. */
idis_root_state_t g_idis_storage_state;
