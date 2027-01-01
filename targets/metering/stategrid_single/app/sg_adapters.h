#ifndef ND_TARGET_STATEGRID_SG_ADAPTERS_H
#define ND_TARGET_STATEGRID_SG_ADAPTERS_H

#include <stdint.h>
#include <time.h>

#include "components/profiles/stategrid_single/include/freeze_data_port.h"
#include "targets/metering/stategrid_single/app/display/display_data_port.h"

/* Direct concrete adapter functions for State Grid cardinality-1 ports.
 * Firmware callers invoke these directly so ARM LTO removes the unused
 * vtables and indirect calls; unit tests still reach the same functions via
 * nd_display_data_port() and nd_freeze_data_port(). */

#ifdef __arm__
void sg_persist_io_arm(uint32_t off, uint8_t *buf, uint16_t len, uint8_t is_write);
#define sg_persist_io(ctx, off, buf, len, wr) ((void)(ctx), sg_persist_io_arm((off), (buf), (len), (wr)))
#else
void sg_persist_io(void *ctx, uint32_t off, uint8_t *buf, uint16_t len,
                   uint8_t is_write);
#endif
void sg_tm_to_wire7(const struct tm *when, int round_minute, uint8_t *out7);
void sg_datetime_payload(uint32_t oad, const struct tm *when,
                         int round_minute, uint8_t *out);

int sg_display_energy(void *ctx, nd_display_energy_dir_t direction,
                      uint8_t tariff, uint8_t *out);
int sg_display_settlement(void *ctx, nd_display_energy_dir_t direction,
                          uint8_t tariff, uint8_t months_ago,
                          uint8_t *out, uint16_t capacity);
int sg_display_identity(void *ctx, nd_display_identity_t item, uint8_t *out);

int sg_freeze_record_info(void *ctx, nd_freeze_key_t key,
                          nd_freeze_record_info_t *out);
int sg_freeze_capture_bytes(void *ctx, uint8_t scheme, const uint8_t *capture,
                            uint32_t *out);
int sg_freeze_record_create(void *ctx, nd_freeze_key_t key,
                            const struct tm *when);
int sg_freeze_last_sequence(void *ctx, uint8_t scheme, uint32_t *out);
int sg_freeze_time_change_markers(void *ctx, uint32_t *before_seconds,
                                  uint32_t *after_seconds);

uint32_t sg_event_seq_read(void *instance, uint32_t sequence_index);
void sg_event_seq_write(void *instance, uint32_t sequence_index,
                        uint32_t sequence, int persist_minute);

#endif /* ND_TARGET_STATEGRID_SG_ADAPTERS_H */
