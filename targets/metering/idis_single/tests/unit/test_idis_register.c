#include "unity.h"

#include <string.h>

#include "components/protocol/dlms/include/nd_dlms_server.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_register.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_classes.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_port.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_objects.h"
#include "domains/metering/energy_set.h"
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
#include "components/profiles/idis_pack3/mapper_idis/generated/nd_idis_obis_table.h"

void setUp(void) {}
void tearDown(void) {}

static int fake_measurement(void *ctx, nd_measure_quantity_t quantity,
                            uint8_t phase, nd_measurement_value_t *out)
{
    (void)ctx;
    int64_t value = 0;
    int8_t scaler = -1;
    nd_measurement_unit_t unit = ND_MEASUREMENT_UNIT_VOLT;
    if (quantity == ND_MEASURE_VOLTAGE) {
        value = 2300 + phase * 10;
    } else if (quantity == ND_MEASURE_CURRENT) {
        value = 100 * phase;
        unit = ND_MEASUREMENT_UNIT_AMPERE;
    } else if (quantity == ND_MEASURE_ACTIVE_POWER) {
        value = 5000;
        unit = ND_MEASUREMENT_UNIT_WATT;
    } else if (quantity == ND_MEASURE_POWER_FACTOR) {
        value = 950;
        scaler = -3;
    } else if (quantity == ND_MEASURE_FREQUENCY) {
        value = 5001;
        scaler = -2;
        unit = ND_MEASUREMENT_UNIT_HERTZ;
    } else if (quantity == ND_MEASURE_ACTIVE_POWER_EXPORT) {
        value = 1200;
        unit = ND_MEASUREMENT_UNIT_WATT;
    } else if (quantity == ND_MEASURE_REACTIVE_POWER_IMPORT
               || quantity == ND_MEASURE_REACTIVE_POWER_EXPORT) {
        value = 2200;
        unit = ND_MEASUREMENT_UNIT_VAR;
    } else if (quantity == ND_MEASURE_APPARENT_POWER_IMPORT
               || quantity == ND_MEASURE_APPARENT_POWER_EXPORT) {
        value = 3200;
        unit = ND_MEASUREMENT_UNIT_VA;
    } else if (quantity == ND_MEASURE_TOTAL_ACTIVE_POWER) {
        value = 6200;
        unit = ND_MEASUREMENT_UNIT_WATT;
    } else if (quantity == ND_MEASURE_ACTIVE_POWER_NET) {
        value = 4200;
        unit = ND_MEASUREMENT_UNIT_WATT;
    } else if (quantity == ND_MEASURE_CURRENT_SUM) {
        value = 600;
        scaler = -2;
        unit = ND_MEASUREMENT_UNIT_AMPERE;
    } else if (quantity == ND_MEASURE_POWER_FACTOR_MIN
               || quantity == ND_MEASURE_POWER_FACTOR_AVG) {
        value = 900;
        scaler = -3;
    }
    *out = (nd_measurement_value_t){.value = value, .scaler = scaler,
                                    .unit = unit, .phase = phase,
                                    .status = 0};
    return 0;
}

static void test_voltage_l1_value_and_scaler(void)
{
    nd_measurement_port_t measurement = {.ctx = NULL, .read = fake_measurement};
    nd_idis_objects_t objects = {.reg = {.measurement = &measurement}};
    void *port = &objects;
    nd_dlms_server_t server = {.port = port};
    uint8_t buffer[8] = {0};
    nd_axdr_writer_t out;

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_dlms_server_get(&server, 16, ND_IC_REGISTER,
                                             &ND_OBIS_VOLTAGE_L1, 2, NULL,
                                             &out));
    TEST_ASSERT_EQUAL_size_t(5, out.len);
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(0x00, buffer[1]);
    TEST_ASSERT_EQUAL_UINT8(0x00, buffer[2]);
    TEST_ASSERT_EQUAL_UINT8(0x09, buffer[3]);
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[4]);

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_dlms_server_get(&server, 16, ND_IC_REGISTER,
                                             &ND_OBIS_VOLTAGE_L1, 3, NULL,
                                             &out));
    TEST_ASSERT_EQUAL_size_t(6, out.len);
    TEST_ASSERT_EQUAL_UINT8(0x02, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(2, buffer[1]);
    TEST_ASSERT_EQUAL_UINT8(0x0F, buffer[2]);
    TEST_ASSERT_EQUAL_UINT8(0xFF, buffer[3]);
    TEST_ASSERT_EQUAL_UINT8(0x16, buffer[4]);
    TEST_ASSERT_EQUAL_UINT8(35, buffer[5]);
}

static void test_phase_and_quantity_mapping(void)
{
    nd_measurement_port_t measurement = {.ctx = NULL,
                                         .read = fake_measurement};
    nd_idis_objects_t objects = {.reg = {.measurement = &measurement}};
    uint8_t buffer[8];
    nd_axdr_writer_t out;

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_VOLTAGE_L2, 2, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_UINT8(0x09, buffer[3]);
    TEST_ASSERT_EQUAL_UINT8(0x10, buffer[4]);

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_CURRENT_L3, 2, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_UINT8(0x01, buffer[3]);
    TEST_ASSERT_EQUAL_UINT8(0x2C, buffer[4]);

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_ACTIVE_POWER_IMPORT, 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(0x13, buffer[3]);
    TEST_ASSERT_EQUAL_UINT8(0x88, buffer[4]);
}

static void test_unknown_register_is_rejected(void)
{
    nd_measurement_port_t measurement = {.ctx = NULL, .read = fake_measurement};
    nd_idis_objects_t objects = {.reg = {.measurement = &measurement}};
    nd_obis_t unknown = {1, 0, 99, 7, 0, 255};
    uint8_t buffer[4];
    nd_axdr_writer_t out;

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_ERR_OBJECT_UNDEFINED,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &unknown, 2, NULL, &out));
}


static void test_energy_register_mapping(void)
{
    nd_measurement_port_t measurement = {.ctx = NULL, .read = fake_measurement};
    nd_energy_set_storage_t energy_storage;
    nd_energy_set_t *energy = nd_energy_set_of(&energy_storage);
    nd_energy_set_init(nd_energy_set_storage_of(energy), 2000);
    TEST_ASSERT_EQUAL_INT(0, nd_energy_set_add_pulses(
                                 energy, ND_ENERGY_CHANNEL_ACTIVE_IMPORT, 1, 4000));
    TEST_ASSERT_EQUAL_INT(0, nd_energy_set_add_pulses(
                                 energy, ND_ENERGY_CHANNEL_ACTIVE_EXPORT, 1, 2000));
    nd_idis_objects_t objects = {
        .reg = {.measurement = &measurement, .energy = energy},
        .energy = energy,
    };
    objects.reg.energy = objects.energy;
    uint8_t buffer[16];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_ACTIVE_ENERGY_IMPORT, 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[0]);
    TEST_ASSERT_EQUAL_UINT32(2, ((uint32_t)buffer[1] << 24)
                                  | ((uint32_t)buffer[2] << 16)
                                  | ((uint32_t)buffer[3] << 8) | buffer[4]);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_ACTIVE_ENERGY_IMPORT, 3,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(0x02, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(0x02, buffer[1]);
    TEST_ASSERT_EQUAL_UINT8(0x0F, buffer[2]);
    TEST_ASSERT_EQUAL_UINT8(0x00, buffer[3]);
    TEST_ASSERT_EQUAL_UINT8(0x16, buffer[4]);
    TEST_ASSERT_EQUAL_UINT8(30, buffer[5]);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_ACTIVE_ENERGY_COMBINED, 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT32(3, ((uint32_t)buffer[1] << 24)
                                  | ((uint32_t)buffer[2] << 16)
                                  | ((uint32_t)buffer[3] << 8) | buffer[4]);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_ACTIVE_ENERGY_NET, 2, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_UINT8(0x05, buffer[0]);
    TEST_ASSERT_EQUAL_UINT32(1, ((uint32_t)buffer[1] << 24)
                                  | ((uint32_t)buffer[2] << 16)
                                  | ((uint32_t)buffer[3] << 8) | buffer[4]);
}


static void test_average_voltage_register(void)
{
    nd_measurement_port_t measurement = {.ctx = NULL, .read = fake_measurement};
    nd_idis_objects_t objects = {0};
    objects.reg.measurement = &measurement;
    objects.reg.average = &objects.average;
    nd_idis_average_init(&objects.average, &measurement);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_average_on_second(&objects.average));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_average_on_second(&objects.average));
    uint8_t buffer[8];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_AVERAGE_VOLTAGE_L1, 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[0]);
    TEST_ASSERT_EQUAL_UINT32(2310, ((uint32_t)buffer[1] << 24)
                                     | ((uint32_t)buffer[2] << 16)
                                     | ((uint32_t)buffer[3] << 8) | buffer[4]);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_AVERAGE_VOLTAGE_L1, 3,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(35, buffer[5]);
}

static void test_directional_power_and_sum_registers(void)
{
    nd_measurement_port_t measurement = {.ctx = NULL, .read = fake_measurement};
    nd_idis_objects_t objects = {.reg = {.measurement = &measurement}};
    uint8_t buffer[8];
    nd_axdr_writer_t out;
    const nd_obis_t *lns[] = {
        &ND_OBIS_ACTIVE_POWER_EXPORT,     &ND_OBIS_REACTIVE_POWER_IMPORT,
        &ND_OBIS_APPARENT_POWER_EXPORT,   &ND_OBIS_ACTIVE_POWER_COMBINED,
        &ND_OBIS_ACTIVE_POWER_NET,        &ND_OBIS_CURRENT_SUM,
        &ND_OBIS_POWER_FACTOR_MIN,        &ND_OBIS_POWER_FACTOR_AVG,
    };
    const uint32_t expected[] = {1200, 2200, 3200, 6200, 4200, 600, 900, 900};
    for (uint8_t index = 0; index < 8; index++) {
        nd_axdr_writer_init(&out, buffer, sizeof(buffer));
        TEST_ASSERT_EQUAL_INT(ND_OK,
                              nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                                lns[index], 2, NULL, &out));
        TEST_ASSERT_EQUAL_UINT8(ND_AXDR_DOUBLE_LONG_UNSIGNED, buffer[0]);
        TEST_ASSERT_EQUAL_UINT32(expected[index],
                                 ((uint32_t)buffer[1] << 24)
                                     | ((uint32_t)buffer[2] << 16)
                                     | ((uint32_t)buffer[3] << 8) | buffer[4]);
    }
}

static void test_measurement_period_register(void)
{
    nd_idis_objects_t objects = {0};
    uint8_t buffer[8];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_MEASUREMENT_PERIOD_3, 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_LONG_UNSIGNED, buffer[0]);
    TEST_ASSERT_EQUAL_UINT16(0, (uint16_t)((buffer[1] << 8) | buffer[2]));

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    nd_axdr_put_tag(&out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
    nd_axdr_put_u32(&out, 300);
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, buffer, out.len);
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_set(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_MEASUREMENT_PERIOD_3, 2,
                                            &in));
    TEST_ASSERT_EQUAL_UINT32(300, objects.reg.measurement_period_3);
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&objects, 16, ND_IC_REGISTER,
                                               &ND_OBIS_MEASUREMENT_PERIOD_3,
                                               1, NULL, NULL));
    TEST_ASSERT_EQUAL_UINT32(0, objects.reg.measurement_period_3);
}

static void test_register_logical_name_and_reset(void)
{
    nd_energy_set_storage_t energy_storage;
    nd_energy_set_t *energy = nd_energy_set_of(&energy_storage);
    nd_energy_set_init(nd_energy_set_storage_of(energy), 2000);
    TEST_ASSERT_EQUAL_INT(0, nd_energy_set_add_pulses(
                                 energy, ND_ENERGY_CHANNEL_ACTIVE_IMPORT, 1,
                                 4000));
    nd_idis_objects_t objects = {.energy = energy};
    objects.reg.energy = objects.energy;
    uint8_t buffer[16];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_ACTIVE_ENERGY_IMPORT, 1,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(0x09, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[1]);
    TEST_ASSERT_EQUAL_UINT8(0x01, buffer[2]);
    TEST_ASSERT_EQUAL_UINT8(0x00, buffer[3]);
    TEST_ASSERT_EQUAL_UINT8(0x01, buffer[4]);
    TEST_ASSERT_EQUAL_UINT8(0x08, buffer[5]);
    TEST_ASSERT_EQUAL_UINT8(0x00, buffer[6]);
    TEST_ASSERT_EQUAL_UINT8(0xFF, buffer[7]);
    uint8_t parameter[2] = {ND_AXDR_INTEGER, 0};
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, parameter, sizeof(parameter));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&objects, 16, ND_IC_REGISTER,
                                               &ND_OBIS_ACTIVE_ENERGY_IMPORT, 1,
                                               &in, NULL));
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_ACTIVE_ENERGY_IMPORT, 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT32(0, ((uint32_t)buffer[1] << 24)
                                  | ((uint32_t)buffer[2] << 16)
                                  | ((uint32_t)buffer[3] << 8) | buffer[4]);
}

static void test_active_mask_selects_tariff(void)
{
    nd_register_activation_t activation;
    nd_ic_register_activation_init(&activation);
    TEST_ASSERT_EQUAL_UINT8(1, nd_ic_register_activation_tariff(&activation));
    activation.energy.length = 1;
    activation.energy.mask[0] = '3';
    TEST_ASSERT_EQUAL_UINT8(3, nd_ic_register_activation_tariff(&activation));
}

static void test_parameter_reset_sets_zero(void)
{
    nd_idis_objects_t objects = {0};
    objects.reg.pq = nd_pq_state_of(&objects.pq);
    nd_pq_config_t pq_config = nd_pq_config_get(nd_pq_state_of(&objects.pq));
    pq_config.voltage_sag = 207;
    nd_pq_config_set(nd_pq_state_of(&objects.pq), &pq_config);
    uint8_t parameter[2] = {ND_AXDR_INTEGER, 0};
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, parameter, sizeof(parameter));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&objects, 16, ND_IC_REGISTER,
                                               &ND_OBIS_PQ_SAG_THRESHOLD, 1,
                                               &in, NULL));
    TEST_ASSERT_EQUAL_INT32(
        0, nd_pq_config_get(nd_pq_state_of(&objects.pq)).voltage_sag);
    uint8_t buffer[8];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_PQ_SAG_THRESHOLD, 2, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_UINT16(0, ((uint16_t)buffer[1] << 8) | buffer[2]);
}


static void test_single_phase_rejects_l2_and_l3(void)
{
    nd_measurement_port_t measurement = {.ctx = NULL, .read = fake_measurement};
    nd_idis_objects_t objects = {
        .reg = {.measurement = &measurement, .phases = 1},
    };
    uint8_t buffer[8];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_VOLTAGE_L1, 1, NULL,
                                            &out));
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_ERR_OBJECT_UNDEFINED,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_VOLTAGE_L2, 1, NULL,
                                            &out));
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_ERR_OBJECT_UNDEFINED,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_VOLTAGE_L3, 1, NULL,
                                            &out));

    nd_idis_average_init(&objects.average, &measurement);
    objects.reg.average = &objects.average;
    (void)nd_idis_average_on_second(&objects.average);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_ERR_OBJECT_UNDEFINED,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_AVERAGE_VOLTAGE_L2, 2,
                                            NULL, &out));

    nd_pq_config_t pq_config = {
        .voltage_sag = 2000,
        .voltage_swell = 2500,
        .frequency_min = 4900,
        .frequency_max = 5100,
        .unbalance_permille = 50,
        .debounce_seconds = 1,
        .phase_count = 1,
    };
    nd_idis_pq_init(nd_pq_state_of(&objects.pq), &pq_config);
    objects.reg.pq = nd_pq_state_of(&objects.pq);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_ERR_OBJECT_UNDEFINED,
                          nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                            &ND_OBIS_PQ_SAG_COUNT[1], 2, NULL,
                                            &out));
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, buffer, 0);
    TEST_ASSERT_EQUAL_INT(ND_ERR_OBJECT_UNDEFINED,
                          nd_cosem_port_action(&objects, 16, ND_IC_REGISTER,
                                               &ND_OBIS_VOLTAGE_L2, 1, &in,
                                               NULL));
}

static int fake_save_energy_ok(void *ctx)
{
    int *calls = ctx;

    (*calls)++;
    return 0;
}

static int fake_save_energy_fails(void *ctx)
{
    (void)ctx;
    return -1;
}

static void test_energy_reset_commits_before_success(void)
{
    nd_energy_set_storage_t energy_storage;
    nd_energy_set_t *energy = nd_energy_set_of(&energy_storage);
    nd_energy_set_init(nd_energy_set_storage_of(energy), 2000);
    TEST_ASSERT_EQUAL_INT(0, nd_energy_set_add_pulses(
                                 energy, ND_ENERGY_CHANNEL_ACTIVE_IMPORT, 1,
                                 4000));
    nd_idis_objects_t objects = {.energy = energy};
    objects.reg.energy = objects.energy;
    int calls = 0;
    objects.reg.save_energy = fake_save_energy_ok;
    objects.reg.save_ctx = &calls;
    uint8_t parameter[2] = {ND_AXDR_INTEGER, 0};
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, parameter, sizeof(parameter));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&objects, 16, ND_IC_REGISTER,
                                               &ND_OBIS_ACTIVE_ENERGY_IMPORT, 1,
                                               &in, NULL));
    TEST_ASSERT_EQUAL_INT(1, calls);
    TEST_ASSERT_EQUAL_INT64(0, nd_energy_set_read_raw(
                                  objects.energy,
                                  ND_ENERGY_CHANNEL_ACTIVE_IMPORT, 1));

    objects.reg.save_energy = fake_save_energy_fails;
    nd_axdr_reader_init(&in, parameter, sizeof(parameter));
    TEST_ASSERT_EQUAL_INT(ND_ERR_OPERATION_NOT_POSSIBLE,
                          nd_cosem_port_action(&objects, 16, ND_IC_REGISTER,
                                               &ND_OBIS_ACTIVE_ENERGY_IMPORT, 1,
                                               &in, NULL));
}

typedef enum {
    PARAM_NONE = 0,
    PARAM_CLOCK_SHIFT,
    PARAM_PQ_SAG,
    PARAM_PQ_SWELL,
    PARAM_PQ_CUT,
    PARAM_PQ_SAG_TIME,
    PARAM_PQ_SWELL_TIME,
    PARAM_PQ_CUT_TIME,
    PARAM_POWER_DURATION,
    PARAM_POWER_THRESHOLD,
    PARAM_MEASUREMENT_PERIOD
} param_kind_t;

#define ND_REG_PARAM_FLAG_WRITABLE 0x01u
#define ND_REG_PARAM_FLAG_RESETTABLE 0x02u
#define ND_REG_PARAM_FLAG_NEEDS_CLOCK 0x04u
#define ND_REG_PARAM_FLAG_NEEDS_PQ 0x08u
#define ND_REG_PARAM_FLAG_NEEDS_POWER 0x10u
#define ND_REG_PARAM_FLAG_MAX_3600 0x20u
#define ND_REG_PARAM_FLAG_MAX_65535 0x40u

typedef struct {
    nd_obis_t ln;
    uint8_t kind;
    int8_t scaler;
    uint8_t unit;
    uint8_t flags;
    uint16_t reset_val;
} nd_reg_param_row_t;

#include "nd_ic_register_params.inc"

typedef enum {
    ND_REG_FAMILY_PQ_STAT = 1,
    ND_REG_FAMILY_AVERAGE = 2,
    ND_REG_FAMILY_MEASUREMENT = 3,
} nd_reg_obj_family_t;

typedef enum {
    ND_PQ_STAT_SAG_COUNT = 0,
    ND_PQ_STAT_SAG_DURATION = 1,
    ND_PQ_STAT_SAG_MAGNITUDE = 2,
    ND_PQ_STAT_SWELL_COUNT = 3,
    ND_PQ_STAT_SWELL_DURATION = 4,
    ND_PQ_STAT_SWELL_MAGNITUDE = 5,
} nd_pq_stat_kind_t;

#define ND_REG_OBJ_FLAG_HAS_UNIT 0x01u

typedef struct {
    nd_obis_t ln;
    uint8_t family;
    uint8_t sub_id;
    uint8_t phase;
    int8_t scaler;
    uint8_t unit;
    uint8_t flags;
} nd_reg_obj_row_t;

#include "nd_ic_register_objects.inc"

static const nd_reg_obj_row_t k_frozen_register_objects[] = {
    { .ln = { 1, 0, 1, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_ACTIVE_POWER, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 2, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_ACTIVE_POWER_EXPORT, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 3, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_REACTIVE_POWER_IMPORT, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 4, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_REACTIVE_POWER_EXPORT, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 9, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_APPARENT_POWER_IMPORT, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 10, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_APPARENT_POWER_EXPORT, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 13, 3, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_POWER_FACTOR_MIN, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 13, 5, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_POWER_FACTOR_AVG, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 13, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_POWER_FACTOR, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 14, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_FREQUENCY, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 15, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_TOTAL_ACTIVE_POWER, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 16, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_ACTIVE_POWER_NET, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 31, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_CURRENT, .phase = 1u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 31, 24, 0, 255 }, .family = ND_REG_FAMILY_AVERAGE, .sub_id = 3, .phase = 1u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 32, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_VOLTAGE, .phase = 1u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 32, 24, 0, 255 }, .family = ND_REG_FAMILY_AVERAGE, .sub_id = 0, .phase = 1u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 32, 32, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SAG_COUNT, .phase = 1u, .scaler = 0, .unit = 255u, .flags = 0 },
    { .ln = { 1, 0, 32, 33, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SAG_DURATION, .phase = 1u, .scaler = 0, .unit = 7u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 32, 34, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SAG_MAGNITUDE, .phase = 1u, .scaler = -1, .unit = 35u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 32, 36, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SWELL_COUNT, .phase = 1u, .scaler = 0, .unit = 255u, .flags = 0 },
    { .ln = { 1, 0, 32, 37, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SWELL_DURATION, .phase = 1u, .scaler = 0, .unit = 7u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 32, 38, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SWELL_MAGNITUDE, .phase = 1u, .scaler = -1, .unit = 35u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 51, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_CURRENT, .phase = 2u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 51, 24, 0, 255 }, .family = ND_REG_FAMILY_AVERAGE, .sub_id = 4, .phase = 2u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 52, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_VOLTAGE, .phase = 2u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 52, 24, 0, 255 }, .family = ND_REG_FAMILY_AVERAGE, .sub_id = 1, .phase = 2u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 52, 32, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SAG_COUNT, .phase = 2u, .scaler = 0, .unit = 255u, .flags = 0 },
    { .ln = { 1, 0, 52, 33, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SAG_DURATION, .phase = 2u, .scaler = 0, .unit = 7u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 52, 34, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SAG_MAGNITUDE, .phase = 2u, .scaler = -1, .unit = 35u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 52, 36, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SWELL_COUNT, .phase = 2u, .scaler = 0, .unit = 255u, .flags = 0 },
    { .ln = { 1, 0, 52, 37, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SWELL_DURATION, .phase = 2u, .scaler = 0, .unit = 7u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 52, 38, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SWELL_MAGNITUDE, .phase = 2u, .scaler = -1, .unit = 35u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 71, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_CURRENT, .phase = 3u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 71, 24, 0, 255 }, .family = ND_REG_FAMILY_AVERAGE, .sub_id = 5, .phase = 3u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 72, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_VOLTAGE, .phase = 3u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 72, 24, 0, 255 }, .family = ND_REG_FAMILY_AVERAGE, .sub_id = 2, .phase = 3u, .scaler = 0, .unit = 0u, .flags = 0 },
    { .ln = { 1, 0, 72, 32, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SAG_COUNT, .phase = 3u, .scaler = 0, .unit = 255u, .flags = 0 },
    { .ln = { 1, 0, 72, 33, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SAG_DURATION, .phase = 3u, .scaler = 0, .unit = 7u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 72, 34, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SAG_MAGNITUDE, .phase = 3u, .scaler = -1, .unit = 35u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 72, 36, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SWELL_COUNT, .phase = 3u, .scaler = 0, .unit = 255u, .flags = 0 },
    { .ln = { 1, 0, 72, 37, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SWELL_DURATION, .phase = 3u, .scaler = 0, .unit = 7u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 72, 38, 0, 255 }, .family = ND_REG_FAMILY_PQ_STAT, .sub_id = ND_PQ_STAT_SWELL_MAGNITUDE, .phase = 3u, .scaler = -1, .unit = 35u, .flags = (ND_REG_OBJ_FLAG_HAS_UNIT) },
    { .ln = { 1, 0, 90, 7, 0, 255 }, .family = ND_REG_FAMILY_MEASUREMENT, .sub_id = ND_MEASURE_CURRENT_SUM, .phase = 0u, .scaler = 0, .unit = 0u, .flags = 0 },
};

static const nd_reg_param_row_t k_frozen_register_params[] = {
    { .ln = { 0, 0, 96, 7, 19, 255 }, .kind = PARAM_POWER_DURATION, .scaler = 0, .unit = 7u, .flags = (ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_POWER), .reset_val = 0u },
    { .ln = { 0, 0, 96, 7, 20, 255 }, .kind = PARAM_POWER_THRESHOLD, .scaler = 0, .unit = 7u, .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_POWER), .reset_val = 0u },
    { .ln = { 1, 0, 0, 8, 2, 255 }, .kind = PARAM_MEASUREMENT_PERIOD, .scaler = 0, .unit = 7u, .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE), .reset_val = 0u },
    { .ln = { 1, 0, 0, 9, 11, 255 }, .kind = PARAM_CLOCK_SHIFT, .scaler = 0, .unit = 7u, .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_CLOCK | ND_REG_PARAM_FLAG_MAX_3600), .reset_val = 60u },
    { .ln = { 1, 0, 12, 31, 0, 255 }, .kind = PARAM_PQ_SAG, .scaler = -1, .unit = 35u, .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_65535), .reset_val = 0u },
    { .ln = { 1, 0, 12, 35, 0, 255 }, .kind = PARAM_PQ_SWELL, .scaler = -1, .unit = 35u, .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_65535), .reset_val = 0u },
    { .ln = { 1, 0, 12, 39, 0, 255 }, .kind = PARAM_PQ_CUT, .scaler = -1, .unit = 35u, .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_65535), .reset_val = 0u },
    { .ln = { 1, 0, 12, 43, 0, 255 }, .kind = PARAM_PQ_SAG_TIME, .scaler = 0, .unit = 7u, .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_3600), .reset_val = 0u },
    { .ln = { 1, 0, 12, 44, 0, 255 }, .kind = PARAM_PQ_SWELL_TIME, .scaler = 0, .unit = 7u, .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_3600), .reset_val = 0u },
    { .ln = { 1, 0, 12, 45, 0, 255 }, .kind = PARAM_PQ_CUT_TIME, .scaler = 0, .unit = 7u, .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_3600), .reset_val = 0u },
};

static int reg_obis_in_canonical_table(const nd_obis_t *ln)
{
    uint8_t raw[6];
    for (size_t i = 0; i < 6u; i++) {
        raw[i] = ((const uint8_t *)ln)[i];
    }
    return nd_idis_obis_supported(raw);
}

static void test_generated_register_param_table_matches_frozen_golden(void)
{
    TEST_ASSERT_EQUAL_UINT32(10u, ND_IDIS_REG_PARAM_COUNT);
    TEST_ASSERT_EQUAL_UINT32(10u,
                             sizeof(k_frozen_register_params)
                                 / sizeof(k_frozen_register_params[0]));
    for (uint32_t i = 0; i < ND_IDIS_REG_PARAM_COUNT; i++) {
        const nd_reg_param_row_t *actual = &nd_reg_param_rows[i];
        const nd_reg_param_row_t *frozen = &k_frozen_register_params[i];
        TEST_ASSERT_EQUAL_UINT8_ARRAY((const uint8_t *)&frozen->ln,
                                       (const uint8_t *)&actual->ln, 6);
        TEST_ASSERT_EQUAL_UINT8(frozen->kind, actual->kind);
        TEST_ASSERT_EQUAL_INT8(frozen->scaler, actual->scaler);
        TEST_ASSERT_EQUAL_UINT8(frozen->unit, actual->unit);
        TEST_ASSERT_EQUAL_UINT8(frozen->flags, actual->flags);
        TEST_ASSERT_EQUAL_UINT16(frozen->reset_val, actual->reset_val);
        TEST_ASSERT_TRUE(reg_obis_in_canonical_table(&actual->ln));
    }
    nd_idis_objects_t objects = {0};
    uint8_t buffer[16];
    nd_axdr_writer_t out;
    for (uint32_t i = 0; i < ND_IDIS_REG_PARAM_COUNT; i++) {
        nd_axdr_writer_init(&out, buffer, sizeof(buffer));
        TEST_ASSERT_EQUAL_INT(ND_OK,
                              nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                                                &nd_reg_param_rows[i].ln, 1,
                                                NULL, &out));
    }
}

static void test_generated_register_object_table_matches_frozen_golden(void)
{
    TEST_ASSERT_EQUAL_UINT32(43u, ND_IDIS_REG_OBJ_COUNT);
    TEST_ASSERT_EQUAL_UINT32(43u,
                             sizeof(k_frozen_register_objects)
                                 / sizeof(k_frozen_register_objects[0]));
    for (uint32_t i = 0; i < ND_IDIS_REG_OBJ_COUNT; i++) {
        const nd_reg_obj_row_t *actual = &nd_reg_obj_rows[i];
        const nd_reg_obj_row_t *frozen = &k_frozen_register_objects[i];
        TEST_ASSERT_EQUAL_UINT8_ARRAY((const uint8_t *)&frozen->ln,
                                       (const uint8_t *)&actual->ln, 6);
        TEST_ASSERT_EQUAL_UINT8(frozen->family, actual->family);
        TEST_ASSERT_EQUAL_UINT8(frozen->sub_id, actual->sub_id);
        TEST_ASSERT_EQUAL_UINT8(frozen->phase, actual->phase);
        TEST_ASSERT_EQUAL_INT8(frozen->scaler, actual->scaler);
        TEST_ASSERT_EQUAL_UINT8(frozen->unit, actual->unit);
        TEST_ASSERT_EQUAL_UINT8(frozen->flags, actual->flags);
        TEST_ASSERT_TRUE(reg_obis_in_canonical_table(&actual->ln));
        for (uint32_t j = 0; j < ND_IDIS_REG_PARAM_COUNT; j++) {
            TEST_ASSERT_FALSE(memcmp(&actual->ln, &nd_reg_param_rows[j].ln,
                                     sizeof(nd_obis_t))
                              == 0);
        }
    }
}

static void test_generated_register_tables_hold_invariants(void)
{
    uint16_t kinds = 0u;

    TEST_ASSERT_TRUE(ND_IDIS_REG_PARAM_COUNT > 0u);
    TEST_ASSERT_TRUE(ND_IDIS_REG_PARAM_COUNT <= 255u);
    TEST_ASSERT_TRUE(ND_IDIS_REG_OBJ_COUNT > 0u);
    TEST_ASSERT_TRUE(ND_IDIS_REG_OBJ_COUNT <= 255u);
    for (uint32_t i = 0; i < ND_IDIS_REG_PARAM_COUNT; i++) {
        const nd_reg_param_row_t *row = &nd_reg_param_rows[i];
        TEST_ASSERT_TRUE(row->kind >= 1u && row->kind <= 10u);
        TEST_ASSERT_EQUAL_UINT16(0u, kinds & (uint16_t)(1u << row->kind));
        kinds = (uint16_t)(kinds | (uint16_t)(1u << row->kind));
        TEST_ASSERT_TRUE(row->flags != 0u);
        TEST_ASSERT_EQUAL_UINT8(0u,
                                (uint8_t)(row->flags
                                          & (uint8_t)~0x7Fu));
        TEST_ASSERT_FALSE((row->flags & 0x20u) && (row->flags & 0x40u));
        if (i > 0u) {
            TEST_ASSERT_TRUE(memcmp(&nd_reg_param_rows[i - 1u].ln,
                                    &row->ln, sizeof(nd_obis_t)) < 0);
        }
    }
    for (uint32_t i = 0; i < ND_IDIS_REG_OBJ_COUNT; i++) {
        const nd_reg_obj_row_t *row = &nd_reg_obj_rows[i];
        if (i > 0u) {
            TEST_ASSERT_TRUE(memcmp(&nd_reg_obj_rows[i - 1u].ln,
                                    &row->ln, sizeof(nd_obis_t)) < 0);
        }
        TEST_ASSERT_TRUE(row->family >= ND_REG_FAMILY_PQ_STAT
                         && row->family <= ND_REG_FAMILY_MEASUREMENT);
        TEST_ASSERT_EQUAL_UINT8(0u,
                                (uint8_t)(row->flags & ~ND_REG_OBJ_FLAG_HAS_UNIT));
        if (row->family == ND_REG_FAMILY_PQ_STAT) {
            TEST_ASSERT_TRUE(row->sub_id <= 5u);
            TEST_ASSERT_TRUE(row->phase >= 1u && row->phase <= 3u);
            TEST_ASSERT_EQUAL_UINT8(
                (row->flags & ND_REG_OBJ_FLAG_HAS_UNIT) != 0u,
                row->unit != 0xFFu);
        } else if (row->family == ND_REG_FAMILY_AVERAGE) {
            TEST_ASSERT_TRUE(row->sub_id <= 5u);
            TEST_ASSERT_TRUE(row->phase >= 1u && row->phase <= 3u);
            TEST_ASSERT_EQUAL_UINT8(0u, row->flags);
            TEST_ASSERT_EQUAL_INT8(0, row->scaler);
            TEST_ASSERT_EQUAL_UINT8(0u, row->unit);
        } else {
            TEST_ASSERT_TRUE(row->sub_id <= 16u);
            TEST_ASSERT_TRUE(row->phase <= 3u);
            TEST_ASSERT_EQUAL_UINT8(0u, row->flags);
            TEST_ASSERT_EQUAL_INT8(0, row->scaler);
            TEST_ASSERT_EQUAL_UINT8(0u, row->unit);
        }
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_voltage_l1_value_and_scaler);
    RUN_TEST(test_phase_and_quantity_mapping);
    RUN_TEST(test_unknown_register_is_rejected);
    RUN_TEST(test_energy_register_mapping);
    RUN_TEST(test_average_voltage_register);
    RUN_TEST(test_directional_power_and_sum_registers);
    RUN_TEST(test_measurement_period_register);
    RUN_TEST(test_register_logical_name_and_reset);
    RUN_TEST(test_parameter_reset_sets_zero);
    RUN_TEST(test_active_mask_selects_tariff);
    RUN_TEST(test_single_phase_rejects_l2_and_l3);
    RUN_TEST(test_energy_reset_commits_before_success);
    RUN_TEST(test_generated_register_param_table_matches_frozen_golden);
    RUN_TEST(test_generated_register_object_table_matches_frozen_golden);
    RUN_TEST(test_generated_register_tables_hold_invariants);
    return UNITY_END();
}
