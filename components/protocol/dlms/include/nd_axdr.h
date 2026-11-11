#ifndef ND_AXDR_H
#define ND_AXDR_H

#include <stddef.h>
#include <stdint.h>

/* Six-byte OBIS logical name. Values live in mapper_idis/nd_idis_ids.h. */
typedef struct {
    uint8_t a;
    uint8_t b;
    uint8_t c;
    uint8_t d;
    uint8_t e;
    uint8_t f;
} nd_obis_t;

typedef struct {
    int8_t scaler;
    uint8_t unit;
} nd_scaler_unit_t;

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t day_of_week;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint8_t hundredths;
    int16_t deviation;
    uint8_t status;
} nd_dlms_datetime_t;

typedef struct {
    uint8_t *buf;
    size_t cap;
    size_t len;
    int err;
} nd_axdr_writer_t;

typedef struct {
    const uint8_t *buf;
    size_t len;
    size_t pos;
    int err;
} nd_axdr_reader_t;

void nd_axdr_writer_init(nd_axdr_writer_t *writer, uint8_t *buf, size_t cap);
void nd_axdr_put_u8(nd_axdr_writer_t *writer, uint8_t value);
void nd_axdr_put_u16(nd_axdr_writer_t *writer, uint16_t value);
void nd_axdr_put_u32(nd_axdr_writer_t *writer, uint32_t value);
void nd_axdr_put_i16(nd_axdr_writer_t *writer, int16_t value);
void nd_axdr_put_octets(nd_axdr_writer_t *writer, const uint8_t *data,
                        size_t length);
int nd_axdr_writer_ok(const nd_axdr_writer_t *writer);

void nd_axdr_reader_init(nd_axdr_reader_t *reader, const uint8_t *buf,
                         size_t length);
uint8_t nd_axdr_get_u8(nd_axdr_reader_t *reader);
uint16_t nd_axdr_get_u16(nd_axdr_reader_t *reader);
uint32_t nd_axdr_get_u32(nd_axdr_reader_t *reader);
int16_t nd_axdr_get_i16(nd_axdr_reader_t *reader);
void nd_axdr_get_octets(nd_axdr_reader_t *reader, uint8_t *out, size_t length);
size_t nd_axdr_remaining(const nd_axdr_reader_t *reader);
int nd_axdr_reader_ok(const nd_axdr_reader_t *reader);

#endif
