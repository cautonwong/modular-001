#ifndef ND_TARGET_STATEGRID_APP_DL698_REPORT_ADAPTER_H
#define ND_TARGET_STATEGRID_APP_DL698_REPORT_ADAPTER_H

#include <stdint.h>

/* Target-side report/event adapters that used to live in the old 698 report
 * helpers. Each one drives the product report port; the protocol keeps only
 * the wire codec. */

void stategrid_report_2015_state_judge(void *instance);
uint8_t stategrid_report_2015_state_update(void *instance, uint32_t mask);
void stategrid_report_2015_state_clear(void *instance);
void stategrid_report_3320_list_add(void *instance, uint32_t oad);
uint8_t stategrid_report_3320_list_confirmed(void *instance, uint8_t channel,
                                             uint32_t oad,
                                             uint8_t confirm_sub_event);
uint8_t stategrid_report_3320_list_confirmed_all_channel(void *instance,
                                                         uint32_t oad);
void stategrid_event_out_check(void *instance);

#endif
