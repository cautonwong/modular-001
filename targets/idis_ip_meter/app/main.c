#include <stdint.h>
#include <string.h>

#include "components/protocol/dlms/include/nd_cosem_port.h"
#include "infra/boards/stategrid_single_phase/board_io.h"
#include "infra/memory/byte_store.h"
#include "targets/idis_ip_meter/cosem/classes/nd_ic_clock.h"
#include "targets/idis_ip_meter/cosem/classes/nd_ic_script_table.h"
#include "targets/idis_ip_meter/cosem/nd_cosem_classes.h"
#include "targets/idis_ip_meter/cosem/nd_cosem_port.h"
#include "targets/idis_ip_meter/cosem/nd_idis_objects.h"
#include "targets/idis_ip_meter/cosem/nd_idis_profile.h"
#include "targets/idis_ip_meter/cosem/nd_idis_profiles.h"
#include "targets/idis_ip_meter/cosem/nd_idis_scheduler.h"
#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

extern void mcu_init(void *init_type);
extern void cm0_systick_init(uint8_t cmd);

static nd_idis_objects_t objects;
static nd_byte_store_t profile_store;
static uint8_t profile_memory[16384];
static volatile uint32_t systick_ms;

void SysTick_Handler(void)
{
    systick_ms++;
}

static uint32_t uptime_seconds(void)
{
    return systick_ms / 1000u;
}

static int clock_read(void *ctx, nd_dlms_datetime_t *now)
{
    (void)ctx;
    uint32_t seconds = uptime_seconds();
    *now = (nd_dlms_datetime_t){
        .year = 2026,
        .month = 1,
        .day = 1,
        .hour = (uint8_t)(seconds / 3600u),
        .minute = (uint8_t)((seconds / 60u) % 60u),
        .second = (uint8_t)(seconds % 60u),
    };
    return 0;
}

static int measurement_read(void *ctx, nd_measure_quantity_t quantity,
                            uint8_t phase, nd_measurement_value_t *out)
{
    (void)ctx;
    int64_t value = 2300 + phase * 10;
    int8_t scaler = -1;
    if (quantity == ND_MEASURE_CURRENT) {
        value = 100 * phase;
        scaler = -2;
    } else if (quantity == ND_MEASURE_ACTIVE_POWER
               || quantity == ND_MEASURE_TOTAL_ACTIVE_POWER) {
        value = 5000;
        scaler = 0;
    }
    *out = (nd_measurement_value_t){
        .value = value,
        .scaler = scaler,
        .unit = ND_MEASUREMENT_UNIT_VOLT,
        .phase = phase,
    };
    return 0;
}

static void app_init(void)
{
    nd_clock_port_t clock_port = {.ctx = NULL, .read = clock_read};
    nd_measurement_port_t measurement = {.ctx = NULL, .read = measurement_read};

    memset(&objects, 0, sizeof(objects));
    nd_byte_store_init(&profile_store, profile_memory, sizeof(profile_memory));

    nd_idis_clock_init(&objects.clock, &clock_port);
    nd_energy_set_init(&objects.energy, 2000);
    objects.reg.clock = &objects.clock;
    objects.reg.energy = &objects.energy;
    objects.reg.measurement = &measurement;

    nd_cosem_port_t port = {
        .ctx = &objects,
        .get = nd_cosem_port_get,
        .set = nd_cosem_port_set,
        .action = nd_cosem_port_action,
    };

    nd_idis_profile_config_t config = {
        .ln = ND_OBIS_BILLING_PROFILE,
        .store = nd_byte_store_port(&profile_store),
        .base_offset = 0,
        .capacity = 4,
        .slot_size = 128,
        .clock = &clock_port,
        .capture_count = 2,
        .capture_period = 60,
    };
    config.captures[0] = (nd_capture_object_t){ND_IC_CLOCK, ND_OBIS_CLOCK, 2, 0};
    config.captures[1] =
        (nd_capture_object_t){ND_IC_REGISTER, ND_OBIS_ACTIVE_ENERGY_IMPORT, 2,
                              0};
    (void)nd_idis_profiles_init(&objects.profiles, &config, 1);
    nd_idis_profiles_bind_port(&objects.profiles, &port);

    nd_idis_script_init(&objects.scripts);
    nd_idis_script_bind_port(&objects.scripts, &port);
    nd_idis_scheduler_init(&objects.scheduler);
    nd_idis_single_action_init(&objects.single_action);
    nd_idis_monitors_init(&objects.monitors);
    nd_idis_limiter_init(&objects.limiter);
    nd_idis_image_init(&objects.image);
    nd_idis_setup_init(&objects.setup);
    nd_idis_association_init(&objects.association);
}

int main(void)
{
    mcu_init(NULL);
    cm0_systick_init(1);
    __asm volatile("cpsie i" ::: "memory");

    nd_board_relay_led_set(1);
    app_init();

    uint32_t last_second = 0;
    while (1) {
        uint32_t seconds = uptime_seconds();
        if (seconds == last_second) {
            continue;
        }
        last_second = seconds;

        (void)nd_energy_set_add_pulses(&objects.energy,
                                       ND_ENERGY_CHANNEL_ACTIVE_IMPORT, 1, 1);
        if (seconds % 60u == 0u) {
            nd_idis_profile_state_t *billing = nd_idis_profiles_find(
                &objects.profiles, &ND_OBIS_BILLING_PROFILE);
            nd_dlms_datetime_t now;
            clock_read(NULL, &now);
            nd_clock_value_t clock = {
                .time = {.year = now.year,
                         .month = now.month,
                         .day = now.day,
                         .hour = now.hour,
                         .minute = now.minute,
                         .second = now.second},
            };
            if (billing != NULL) {
                (void)nd_idis_profile_capture(billing,
                                              billing->port, 16, &clock);
            }
        }
    }
}
