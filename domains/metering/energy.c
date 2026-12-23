#include "domains/metering/energy.h"
#include "domains/common/calendar.h"

#include <string.h>

#include "domains/metering/pulse_lane.h"

#include "domains/metering/energy_defs.inc"

_Static_assert(sizeof(struct nd_energy_book) <= ND_ENERGY_BOOK_STORAGE_BYTES,
               "nd_energy_book_storage_t is too small");
_Static_assert(_Alignof(struct nd_energy_book)
                   <= _Alignof(nd_energy_book_storage_t),
               "nd_energy_book_storage_t is under-aligned");

static nd_energy_channel_t *channel_of(nd_energy_book_t *book,
                                       nd_energy_direction_t direction)
{
    return direction == ND_ENERGY_REVERSE ? &book->reverse : &book->forward;
}

static const nd_energy_channel_t *channel_of_const(
    const nd_energy_book_t *book, nd_energy_direction_t direction)
{
    return direction == ND_ENERGY_REVERSE ? &book->reverse : &book->forward;
}

static uint8_t valid_tariff(uint8_t tariff)
{
    return nd_energy_pulse_tariff(tariff);
}

static __attribute__((noinline)) int64_t fraction_scaled(uint64_t fraction, uint32_t meter_const)
{
    return (int64_t)ND_DIV_U64_U32(fraction * 10000u, meter_const);
}

static __attribute__((noinline)) int64_t apply_resolution(int64_t value,
                                nd_energy_resolution_t resolution)
{
    if (resolution == ND_ENERGY_RES_0_01_KWH) {
        return ND_DIV_S64_U32(value, 100u);
    }
    if (resolution == ND_ENERGY_RES_1_KWH) {
        return ND_DIV_S64_U32(value, 10000u);
    }
    return value;
}

static int64_t amount_in_0_0001(const nd_energy_book_t *book,
                                const nd_energy_amount_t *amount)
{
    int64_t value = (int64_t)amount->integer * 100;
    if (book->meter_const != 0) {
        value += fraction_scaled(amount->fraction, book->meter_const);
    }
    return value;
}

static __attribute__((noinline)) uint32_t carry_into(nd_energy_amount_t *amount, uint32_t pulses,
                           uint32_t step)
{
    uint32_t total = (uint32_t)amount->fraction + pulses;
    uint32_t carry = total / step;

    amount->fraction = (uint16_t)(total % step);
    amount->integer += carry;
    return carry;
}

static __attribute__((noinline)) int save_crossed(uint32_t start, uint32_t carry, uint32_t save_step)
{
    if (save_step == 0) {
        return 0;
    }
    for (uint32_t index = 1; index <= carry; index++) {
        if ((start + index) % save_step == 0) {
            return 1;
        }
    }
    return 0;
}

nd_energy_book_t *nd_energy_book_init(nd_energy_book_storage_t *storage,
                                      uint32_t meter_const, uint8_t cal_word,
                                      uint32_t save_step)
{
    if (storage == NULL) {
        return NULL;
    }
    memset(storage, 0, sizeof(*storage));
    nd_energy_book_t *book = nd_energy_book_of(storage);
    nd_energy_book_configure(book, meter_const, cal_word, save_step);
    return book;
}

nd_energy_channel_t nd_energy_book_channel(const nd_energy_book_t *book,
                                           nd_energy_direction_t direction)
{
    return *channel_of_const(book, direction);
}

nd_energy_amount_t nd_energy_book_month(const nd_energy_book_t *book)
{
    return book->month;
}

void nd_energy_book_set_channel(nd_energy_book_t *book,
                                nd_energy_direction_t direction,
                                const nd_energy_channel_t *channel)
{
    *channel_of(book, direction) = *channel;
}

void nd_energy_book_set_month(nd_energy_book_t *book,
                              const nd_energy_amount_t *month)
{
    book->month = *month;
}

void nd_energy_book_configure(nd_energy_book_t *book, uint32_t meter_const,
                              uint8_t cal_word, uint32_t save_step)
{
    book->meter_const = meter_const;
    book->cal_word = cal_word;
    book->save_step = save_step;
}

nd_energy_update_t nd_energy_add_pulses(nd_energy_book_t *book,
                                        nd_energy_direction_t direction,
                                        uint8_t tariff, uint32_t pulses)
{
    nd_energy_update_t changed = {0};
    uint32_t step = book->meter_const / 100;
    nd_energy_channel_t *channel;
    uint32_t total_start;
    uint32_t slot_carry;
    uint32_t total_carry;
    uint32_t month_bit;
    uint32_t month_pulses;
    uint32_t month_start;
    uint32_t month_carry;

    if (step == 0) {
        return changed;
    }

    tariff = valid_tariff(tariff);
    channel = channel_of(book, direction);

    total_start = channel->slots[ND_TARIFF_TOTAL].integer;
    slot_carry = carry_into(&channel->slots[tariff], pulses, step);
    total_carry = carry_into(&channel->slots[ND_TARIFF_TOTAL], pulses, step);
    changed.energy_changed = (int)((pulses | slot_carry | total_carry) != 0u);
    if (save_crossed(total_start, total_carry, book->save_step)) {
        changed.energy_save_due = 1;
    }

    month_bit = direction == ND_ENERGY_FORWARD ? ND_CAL_ADD_POS : ND_CAL_ADD_NEG;
    month_pulses = (book->cal_word & month_bit) ? pulses : 0;
    month_start = book->month.integer;
    month_carry = carry_into(&book->month, month_pulses, step);
    changed.month_changed = (int)((month_pulses | month_carry) != 0u);
    if (save_crossed(month_start, month_carry, book->save_step)) {
        changed.month_save_due = 1;
    }
    return changed;
}

int64_t nd_energy_read_amount(const nd_energy_book_t *book,
                              const nd_energy_amount_t *amount,
                              nd_energy_resolution_t resolution)
{
    return apply_resolution(amount_in_0_0001(book, amount), resolution);
}

int64_t nd_energy_read(const nd_energy_book_t *book,
                       nd_energy_direction_t direction, uint8_t tariff,
                       nd_energy_resolution_t resolution)
{
    if (tariff >= ND_TARIFF_SLOTS) {
        return 0;
    }
    return nd_energy_read_amount(
        book, &channel_of_const(book, direction)->slots[tariff], resolution);
}

int64_t nd_energy_read_combined(const nd_energy_book_t *book, uint8_t tariff,
                                nd_energy_resolution_t resolution)
{
    static const uint8_t add_bit[2] = {ND_CAL_ADD_POS, ND_CAL_ADD_NEG};
    static const uint8_t dec_bit[2] = {ND_CAL_DEC_POS, ND_CAL_DEC_NEG};
    int64_t integer = 0;
    int32_t fraction = 0;
    int64_t value;

    if (tariff >= ND_TARIFF_SLOTS) {
        return 0;
    }
    for (uint8_t dir = 0; dir < 2u; dir++) {
        const nd_energy_channel_t *channel =
            channel_of_const(book, (nd_energy_direction_t)dir);
        const nd_energy_amount_t *slot = &channel->slots[tariff];

        if (book->cal_word & add_bit[dir]) {
            integer += slot->integer;
            fraction += slot->fraction;
        }
        if (book->cal_word & dec_bit[dir]) {
            integer -= slot->integer;
            fraction -= slot->fraction;
        }
    }

    value = integer * 100;
    if (book->meter_const != 0) {
        uint64_t magnitude = fraction < 0 ? 0u - (uint32_t)fraction
                                          : (uint32_t)fraction;
        int64_t scaled = fraction_scaled(magnitude, book->meter_const);
        value += (fraction < 0) ? -scaled : scaled;
    }
    return apply_resolution(value, resolution);
}

uint32_t nd_energy_channel_add_pulses(nd_energy_channel_t *channel,
                                      uint8_t tariff, uint32_t pulses,
                                      uint32_t meter_const)
{
    if (channel == NULL || meter_const < 100) {
        return 0;
    }
    uint32_t step = meter_const / 100;
    if (step == 0) {
        return 0;
    }
    tariff = valid_tariff(tariff);
    uint32_t carry = carry_into(&channel->slots[tariff], pulses, step);
    carry_into(&channel->slots[ND_TARIFF_TOTAL], pulses, step);
    return carry;
}

int64_t nd_energy_channel_read_raw(const nd_energy_channel_t *channel,
                                   uint8_t tariff, uint32_t meter_const)
{
    if (channel == NULL || tariff >= ND_TARIFF_SLOTS || meter_const == 0) {
        return 0;
    }
    int64_t value = (int64_t)channel->slots[tariff].integer * 100;
    value += fraction_scaled(channel->slots[tariff].fraction, meter_const);
    return value;
}

int64_t nd_energy_channel_read(const nd_energy_channel_t *channel,
                               uint8_t tariff, uint32_t meter_const,
                               nd_energy_resolution_t resolution)
{
    return apply_resolution(nd_energy_channel_read_raw(channel, tariff,
                                                       meter_const),
                            resolution);
}

void nd_energy_clear(nd_energy_book_t *book)
{
    memset(&book->forward, 0, sizeof(book->forward) + sizeof(book->reverse));
    memset(&book->month, 0, sizeof(book->month));
}

void nd_energy_clear_month(nd_energy_book_t *book)
{
    memset(&book->month, 0, sizeof(book->month));
}

void nd_energy_set_total(nd_energy_book_t *book, nd_energy_direction_t direction,
                         uint32_t integer)
{
    nd_energy_channel_t *channel = channel_of(book, direction);

    memset(channel, 0, sizeof(*channel));
    channel->slots[ND_TARIFF_TOTAL].integer = integer;
    channel->slots[1].integer = integer;
    memset(&book->month, 0, sizeof(book->month));
}
