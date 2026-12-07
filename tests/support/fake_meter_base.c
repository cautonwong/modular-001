#include "fake_mb.h"

#include <string.h>

#include "components/core/ports/meter_base_queries.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

/* Persistence view the target app resolves once; unit harnesses that compile
 * a target translation unit carry a context with the same mbase pointer. */
struct mbase_control_block_t *nd_mb_mbase(void *instance)
{
    return ((stategrid_context_t *)instance)->mbase;
}

#define FAKE_CONNECT_ROWS 4
#define FAKE_BYTES 16

static int valid_value;
static uint8_t mac_suspend_state;
static uint8_t tsa[8];
static uint8_t commdisp_ir485;
static uint8_t clientaddr[FAKE_CONNECT_ROWS];
static uint8_t connect_status[FAKE_CONNECT_ROWS][2];
static uint32_t connect_timeout[FAKE_CONNECT_ROWS][2];
static uint32_t connect_timeout_cnt[FAKE_CONNECT_ROWS][2];
static uint32_t esam_connect_timeout[FAKE_CONNECT_ROWS][2];
static uint8_t report_piid_value;
static uint8_t report_random[12];
static int32_t esam_abnormal_value;
static int32_t power_value = 1;

static uint16_t *active_report_cmdtype(void)
{
    static uint16_t value;
    return &value;
}

static uint8_t *active_report_retry_cnt(void)
{
    static uint8_t value[8];
    return value;
}

static uint8_t *active_report_retry_dly(void)
{
    static uint8_t value[8];
    return value;
}

static uint16_t *active_report_sec_limit(void)
{
    static uint16_t value;
    return &value;
}

static uint8_t *auth_on(void)
{
    static uint8_t value;
    return &value;
}

static uint16_t *backlight_tmr(void)
{
    static uint16_t value;
    return &value;
}

static uint8_t *current_connect_channel(void)
{
    static uint8_t value[2];
    return value;
}

static uint8_t *factor_mode(void)
{
    static uint8_t value;
    return &value;
}

static uint32_t *infrared_auth_timeout(void)
{
    static uint32_t value;
    return &value;
}

static uint8_t *key_state(void)
{
    static uint8_t value;
    return &value;
}

static uint16_t *lcd_autodis_keep_sec(void)
{
    static uint16_t value;
    return &value;
}

static uint8_t *lcd_autodis_list_num(void)
{
    static uint8_t value;
    return &value;
}

static uint32_t *power_on_sec_accum(void)
{
    static uint32_t value;
    return &value;
}

static uint8_t *poweron_active_report_dly(void)
{
    static uint8_t value;
    return &value;
}

static uint32_t *report_2015_cache(void)
{
    static uint32_t value;
    return &value;
}

static uint32_t *report_2015_mode(void)
{
    static uint32_t value;
    return &value;
}

static uint32_t *report_2015_state(void)
{
    static uint32_t value[4];
    return value;
}

static void save_active_report_state(void *ctx)
{
    (void)ctx;
}

static void save_report_2015_state(void *ctx)
{
    (void)ctx;
}

static uint32_t *term_auth_timeout(void)
{
    static uint32_t value;
    return &value;
}

static uint32_t *voltage_battery(void)
{
    static uint32_t value;
    return &value;
}

static uint8_t *commdisp_plc(void)
{
    static uint8_t value;
    return &value;
}

int nd_mb_get_valid(void *instance)
{
    (void)instance;
    return valid_value;
}

int32_t nd_mb_get_voltage_battery(void *instance)
{
    (void)instance;
    return (int32_t)*voltage_battery();
}

int32_t nd_mb_get_esam_chip_abnormal(void *instance)
{
    (void)instance;
    return esam_abnormal_value;
}

int32_t nd_mb_get_auth_on(void *instance)
{
    (void)instance;
    return *auth_on();
}

int32_t nd_mb_get_term_auth_timeout(void *instance)
{
    (void)instance;
    return (int32_t)*term_auth_timeout();
}

void nd_mb_set_term_auth_timeout(void *instance, int32_t value)
{
    (void)instance;
    *term_auth_timeout() = (uint32_t)value;
}

int32_t nd_mb_get_infrared_auth_timeout(void *instance)
{
    (void)instance;
    return (int32_t)*infrared_auth_timeout();
}

int32_t nd_mb_get_factor_mode(void *instance)
{
    (void)instance;
    return *factor_mode();
}

int32_t nd_mb_get_mac_suspend_state(void *instance)
{
    (void)instance;
    return mac_suspend_state;
}

int32_t nd_mb_get_key_state(void *instance)
{
    (void)instance;
    return *key_state();
}

void nd_mb_set_backlight_tmr(void *instance, int32_t value)
{
    (void)instance;
    *backlight_tmr() = (uint16_t)value;
}

void nd_mb_set_commdisp_ir485(void *instance, int32_t value)
{
    (void)instance;
    commdisp_ir485 = (uint8_t)value;
}

void nd_mb_set_commdisp_plc(void *instance, int32_t value)
{
    (void)instance;
    *commdisp_plc() = (uint8_t)value;
}

int32_t nd_mb_get_lcd_autodis_keep_sec(void *instance)
{
    (void)instance;
    return *lcd_autodis_keep_sec();
}

int32_t nd_mb_get_lcd_autodis_list_num(void *instance)
{
    (void)instance;
    return *lcd_autodis_list_num();
}

int32_t nd_mb_get_power_on_sec_accum(void *instance)
{
    (void)instance;
    return (int32_t)*power_on_sec_accum();
}

int32_t nd_mb_get_poweron_active_report_dly(void *instance)
{
    (void)instance;
    return *poweron_active_report_dly();
}

int32_t nd_mb_get_active_report_sec_limit(void *instance)
{
    (void)instance;
    return *active_report_sec_limit();
}

int32_t nd_mb_get_active_report_cmdtype(void *instance)
{
    (void)instance;
    return *active_report_cmdtype();
}

void nd_mb_set_active_report_cmdtype(void *instance, int32_t value)
{
    (void)instance;
    *active_report_cmdtype() = (uint16_t)value;
}

int32_t nd_mb_get_report_2015_cache(void *instance)
{
    (void)instance;
    return (int32_t)*report_2015_cache();
}

void nd_mb_set_report_2015_cache(void *instance, int32_t value)
{
    (void)instance;
    *report_2015_cache() = (uint32_t)value;
}

int32_t nd_mb_get_report_2015_mode(void *instance)
{
    (void)instance;
    return (int32_t)*report_2015_mode();
}

int32_t nd_mb_get_report_piid(void *instance)
{
    (void)instance;
    return report_piid_value;
}

void nd_mb_set_report_piid(void *instance, int32_t value)
{
    (void)instance;
    report_piid_value = (uint8_t)value;
}

int32_t nd_mb_get_power_state(void *instance)
{
    (void)instance;
    return power_value;
}

uint32_t (*nd_mb_connect_timeout_ptr(void *instance))[2]
{
    (void)instance;
    return connect_timeout;
}

uint8_t (*nd_mb_connect_status_ptr(void *instance))[2]
{
    (void)instance;
    return connect_status;
}

int32_t nd_mb_get_connect_timeout(void *instance, uint16_t channel,
                                  uint16_t client)
{
    return (int32_t)nd_mb_connect_timeout_ptr(instance)[channel][client];
}

void nd_mb_set_connect_timeout(void *instance, uint16_t channel,
                               uint16_t client, int32_t value)
{
    nd_mb_connect_timeout_ptr(instance)[channel][client] = (uint32_t)value;
}

int32_t nd_mb_get_esam_connect_timeout(void *instance, uint16_t channel,
                                       uint16_t client)
{
    (void)instance;
    return (int32_t)esam_connect_timeout[channel][client];
}

void nd_mb_set_esam_connect_timeout(void *instance, uint16_t channel,
                                    uint16_t client, int32_t value)
{
    (void)instance;
    esam_connect_timeout[channel][client] = (uint32_t)value;
}

int32_t nd_mb_get_connect_status(void *instance, uint16_t channel,
                                 uint16_t client)
{
    return nd_mb_connect_status_ptr(instance)[channel][client];
}

void nd_mb_set_connect_status(void *instance, uint16_t channel,
                              uint16_t client, int32_t value)
{
    nd_mb_connect_status_ptr(instance)[channel][client] = (uint8_t)value;
}

int32_t nd_mb_get_connect_timeout_cnt(void *instance, uint16_t channel,
                                      uint16_t client)
{
    (void)instance;
    return (int32_t)connect_timeout_cnt[channel][client];
}

void nd_mb_set_connect_timeout_cnt(void *instance, uint16_t channel,
                                   uint16_t client, int32_t value)
{
    (void)instance;
    connect_timeout_cnt[channel][client] = (uint32_t)value;
}

int32_t nd_mb_get_current_connect_channel(void *instance, uint16_t client)
{
    (void)instance;
    return current_connect_channel()[client];
}

void nd_mb_set_current_connect_channel(void *instance, uint16_t client,
                                       int32_t value)
{
    (void)instance;
    current_connect_channel()[client] = (uint8_t)value;
}

int32_t nd_mb_get_clientaddr(void *instance, uint16_t channel)
{
    (void)instance;
    return clientaddr[channel];
}

void nd_mb_set_clientaddr(void *instance, uint16_t channel, int32_t value)
{
    (void)instance;
    clientaddr[channel] = (uint8_t)value;
}

int32_t nd_mb_get_report_2015_state(void *instance, uint16_t channel)
{
    (void)instance;
    return (int32_t)report_2015_state()[channel];
}

void nd_mb_set_report_2015_state(void *instance, uint16_t channel,
                                 int32_t value)
{
    (void)instance;
    report_2015_state()[channel] = (uint32_t)value;
}

int32_t nd_mb_get_active_report_retry_cnt(void *instance, uint16_t type)
{
    (void)instance;
    return active_report_retry_cnt()[type];
}

void nd_mb_set_active_report_retry_cnt(void *instance, uint16_t type,
                                       int32_t value)
{
    (void)instance;
    active_report_retry_cnt()[type] = (uint8_t)value;
}

int32_t nd_mb_get_active_report_retry_dly(void *instance, uint16_t type)
{
    (void)instance;
    return active_report_retry_dly()[type];
}

void nd_mb_set_active_report_retry_dly(void *instance, uint16_t type,
                                       int32_t value)
{
    (void)instance;
    active_report_retry_dly()[type] = (uint8_t)value;
}

void nd_mb_get_tsa(void *instance, uint8_t *buf, uint16_t length)
{
    uint16_t i;

    (void)instance;
    for (i = 0; (i < length) && (i < sizeof(tsa)); i++) {
        buf[i] = tsa[i];
    }
}

void nd_mb_get_report_random_data(void *instance, uint8_t *buf,
                                  uint16_t length)
{
    uint16_t i;

    (void)instance;
    for (i = 0; (i < length) && (i < sizeof(report_random)); i++) {
        buf[i] = report_random[i];
    }
}

void nd_mb_do_save_active_report_state(void *instance)
{
    save_active_report_state(instance);
}

void nd_mb_do_save_report_2015_state(void *instance)
{
    save_report_2015_state(instance);
}

void test_meter_base_reset(void)
{
    memset(tsa, 0, sizeof(tsa));
    memset(clientaddr, 0, sizeof(clientaddr));
    memset(connect_status, 0, sizeof(connect_status));
    memset(connect_timeout, 0, sizeof(connect_timeout));
    memset(connect_timeout_cnt, 0, sizeof(connect_timeout_cnt));
    memset(esam_connect_timeout, 0, sizeof(esam_connect_timeout));
    memset(report_random, 0, sizeof(report_random));
    valid_value = 0;
    mac_suspend_state = 0;
    commdisp_ir485 = 0;
    report_piid_value = 0;
    esam_abnormal_value = 0;
    power_value = 1;
}

void test_meter_base_set_valid(int value)
{
    valid_value = value;
}

uint8_t *test_meter_base_tsa(void)
{
    return tsa;
}

uint8_t *test_meter_base_commdisp_ir485(void)
{
    return &commdisp_ir485;
}

uint8_t *test_meter_base_clientaddr(void)
{
    return clientaddr;
}

uint8_t *test_meter_base_connect_status(void)
{
    return &connect_status[0][0];
}

uint32_t *test_meter_base_connect_timeout(void)
{
    return &connect_timeout[0][0];
}

void test_meter_base_set_mac_suspend_state(int value)
{
    mac_suspend_state = (uint8_t)value;
}

void test_meter_base_set_report_piid(int value)
{
    report_piid_value = (uint8_t)value;
}

void test_meter_base_set_esam_chip_abnormal(int value)
{
    esam_abnormal_value = value;
}

void test_meter_base_set_power_state(int value)
{
    power_value = value;
}

void test_meter_base_set_report_random(const uint8_t *data, uint16_t length)
{
    memset(report_random, 0, sizeof(report_random));
    if ((data != NULL) && (length > 0)) {
        if (length > sizeof(report_random)) {
            length = sizeof(report_random);
        }
        memcpy(report_random, data, length);
    }
}
