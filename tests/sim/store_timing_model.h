#ifndef ND_TESTS_SIM_STORE_TIMING_MODEL_H
#define ND_TESTS_SIM_STORE_TIMING_MODEL_H

#include <stdint.h>

#include "components/storage/queue/nd_store_queue.h"

/*
 * Host-only device timing model for the store queue: AT24C256 EEPROM page
 * writes cost 5 ms/page, MX25L NOR page programs cost 3 ms/page and sector
 * erases cost 200 ms. Time is virtual and advanced by the caller's now_us;
 * no host sleep occurs, so a main-loop step can be timed for wall-clock WCET.
 */
#define SIM_STORE_DEVICE_EEPROM 0u
#define SIM_STORE_DEVICE_NOR 1u
#define SIM_STORE_EEPROM_PAGE_BYTES 128u
#define SIM_STORE_EEPROM_PAGE_WRITE_MS 5u
#define SIM_STORE_NOR_PAGE_BYTES 256u
#define SIM_STORE_NOR_PAGE_PROGRAM_MS 3u
#define SIM_STORE_NOR_SECTOR_BYTES 4096u
#define SIM_STORE_NOR_SECTOR_ERASE_MS 200u

typedef struct {
    nd_store_queue_port_t port;
    uint8_t *memory;
    uint32_t memory_size;
    uint32_t busy_until_us;
    uint32_t active_offset;
    uint16_t active_len;
    const uint8_t *active_buf;
    uint8_t active_device;
    uint8_t active_kind; /* 0 idle, 1 write, 2 erase */
    uint32_t pages_programmed;
    uint32_t writes_started;
    uint32_t erases_started;
    uint32_t last_operation_us;
} sim_store_timing_t;

void sim_store_timing_init(sim_store_timing_t *model, uint8_t *memory,
                           uint32_t memory_size);

#endif
