#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"

/* Shared by the COSEM classes and the port, so one definition per image. */
const nd_obis_t ND_OBIS_ACTIVITY_CALENDARS[4] = {
    ND_OBIS_INIT(ND_OBIS_ACTIVITY_CALENDAR), ND_OBIS_INIT(ND_OBIS_ACTIVITY_CALENDAR_1),
    ND_OBIS_INIT(ND_OBIS_ACTIVITY_CALENDAR_2), ND_OBIS_INIT(ND_OBIS_ACTIVITY_CALENDAR_3),
};

const nd_obis_t ND_OBIS_SPECIAL_DAYS_TABLES[4] = {
    ND_OBIS_INIT(ND_OBIS_SPECIAL_DAYS), ND_OBIS_INIT(ND_OBIS_SPECIAL_DAYS_1),
    ND_OBIS_INIT(ND_OBIS_SPECIAL_DAYS_2), ND_OBIS_INIT(ND_OBIS_SPECIAL_DAYS_3),
};

int nd_obis_eq(const nd_obis_t *left, const nd_obis_t *right)
{
    return left->a == right->a && left->b == right->b && left->c == right->c
        && left->d == right->d && left->e == right->e && left->f == right->f;
}
