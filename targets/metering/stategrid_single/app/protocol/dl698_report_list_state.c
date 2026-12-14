#include "targets/metering/stategrid_single/app/protocol/dl698_report_list_state.h"

#include <stddef.h>

int nd_report_list_find(const nd_dl698_report_list_t *list, uint32_t oad)
{
    uint8_t i;

    if (list == NULL) {
        return -1;
    }
    for (i = 0; i < list->count; i++) {
        if (list->oad[i] == oad) {
            return i;
        }
    }
    return -1;
}

int nd_report_list_remove_at(nd_dl698_report_list_t *list, uint8_t index)
{
    uint8_t i;

    if ((list == NULL) || (index >= list->count)) {
        return 0;
    }
    for (i = index; i + 1 < list->count; i++) {
        list->oad[i] = list->oad[i + 1];
    }
    list->count--;
    return 1;
}

int nd_report_list_remove(nd_dl698_report_list_t *list, uint32_t oad)
{
    int index = nd_report_list_find(list, oad);

    if (index < 0) {
        return 0;
    }
    return nd_report_list_remove_at(list, (uint8_t)index);
}

void nd_report_list_insert_front(nd_dl698_report_list_t *list, uint32_t oad)
{
    uint8_t i;
    uint8_t count;

    if (list == NULL) {
        return;
    }

    count = list->count;
    if (count < ND_DL698_REPORT_LIST_MAX) {
        count++;
    }
    for (i = count - 1; i > 0; i--) {
        list->oad[i] = list->oad[i - 1];
    }
    list->oad[0] = oad;
    list->count = count;
}
