#include "unity.h"

#include <string.h>

#include "components/profiles/idis_pack3/cosem/classes/nd_ic_clock.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_dlms.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_objects.h"
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"

static nd_dlms_datetime_t now = {
    .year = 2026, .month = 12, .day = 4, .hour = 1, .minute = 2, .second = 3,
    .status = 0,
};

static int clock_read(void *ctx, nd_dlms_datetime_t *value)
{
    (void)ctx;
    *value = now;
    return 0;
}

static int clock_write(void *ctx, const nd_dlms_datetime_t *value)
{
    (void)ctx;
    now = *value;
    return 0;
}

static nd_idis_objects_t objects;
static nd_clock_port_t clock_port;
static nd_idis_dlms_t dlms;

void setUp(void)
{
    memset(&objects, 0, sizeof(objects));
    clock_port = (nd_clock_port_t){
        .ctx = NULL,
        .read = clock_read,
        .write = clock_write,
    };
    nd_idis_clock_init(&objects.clock, &clock_port);
    nd_idis_dlms_init(&dlms, &objects);
}

void tearDown(void)
{
}

static void test_self_check_reaches_the_cosem_clock(void)
{
    TEST_ASSERT_EQUAL_INT(0, nd_idis_dlms_self_check(&dlms, 16));
}

static void test_unassociated_request_is_denied(void)
{
    uint8_t buffer[16];
    nd_axdr_writer_t writer;

    nd_axdr_writer_init(&writer, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(
        ND_ERR_ACCESS_DENIED,
        nd_idis_dlms_get(&dlms, 1u, 16, 8, &ND_OBIS_CLOCK, 1, NULL,
                         &writer));
}

static void test_invalid_aarq_is_rejected(void)
{
    static const uint8_t garbage[] = {0x60, 0x00};

    TEST_ASSERT_EQUAL_INT(ND_ERR_ACCESS_DENIED,
                          nd_idis_dlms_aarq(&dlms, garbage,
                                            sizeof(garbage), 16));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_self_check_reaches_the_cosem_clock);
    RUN_TEST(test_unassociated_request_is_denied);
    RUN_TEST(test_invalid_aarq_is_rejected);
    return UNITY_END();
}
