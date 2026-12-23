#include "domains/metering/run_status.h"

#define RUN_STATE_BAT_LOW 0x0020u
#define RUN_STATE_REVERSE 0x0008u
#define RUN_STATE_RELAY_ERROR 0x8000u
#define RUN_STATE_ESAM_ERROR 0x4000u
#define RUN_STATE_EEPROM_ERROR 0x0400u
#define RUN_STATE_CLOCK_ERROR 0x0100u
#define RUN_STATE_NEGATIVE 0x0080u
#define RUN_STATE_IMAX_OVER 0x0008u
#define RUN_STATE_IR_AUTH 0x0010u
#define RUN_STATE_TERM_ID_AUTH 0x2000u
#define RUN_STATE_TERM_AUTH 0x1000u
#define RUN_STATE_MASTER_AUTH 0x0400u
#define RUN_STATE_RELAY_ALARM 0x0001u
#define RUN_STATE_RELAY_COMMAND 0x0002u
#define RUN_STATE_PROTECTED_SUPPLY 0x0800u
#define RUN_STATE_RELAY_OFF 0x0008u
#define RUN_STATE_COVER_OPEN 0x4000u
#define RUN_STATE_POWER_OFF 0x0004u

void nd_run_status_update(const nd_run_status_inputs_t *inputs, uint16_t words[8])
{
    int reverse = inputs->power_direction == 1;
    uint16_t word;

    word = (uint16_t)(words[1]
                      & ~(RUN_STATE_BAT_LOW | RUN_STATE_REVERSE
                          | RUN_STATE_RELAY_ERROR | RUN_STATE_ESAM_ERROR
                          | RUN_STATE_EEPROM_ERROR | RUN_STATE_CLOCK_ERROR));
    if (inputs->battery_mv < 300) {
        word |= RUN_STATE_BAT_LOW;
    }
    if (reverse) {
        word |= RUN_STATE_REVERSE;
    }
    if (inputs->switch_error != 0) {
        word |= RUN_STATE_RELAY_ERROR;
    }
    if (inputs->esam_error != 0) {
        word |= RUN_STATE_ESAM_ERROR;
    }
    if (inputs->memory_error != 0) {
        word |= RUN_STATE_EEPROM_ERROR;
    }
    if (inputs->rtc_error != 0) {
        word |= RUN_STATE_CLOCK_ERROR;
    }
    words[1] = word;

    word = (uint16_t)(words[2] & ~RUN_STATE_NEGATIVE);
    if (reverse) {
        word |= RUN_STATE_NEGATIVE;
    }
    words[2] = word;

    word = (uint16_t)(words[4] & ~RUN_STATE_IMAX_OVER);
    if (inputs->over_current != 0) {
        word |= RUN_STATE_IMAX_OVER;
    }
    words[4] = word;

    word = (uint16_t)(words[3]
                      & ~(RUN_STATE_IR_AUTH | RUN_STATE_TERM_ID_AUTH
                          | RUN_STATE_TERM_AUTH | RUN_STATE_MASTER_AUTH
                          | RUN_STATE_RELAY_ALARM | RUN_STATE_RELAY_COMMAND
                          | RUN_STATE_PROTECTED_SUPPLY | RUN_STATE_RELAY_OFF));
    if (inputs->infrared_authenticated != 0) {
        word |= RUN_STATE_IR_AUTH;
    }
    if (inputs->terminal_authenticated != 0) {
        word |= RUN_STATE_TERM_ID_AUTH;
    }
    if (inputs->terminal_security != 0) {
        word |= RUN_STATE_TERM_AUTH;
    }
    if (inputs->master_security != 0) {
        word |= RUN_STATE_MASTER_AUTH;
    }
    if (inputs->relay_alarm != 0) {
        word |= RUN_STATE_RELAY_ALARM;
    }
    if (inputs->relay_commanded_off != 0 && inputs->protected_supply == 0) {
        word |= RUN_STATE_RELAY_COMMAND;
    }
    if (inputs->protected_supply != 0) {
        word |= RUN_STATE_PROTECTED_SUPPLY;
    }
    if (inputs->relay_off != 0) {
        word |= RUN_STATE_RELAY_OFF;
    }
    words[3] = word;

    word = (uint16_t)(words[7]
                      & ~(RUN_STATE_COVER_OPEN | RUN_STATE_POWER_OFF));
    if (inputs->cover_open != 0) {
        word |= RUN_STATE_COVER_OPEN;
    }
    if (inputs->power_off != 0) {
        word |= RUN_STATE_POWER_OFF;
    }
    words[7] = word;
}
