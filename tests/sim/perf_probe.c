/* Deterministic performance probes for the host firmware simulation.
 *
 * The counters are exact integers: EEPROM bus reads, parameter-table probe
 * iterations and main-loop passes. The CRC guardrail takes the median of five
 * 100,000-frame runs. Compiled with -O2 by tests/CMakeLists.txt; the target
 * firmware does not carry this file or the ND_PERF_PROBE hooks. */
#include "sim.h"

#include "components/protocol/dl698/nd698_frame.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"

#include <stdio.h>
#include <time.h>

#define PERF_ID_CAPACITY 4096u
#define PERF_CRC_FRAMES 100000
#define PERF_CRC_RUNS 5

static unsigned long long eeprom_reads;
static unsigned long long param_probes;
static unsigned long long passes;
static unsigned long long probe_sink;

uint16_t nd_perf_parameter_ids(uint16_t *ids, uint16_t capacity);

void nd_perf_param_probe(void)
{
    param_probes++;
}

void perf_probe_eeprom_read(void)
{
    eeprom_reads++;
}

void perf_probe_pass(void)
{
    passes++;
}

static double seconds_between(const struct timespec *start,
                              const struct timespec *end)
{
    return (double)(end->tv_sec - start->tv_sec)
           + (double)(end->tv_nsec - start->tv_nsec) / 1.0e9;
}

static double crc_ns_per_128b(void)
{
    uint8_t frame[128];
    double runs[PERF_CRC_RUNS];
    int run;
    unsigned index;

    for (index = 0; index < sizeof(frame); index++) {
        frame[index] = (uint8_t)(index * 37u + 1u);
    }
    for (run = 0; run < PERF_CRC_RUNS; run++) {
        struct timespec start, end;
        uint16_t crc = 0;
        int frame_index;

        clock_gettime(CLOCK_MONOTONIC, &start);
        for (frame_index = 0; frame_index < PERF_CRC_FRAMES; frame_index++) {
            for (index = 0; index < sizeof(frame); index++) {
                crc = nd698_crc16(crc, frame[index]);
            }
        }
        clock_gettime(CLOCK_MONOTONIC, &end);
        probe_sink += crc;
        runs[run] = seconds_between(&start, &end) * 1.0e9 / PERF_CRC_FRAMES;
    }
    for (run = 0; run < PERF_CRC_RUNS; run++) {
        for (int other = run + 1; other < PERF_CRC_RUNS; other++) {
            if (runs[other] < runs[run]) {
                double swap = runs[run];
                runs[run] = runs[other];
                runs[other] = swap;
            }
        }
    }
    return runs[PERF_CRC_RUNS / 2];
}

void perf_probe_write(const char *path, stategrid_context_t *instance)
{
    static uint16_t ids[PERF_ID_CAPACITY];
    uint16_t id_count = nd_perf_parameter_ids(ids, PERF_ID_CAPACITY);
    unsigned long long probes_before = param_probes;
    unsigned long long probes_total;
    double probes_avg = 0.0;
    double crc_ns;
    FILE *handle;

    for (uint16_t index = 0; index < id_count; index++) {
        uint32_t addr = 0;
        uint32_t size = 0;
        uint32_t offset = 0;
        (void)supply_parameter_info(instance, ids[index], &addr, &size,
                                    &offset);
    }
    probes_total = param_probes - probes_before;
    if (id_count != 0u) {
        probes_avg = (double)probes_total / (double)id_count;
    }
    crc_ns = crc_ns_per_128b();
    handle = fopen(path, "w");
    if (handle == NULL) {
        fprintf(stderr, "firmware_sim: cannot write %s\n", path);
        return;
    }
    fprintf(handle,
            "{\"eeprom_reads\": %llu, \"passes\": %llu, "
            "\"sg_report_eeprom_reads_per_pass\": %.6f, "
            "\"param_probes_total\": %llu, \"param_ids\": %u, "
            "\"sg_param_lookup_probes_avg\": %.6f, "
            "\"dl698_crc16_ns_per_128b\": %.3f, "
            "\"firmware_sim_pass_count\": %llu, \"probe_sink\": %llu}\n",
            eeprom_reads, passes,
            passes != 0u ? (double)eeprom_reads / (double)passes : 0.0,
            probes_total, id_count, probes_avg, crc_ns, passes, probe_sink);
    fclose(handle);
}
