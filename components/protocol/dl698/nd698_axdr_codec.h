#ifndef ND_APPLICATION_ADAPTERS_DL698_AXDR_CODEC_H
#define ND_APPLICATION_ADAPTERS_DL698_AXDR_CODEC_H
#include <stdint.h>

/* Decode one length form; a form that does not fit in remaining returns 0. */
uint8_t axdr_decode(uint8_t type, const uint8_t *buf, uint16_t remaining, uint16_t *len);
uint8_t axdr_len_encode(uint8_t* buf, uint16_t len);
uint16_t axdr_get_len(const uint8_t *data, uint16_t remaining);
uint16_t axdr_rcsd_body_len(const uint8_t *data, uint16_t remaining);
uint32_t nd_dl698_ti_to_second(uint8_t unit, uint16_t interval);
#endif
