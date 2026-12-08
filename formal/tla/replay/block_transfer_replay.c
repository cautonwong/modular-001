/* Trace conformance adapter for formal/tla/replay/BlockTransferTrace.tla.
 * Reads one command per line and prints the production consumer view after
 * each step. The trace comes from replay.py; this file never decides a
 * verdict. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "components/services/block_transfer/include/block_transfer.h"

static nd_bt_storage_t storage;
static nd_bt_t *bt;

static void observe(nd_bt_result_t result, uint8_t is_last)
{
    nd_bt_view_t view;

    nd_bt_view(bt, &view);
    printf("ACTIVE %u TOTAL %u NEXT %u RESULT %s LAST %u\n",
           (unsigned)view.active, (unsigned)view.total_blocks,
           (unsigned)view.next_block,
           result == ND_BT_OK ? "OK" : "REJECT", (unsigned)is_last);
    fflush(stdout);
}

int main(void)
{
    char command[16];
    unsigned value;
    uint8_t is_last = 0;
    int status;

    bt = nd_bt_of(&storage);
    while (scanf("%15s", command) == 1) {
        if (strcmp(command, "INIT") == 0) {
            nd_bt_init(bt);
            observe(ND_BT_REJECT, 0);
        } else if (strcmp(command, "START") == 0) {
            if (scanf("%u", &value) != 1) {
                return 2;
            }
            status = nd_bt_start(bt, (uint16_t)value);
            observe(status == 0 ? ND_BT_OK : ND_BT_REJECT, 0);
        } else if (strcmp(command, "NEXT") == 0) {
            nd_bt_result_t result;

            if (scanf("%u", &value) != 1) {
                return 2;
            }
            is_last = 0xFF;
            result = nd_bt_next(bt, (uint16_t)value, &is_last);
            observe(result, is_last);
        } else {
            fprintf(stderr, "unknown command %s\n", command);
            return 2;
        }
    }
    return 0;
}
