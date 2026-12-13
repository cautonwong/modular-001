#ifndef ND_TESTS_FAKE_MB_H
#define ND_TESTS_FAKE_MB_H

#include <stdint.h>

void test_meter_base_reset(void);
void test_meter_base_set_valid(int value);
uint8_t *test_meter_base_tsa(void);
uint8_t *test_meter_base_commdisp_ir485(void);
uint8_t *test_meter_base_clientaddr(void);
uint8_t *test_meter_base_connect_status(void);
uint32_t *test_meter_base_connect_timeout(void);
void test_meter_base_set_mac_suspend_state(int value);
void test_meter_base_set_report_piid(int value);
void test_meter_base_set_esam_chip_abnormal(int value);
void test_meter_base_set_power_state(int value);
void test_meter_base_set_report_random(const uint8_t *data, uint16_t length);

#endif
