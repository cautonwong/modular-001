#include "nidavellir.h"
#include "targets/stategrid_meter/relay_control_adapter.h"
#include "domain/load_control/legacy/load_control_applications.h"
#include "infra/kernel/resource_blocks.h"
#include "kernel/legacy_control_block.h"

/* Relay check counters are advanced by the GPIO interrupt handler. */
uint16_t relay_off_chk, relay_on_chk;

void save_relay_state(struct instance_t* instance)
{
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    uint32_t s_addr = 0, len = 0;

    s_addr = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
    offsetof(struct mbase_control_block_t, cmd)  -  offsetof(struct mbase_control_block_t, persistent_section_start));
    len = offsetof(struct mbase_control_block_t, sta) - offsetof(struct mbase_control_block_t, cmd) + sizeof(mbase_cb->sta);
    nd_set_offset(instance, s_addr, (uint8_t*)&mbase_cb->cmd, len);
}

//每秒调用
void do_relay(struct instance_t* instance, struct pipeline_t* pipeline)
{
    (void)pipeline;
    relay_control_second(instance);
}

void relay_led_ctl(struct instance_t* instance, struct pipeline_t* pipeline)
{
    (void)pipeline;
    relay_control_led(instance);
}
