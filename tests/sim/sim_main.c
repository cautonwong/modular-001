#include "sim.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "nidavellir.h"
#include "resource_tool.h"
#include "infra/kernel/resource_blocks.h"
#include "targets/stategrid_meter/dl698_parameter_adapter.h"
#include "targets/stategrid_meter/platform_adapter.h"
#include "targets/stategrid_meter/backlight_adapter.h"
#include "targets/stategrid_meter/relay_status_adapter.h"
#include "targets/stategrid_meter/metering_input_adapter.h"
#include "targets/stategrid_meter/runtime_adapter.h"
#include "targets/stategrid_meter/timer_adapter.h"

#ifndef MAP_32BIT
#define MAP_32BIT 0
#endif

#define SIM_ARENA_SIZE (24u * 1024u)
#define SIM_RESOURCE_BLOCK_SIZE (2u * 1024u)

extern int baremetal_instance_entry_main(struct instance_t *instance, int argc,
                                         char **argv);

static void *sim_arena_map(size_t size)
{
    void *arena = mmap(NULL, size, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);

    if (arena == MAP_FAILED) {
        return NULL;
    }
    if ((uintptr_t)arena > UINT32_MAX) {
        fprintf(stderr,
                "firmware_sim: arena at %p does not fit the firmware's 32-bit "
                "resource addresses\n",
                arena);
        munmap(arena, size);
        return NULL;
    }
    return arena;
}

static void sim_arena_unmap(void *arena, size_t size)
{
    if (arena != NULL) {
        munmap(arena, size);
    }
}

static void usage(const char *program)
{
    printf("usage: %s [--cycles N] [--eeprom PATH] [--flash PATH] "
           "[--trace PATH] [--verbose]\n",
           program);
}

static int parse_args(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--cycles") == 0 && i + 1 < argc) {
            g_sim.cycles = (unsigned)strtoul(argv[++i], NULL, 0);
            if (g_sim.cycles == 0) {
                g_sim.cycles = 1;
            }
        } else if (strcmp(argv[i], "--eeprom") == 0 && i + 1 < argc) {
            g_sim.eeprom_path = argv[++i];
        } else if (strcmp(argv[i], "--flash") == 0 && i + 1 < argc) {
            g_sim.flash_path = argv[++i];
        } else if (strcmp(argv[i], "--trace") == 0 && i + 1 < argc) {
            g_sim.trace_path = argv[++i];
        } else if (strcmp(argv[i], "--verbose") == 0) {
            g_sim.verbose = 1;
        } else if (strcmp(argv[i], "--help") == 0) {
            usage(argv[0]);
            exit(0);
        } else {
            fprintf(stderr, "firmware_sim: unknown argument %s\n", argv[i]);
            usage(argv[0]);
            return -1;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    struct instance_t *instance;
    void *arena;

    if (parse_args(argc, argv) != 0) {
        return 2;
    }
    sim_trace_open();

    if (sim_devices_init() != 0) {
        sim_trace_close();
        return 2;
    }

    arena = sim_arena_map(SIM_ARENA_SIZE);
    if (arena == NULL) {
        fprintf(stderr, "firmware_sim: cannot map the 24 KiB low arena\n");
        sim_devices_close();
        sim_trace_close();
        return 2;
    }

    instance = create_instance(RES_DEV_RAM, (uint32_t)(uintptr_t)arena,
                               SIM_ARENA_SIZE, SIM_RESOURCE_BLOCK_SIZE,
                               resource_block_name);
    if (instance == NULL) {
        fprintf(stderr, "firmware_sim: create_instance failed\n");
        sim_arena_unmap(arena, SIM_ARENA_SIZE);
        sim_devices_close();
        sim_trace_close();
        return 2;
    }

    /* A fixed, plausible initial time. read_mcu_rtc() is a no-op in the
     * simulation, so Rtc_Prossecc advances this value one second per cycle. */
    memset(&instance->time, 0, sizeof(instance->time));
    instance->time.tm_year = 2021 - 1900;
    instance->time.tm_mon = 3;
    instance->time.tm_mday = 30;
    instance->time.tm_hour = 23;
    instance->time.tm_min = 59;
    instance->time.tm_sec = 50;

    dl698_parameter_bind(instance);
    stategrid_platform_bind(instance);
    stategrid_backlight_bind();
    stategrid_relay_status_bind();
    stategrid_metering_input_bind();
    stategrid_runtime_bind();
    stategrid_timer_bind();

    sim_trace_printf("[sim] boot arena=%p instance=%p cycles=%u eeprom=%s "
                     "flash=%s",
                     arena, (void *)instance, g_sim.cycles, g_sim.eeprom_path,
                     g_sim.flash_path);

    (void)baremetal_instance_entry_main(instance, 0, NULL);

    sim_trace_printf("[sim] done cycles=%u", g_sim.cycles);
    sim_devices_close();
    sim_trace_close();
    sim_arena_unmap(arena, SIM_ARENA_SIZE);
    return 0;
}
