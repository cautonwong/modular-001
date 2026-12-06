#include "components/services/block_transfer/include/block_transfer.h"

#include <stddef.h>

/* The machine mirrors formal/tla/BlockTransfer.tla: one state enum, one
 * step(State, Event) -> Effects transition function, and the public calls
 * apply the effects only when the transition accepts. */

typedef struct {
    nd_bt_state_t state;
    uint16_t total_blocks;
    uint16_t next_block;
} nd_bt_machine_t;

struct nd_bt {
    nd_bt_machine_t machine;
};

_Static_assert(sizeof(struct nd_bt) <= ND_BT_STORAGE_BYTES,
               "nd_bt_storage_t is too small");
_Static_assert(_Alignof(struct nd_bt) <= _Alignof(nd_bt_storage_t),
               "nd_bt_storage_t is under-aligned");

typedef struct {
    uint16_t value; /* total_blocks for START, block_no for NEXT */
    uint8_t start;
} nd_bt_event_t;

typedef struct {
    nd_bt_machine_t machine;
    nd_bt_result_t result;
    uint8_t is_last;
} nd_bt_effects_t;

static void nd_bt_step(const nd_bt_machine_t *machine,
                       const nd_bt_event_t *event, nd_bt_effects_t *effects)
{
    *effects = (nd_bt_effects_t){
        .machine = *machine,
        .result = ND_BT_REJECT,
        .is_last = 0u,
    };
    if (event->start != 0u) {
        if (event->value == 0u) {
            return;
        }
        effects->machine = (nd_bt_machine_t){
            .state = ND_BT_ACTIVE,
            .total_blocks = event->value,
            .next_block = 1u,
        };
        effects->result = ND_BT_OK;
        return;
    }
    if (machine->state != ND_BT_ACTIVE
        || event->value != machine->next_block
        || event->value > machine->total_blocks) {
        return;
    }
    effects->machine.next_block = (uint16_t)(event->value + 1u);
    effects->machine.state = event->value < machine->total_blocks
                                 ? ND_BT_ACTIVE
                                 : ND_BT_IDLE;
    effects->is_last = (uint8_t)(effects->machine.state == ND_BT_IDLE ? 1u : 0u);
    effects->result = ND_BT_OK;
}

void nd_bt_init(nd_bt_t *bt)
{
    if (bt == NULL) {
        return;
    }
    bt->machine = (nd_bt_machine_t){
        .state = ND_BT_IDLE,
        .total_blocks = 0u,
        .next_block = 1u,
    };
}

int nd_bt_start(nd_bt_t *bt, uint16_t total_blocks)
{
    if (bt == NULL) {
        return -1;
    }
    nd_bt_event_t event = {.value = total_blocks, .start = 1u};
    nd_bt_effects_t effects;
    nd_bt_step(&bt->machine, &event, &effects);
    if (effects.result != ND_BT_OK) {
        return -1;
    }
    bt->machine = effects.machine;
    return 0;
}

nd_bt_result_t nd_bt_next(nd_bt_t *bt, uint16_t block_no, uint8_t *is_last)
{
    if (bt == NULL) {
        return ND_BT_REJECT;
    }
    nd_bt_event_t event = {.value = block_no, .start = 0u};
    nd_bt_effects_t effects;
    nd_bt_step(&bt->machine, &event, &effects);
    if (effects.result != ND_BT_OK) {
        return effects.result;
    }
    bt->machine = effects.machine;
    if (is_last != NULL) {
        *is_last = effects.is_last;
    }
    return ND_BT_OK;
}

void nd_bt_view(const nd_bt_t *bt, nd_bt_view_t *view)
{
    if (bt == NULL || view == NULL) {
        return;
    }
    view->active = (uint8_t)(bt->machine.state == ND_BT_ACTIVE ? 1u : 0u);
    view->total_blocks = bt->machine.total_blocks;
    view->next_block = bt->machine.next_block;
}
