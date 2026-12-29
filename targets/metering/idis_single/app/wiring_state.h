#ifndef ND_TARGET_IDIS_SINGLE_WIRING_STATE_H
#define ND_TARGET_IDIS_SINGLE_WIRING_STATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Per-unit composition state. One restricted root aggregate holds the four
 * unit states below; the sibling units read each state through its accessor. */

#include "wiring_idis.h"
#include "board_ports.h"
#include "components/protocol/dlms/include/nd_cosem_port.h"
#include "components/services/maintenance/nd_maintenance.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_registry.h"
#include "cpu_surport.h"
#include "domains/common/calendar.h"
#include "components/services/push/push.h"
#include "targets/metering/idis_single/board/board_io.h"
#include "targets/metering/idis_single/board/meter_config.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_calendar.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_clock.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_data.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_demand.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_disconnect.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_extended_register.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_image_transfer.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_limiter.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_push.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_register_monitor.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_script_table.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_setup.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_single_action.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_classes.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_port.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_average.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_calibration.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_energy_store.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_event.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_event_map.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_mbus.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_objects.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_pq.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_profile_table.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_profiles.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_scheduler.h"
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
#include "infra/drivers/storage/block/block_ops.h"
#include "components/storage/engine/pulse_store.h"
#include "components/storage/queue/nd_store_queue.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "targets/metering/idis_single/board/board_eeprom.h"
#include "targets/metering/idis_single/board/board_flash.h"
#include "app_core.h"
#include "domains/common/brownout_delta.h"
#include "domains/metering/pulse_lane.h"

enum {
    EEPROM_EVENT = 0u,
    EEPROM_DEMAND = 1024u,
    EEPROM_DISCONNECT = 2048u,
    EEPROM_MAX_DEMAND = 3072u,
    EEPROM_ENERGY = 4096u,
    EEPROM_CLOCK = 5120u,
    EEPROM_PQ = 6144u,
    EEPROM_CALENDAR = 7168u,
    EEPROM_CALENDAR_EXTRA = 9216u,
    EEPROM_RELAYS = 15360u,
    EEPROM_MBUS = 16384u,
    EEPROM_PUSH = 18432u,
    EEPROM_SCRIPT = 22528u,
    EEPROM_SINGLE_ACTION = 30720u,
    EEPROM_POWER = 32768u,
    EEPROM_MONITOR = 33792u,
    EEPROM_LIMITER = 34816u,
    EEPROM_IMAGE = 35840u,
    EEPROM_SETUP = 36864u,
    EEPROM_REGISTRY = ND_IDIS_REGISTRY_EEPROM_OFFSET,
    EEPROM_PERIOD = 300u,
    EEPROM_ENERGY_BASE = ND_IDIS_ENERGY_BASE_OFFSET,
    EEPROM_ENERGY_BASE_ALT = ND_IDIS_ENERGY_BASE_ALT_OFFSET,
    EEPROM_ENERGY_BASE_BYTES = ND_IDIS_ENERGY_BASE_BYTES,
    /* Free between the 640 KiB profile region and the 1 MiB image region. */
    FLASH_ENERGY_JOURNAL = 0xA0000u,
    FLASH_ENERGY_JOURNAL_BYTES = 16384u,
    FLASH_IMAGE = 1048576u,
    /* After both 1 KiB energy snapshot slots (0xE800..0xF000). */
    EEPROM_BROWNOUT_A = 0xF000u,
    EEPROM_BROWNOUT_B = 0xF080u
};

typedef struct {
    void *port;
    nd_clock_port_t clock_port;
    nd_crypto_port_t esam_crypto;
    nd_maintenance_storage_t maintenance_storage;
    nd_maintenance_t *maintenance;
} idis_comm_state_t;

typedef struct {
    nd_idis_objects_t objects;
    nd_measurement_port_t measurement;
    board_measurement_calibration_t measurement_calibration;
    board_measurement_ctx_t measurement_ctx;
    /* cm0_systick_init() programs a 10 ms SysTick, and ndv_timer_tick() uses
     * that same unit. Keep the second counter separate from the timer ticks. */
    uint64_t energy_pulse_fraction;
    int energy_commit_pending;
    int energy_appends_pending;
} idis_metering_state_t;

typedef struct {
    nd_pulse_store_storage_t energy_pulse_storage;
    nd_eeprom_block_t energy_eeprom_block;
    nd_flash_block_t energy_flash_block;
    /* Converted from the infra driver port; the engine port type stays
     * component-owned and the infra driver never includes it. */
    nd_block_ops_t energy_flash_ops;
    nd_block_ops_t energy_eeprom_ops;
    uint32_t last_save;
    nd_idis_board_state_t board;
    nd_brownout_delta_t brownout_delta;
    /* Snapshot handed to the async EEPROM state machine; live pulse counting
     * keeps mutating brownout_delta while the page write is in flight. */
    nd_brownout_delta_t brownout_commit;
    nd_eeprom_async_storage_t brownout_storage;
    nd_eeprom_async_t *brownout_op;
    nd_eeprom_t *brownout_dev;
    uint32_t brownout_generation;
    /* Non-power-off periodic event log goes through the static store queue;
     * the image is the exact blobstore payload + CRC tail. */
    nd_store_queue_storage_t store_queue_storage;
    nd_store_queue_t *store_queue;
    nd_eeprom_async_storage_t store_queue_async;
    nd_eeprom_async_t *store_queue_op;
    uint8_t event_log_image[sizeof(nd_idis_event_record_t) + 2u];
    uint16_t event_log_generation;
} idis_storage_state_t;

typedef enum {
    ND_RELAY_FEEDBACK_IDLE = 0,
    ND_RELAY_FEEDBACK_WAIT
} nd_relay_feedback_state_t;

typedef struct {
    uint32_t last_second;
    int cover_open;
    int key_down;
    int backlight;
    int relay_connected;
    nd_relay_feedback_state_t relay_feedback;
    uint8_t relay_feedback_seconds;
    int battery_low;
    /* A power-loss critical save waits for the 128 B async delta commit so
     * the shared EEPROM bus has a single owner. */
    uint8_t critical_save_deferred;
    /* Set when EVT_BROWNOUT was posted and cleared by brownout_capture();
     * while set, no deferred critical save may run before the event handler. */
    uint8_t brownout_event_pending;
    volatile uint32_t systick_ticks;
    uint8_t freertos_save_item;
    volatile uint8_t freertos_critical_pending;
    nd_app_core_t core;
} idis_power_state_t;

typedef struct {
    idis_comm_state_t comm;
    idis_metering_state_t metering;
    idis_storage_state_t storage;
    idis_power_state_t power;
} idis_root_state_t;

extern idis_root_state_t g_idis_storage_state;

static inline idis_comm_state_t *idis_comm(void)
{
    return &g_idis_storage_state.comm;
}

static inline idis_metering_state_t *idis_metering(void)
{
    return &g_idis_storage_state.metering;
}

static inline idis_storage_state_t *idis_storage(void)
{
    return &g_idis_storage_state.storage;
}

static inline idis_power_state_t *idis_power(void)
{
    return &g_idis_storage_state.power;
}

/* Cross-unit composition steps. The orchestration lives in wiring_power.c. */
int maintenance_release(void *ctx, uint32_t confirmation);
nd_crypto_port_t *idis_board_crypto(void);
int clock_read(void *ctx, nd_dlms_datetime_t *now);
int clock_write(void *ctx, const nd_dlms_datetime_t *now);
void rtc_init(void);
nd_datetime_t datetime_from_dlms(const nd_dlms_datetime_t *now);
void profile_watchdog_feed(void *ctx);
int energy_pulse_store_init(void);
void idis_store_queue_cancel_all(void);
void idis_store_queue_abort_active(void);
int load_persisted(void);
int save_energy_book(void *ctx);
void set_product_identity(void);
int init_objects(nd_idis_calibration_status_t calibration);
void poll_gpio(void);
void poll_adc(void);
void accumulate_energy(void);
void accumulate_demand(void);
int brownout_seed(void);
int brownout_capture(void);
void brownout_step(void);
void request_critical_save(void);
void request_periodic_save(void);
int default_critical_save(void);
void default_periodic_save(void);
void on_second(uint32_t seconds);

#endif
