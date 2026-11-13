#include <stdint.h>
#include <string.h>

#include "components/protocol/dlms/include/nd_cosem_port.h"
#include "board_ports.h"
#include "infra/boards/stategrid_single_phase/board_io.h"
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
static nd_cosem_port_t port;
static volatile uint32_t systick_ms;
static uint64_t energy_pulse_fraction;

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

static void app_init(void)
{
    nd_clock_port_t clock_port = {.ctx = NULL, .read = clock_read};
    nd_measurement_port_t measurement = {.ctx = NULL,
                                         .read = board_measurement_read};

    memset(&objects, 0, sizeof(objects));
    board_store_init();
    board_measurement_init();

    nd_idis_clock_init(&objects.clock, &clock_port);
    nd_energy_set_init(&objects.energy, 2000);
    objects.reg.clock = &objects.clock;
    objects.reg.energy = &objects.energy;
    objects.reg.measurement = &measurement;
    (void)nd_idis_energy_load(&objects.energy, board_store_port(), 4096);

    nd_cosem_port_t local_port = {
        .ctx = &objects,
        .get = nd_cosem_port_get,
        .set = nd_cosem_port_set,
        .action = nd_cosem_port_action,
    };
    port = local_port;

    nd_idis_profile_config_t config = {
        .ln = ND_OBIS_BILLING_PROFILE,
        .store = board_store_port(),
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
    nd_ic_register_activation_init(&objects.activation);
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

        nd_measurement_value_t power;
        if (board_measurement_read(NULL, ND_MEASURE_ACTIVE_POWER, 0, &power)
            == 0) {
            int64_t watts = power.value;
            nd_idis_demand_accumulate(&objects.demand_acc[0], (int32_t)watts);
            uint64_t magnitude =
                (uint64_t)(watts < 0 ? -watts : watts);
            /* 2000 pulses/kWh, one sample per second. */
            energy_pulse_fraction += magnitude * 1000000ULL / 1800ULL;
            uint32_t pulses =
                (uint32_t)(energy_pulse_fraction / 1000000ULL);
            energy_pulse_fraction %= 1000000ULL;
            if (pulses > 0) {
                nd_energy_channel_id_t channel =
                    watts < 0 ? ND_ENERGY_CHANNEL_ACTIVE_EXPORT
                              : ND_ENERGY_CHANNEL_ACTIVE_IMPORT;
                (void)nd_energy_set_add_pulses(
                    &objects.energy, channel,
                    nd_ic_register_activation_tariff(&objects.activation),
                    pulses);
            }
        }

        if (seconds % 60u == 0u) {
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
            (void)nd_idis_profiles_on_second(&objects.profiles, &port, 16,
                                             &clock);
            (void)nd_idis_energy_save(&objects.energy, board_store_port(),
                                      4096);
        }
    }
}
