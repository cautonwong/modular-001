#include "targets/metering/stategrid_single/app/protocol/dl698_report_retry.h"

static int retry_due(const nd_report_retry_t *state, uint8_t item)
{
    return (state->retry_dly[item] == 0u)
           && (state->retry_cnt[item] < ND_REPORT_RETRY_LIMIT);
}

nd_report_action_t nd_report_retry_next(const nd_report_retry_t *state,
                                        const nd_report_retry_input_t *input)
{
    if (!input->power_on) {
        if (input->reset_flag == ND_REPORT_RESET_FLAG) {
            return ND_REPORT_ACTION_NONE;
        }
        if (((uint8_t)(input->ac_power_off_sec - 1u) < 3u)
            && (input->power_on_sec >= input->power_on_sec_limit)
            && (state->retry_cnt[ND_REPORT_RETRY_3011_START]
                < ND_REPORT_RETRY_LIMIT)) {
            return ND_REPORT_ACTION_3011_START;
        }
        return ND_REPORT_ACTION_NONE;
    }

    if (input->power_on_report_delay < 5u) {
        return ND_REPORT_ACTION_WAIT;
    }

    if (state->cmdtype & ND_REPORT_CMD_3011_END) {
        if (state->retry_cnt[ND_REPORT_RETRY_3011_END]
            < ND_REPORT_RETRY_LIMIT) {
            return retry_due(state, ND_REPORT_RETRY_3011_END)
                       ? ND_REPORT_ACTION_3011_END
                       : ND_REPORT_ACTION_NONE;
        }
    } else if (state->cmdtype & ND_REPORT_CMD_3011_START) {
        return ND_REPORT_ACTION_3011_START;
    }

    if (state->retry_dly[ND_REPORT_RETRY_3011_END] != 0u) {
        return ND_REPORT_ACTION_NONE;
    }
    if (state->cmdtype & (ND_REPORT_CMD_3320 | ND_REPORT_CMD_2015)) {
        return ND_REPORT_ACTION_NORMAL;
    }
    return ND_REPORT_ACTION_NONE;
}

void nd_report_retry_3011_sent(nd_report_retry_t *state, uint8_t event_type,
                               uint8_t get_data, int success)
{
    uint8_t item = event_type ? ND_REPORT_RETRY_3011_END
                              : ND_REPORT_RETRY_3011_START;

    if (!get_data) {
        return;
    }
    if (!success) {
        state->cmdtype &= (uint16_t)~(1u << item);
        return;
    }

    if (event_type) {
        state->retry_dly[item] = ND_REPORT_RETRY_DELAY_SEC;
    }
    state->retry_cnt[item]++;
    if (state->retry_cnt[item] == ND_REPORT_RETRY_LIMIT) {
        state->piid++;
        if (!event_type) {
            state->cmdtype &= (uint16_t)~ND_REPORT_CMD_3011_START;
        }
    }
}

void nd_report_retry_3011_start_off_sent(nd_report_retry_t *state,
                                         uint8_t get_data, int success)
{
    if (get_data && success) {
        state->retry_cnt[ND_REPORT_RETRY_3011_START]++;
    }
}

static __attribute__((noinline)) int normal_prepare_one(
    nd_report_retry_t *state, uint8_t get_data, uint8_t item, int has,
    int *include)
{
    *include = 0;
    if (((state->cmdtype & (1u << item)) == 0u)
        || (state->retry_dly[ND_REPORT_RETRY_3320] != 0u)
        || (state->retry_cnt[item] >= ND_REPORT_RETRY_LIMIT)) {
        return 0;
    }
    if (!has) {
        if (get_data) {
            state->cmdtype &= (uint16_t)~(1u << item);
        }
        return 0;
    }
    *include = 1;
    if (!get_data) {
        return 0;
    }
    state->retry_cnt[item]++;
    return state->retry_cnt[item] == ND_REPORT_RETRY_LIMIT;
}

int nd_report_retry_normal_prepare(nd_report_retry_t *state, uint8_t get_data,
                                   int has_3320, int has_2015,
                                   int *include_3320, int *include_2015)
{
    int need = normal_prepare_one(state, get_data, ND_REPORT_RETRY_3320,
                                  has_3320, include_3320);
    need |= normal_prepare_one(state, get_data, ND_REPORT_RETRY_2015,
                               has_2015, include_2015);
    if (need) {
        state->piid++;
    }
    return need;
}
void nd_report_retry_normal_sent(nd_report_retry_t *state, uint8_t get_data,
                                 int success)
{
    if (get_data && success) {
        state->retry_dly[ND_REPORT_RETRY_3320] = ND_REPORT_RETRY_DELAY_SEC;
        state->retry_dly[ND_REPORT_RETRY_2015] = ND_REPORT_RETRY_DELAY_SEC;
    }
}
