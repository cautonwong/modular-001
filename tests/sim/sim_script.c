#include "sim.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu_surport.h"
#include "nidavellir.h"
#include "targets/stategrid_meter/board/uart_driver.h"

#define SIM_SCENARIO_MAX_EVENTS 64
#define SIM_SCENARIO_MAX_UART 544
#define SIM_UART_CHANNELS 3

enum sim_scenario_kind {
    SIM_SCENARIO_POWER,
    SIM_SCENARIO_UART,
    SIM_SCENARIO_RELAY_FEEDBACK,
    SIM_SCENARIO_COVER,
    SIM_SCENARIO_KEY,
};

typedef struct {
    unsigned cycle;
    uint8_t kind;
    uint8_t value;
    uint8_t channel;
    uint16_t len;
    uint8_t data[SIM_SCENARIO_MAX_UART];
} sim_scenario_event_t;

static sim_scenario_event_t scenario_events[SIM_SCENARIO_MAX_EVENTS];
static size_t scenario_event_count;

static uint8_t scenario_power_on = 1;
static uint8_t scenario_relay_off = 1;
static uint8_t scenario_cover_closed = 1;
static uint8_t scenario_key_pressed;

static struct fifo_t *uart_tx_fifo[SIM_UART_CHANNELS];
static struct fifo_t *uart_rx_fifo[SIM_UART_CHANNELS];

static FILE *uart_tx_file;
static FILE *uart_tx_hex_file;

static int scenario_error(const char *path, unsigned line, const char *message)
{
    fprintf(stderr, "firmware_sim: %s:%u: %s\n", path, line, message);
    return -1;
}

static char *next_token(char **cursor)
{
    char *p = *cursor;
    char *start;

    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p == '\0' || *p == '#') {
        *cursor = p;
        return NULL;
    }
    start = p;
    while ((*p != '\0') && (*p != ' ') && (*p != '\t') && (*p != '#')) {
        p++;
    }
    if (*p != '\0') {
        *p++ = '\0';
    }
    *cursor = p;
    return start;
}

static int parse_on_off(const char *token, uint8_t *value)
{
    if (strcmp(token, "on") == 0) {
        *value = 1;
        return 0;
    }
    if (strcmp(token, "off") == 0) {
        *value = 0;
        return 0;
    }
    return -1;
}

static int hex_nibble(char c)
{
    if ((c >= '0') && (c <= '9')) {
        return c - '0';
    }
    if ((c >= 'a') && (c <= 'f')) {
        return c - 'a' + 10;
    }
    if ((c >= 'A') && (c <= 'F')) {
        return c - 'A' + 10;
    }
    return -1;
}

static int parse_hex_token(const char *token, uint8_t *data, uint16_t *len)
{
    size_t digits = strlen(token);

    if ((digits == 0) || ((digits % 2) != 0) || (*len + (digits / 2) > SIM_SCENARIO_MAX_UART)) {
        return -1;
    }
    for (size_t i = 0; i < digits; i += 2) {
        int high = hex_nibble(token[i]);
        int low = hex_nibble(token[i + 1]);

        if ((high < 0) || (low < 0)) {
            return -1;
        }
        data[(*len)++] = (uint8_t)((high << 4) | low);
    }
    return 0;
}

int sim_scenario_load(const char *path)
{
    FILE *file;
    char line[1024];
    unsigned line_number = 0;

    if (path == NULL) {
        return 0;
    }
    file = fopen(path, "r");
    if (file == NULL) {
        perror(path);
        return -1;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        sim_scenario_event_t *event;
        char *cursor = line;
        char *token;
        char *end;
        unsigned long cycle;

        line_number++;
        if ((strchr(line, '\n') == NULL) && !feof(file)) {
            fclose(file);
            return scenario_error(path, line_number, "line is too long");
        }
        line[strcspn(line, "\r\n")] = '\0';
        if (scenario_event_count >= SIM_SCENARIO_MAX_EVENTS) {
            fclose(file);
            return scenario_error(path, line_number, "too many scenario events");
        }

        token = next_token(&cursor);
        if ((token == NULL) || (strcmp(token, "at") != 0)) {
            fclose(file);
            return scenario_error(path, line_number, "expected 'at <cycle>'");
        }
        token = next_token(&cursor);
        if (token == NULL) {
            fclose(file);
            return scenario_error(path, line_number, "missing cycle");
        }
        cycle = strtoul(token, &end, 10);
        if ((*token == '\0') || (*end != '\0')) {
            fclose(file);
            return scenario_error(path, line_number, "cycle is not a number");
        }

        event = &scenario_events[scenario_event_count];
        memset(event, 0, sizeof(*event));
        event->cycle = (unsigned)cycle;

        token = next_token(&cursor);
        if (token == NULL) {
            fclose(file);
            return scenario_error(path, line_number, "missing command");
        }
        if (strcmp(token, "power") == 0) {
            event->kind = SIM_SCENARIO_POWER;
            token = next_token(&cursor);
            if ((token == NULL) || (parse_on_off(token, &event->value) != 0)) {
                fclose(file);
                return scenario_error(path, line_number, "power expects on|off");
            }
        } else if (strcmp(token, "uart") == 0) {
            event->kind = SIM_SCENARIO_UART;
            token = next_token(&cursor);
            if (token == NULL) {
                fclose(file);
                return scenario_error(path, line_number, "uart expects a channel");
            }
            cycle = strtoul(token, &end, 10);
            if ((*token == '\0') || (*end != '\0') || (cycle >= SIM_UART_CHANNELS)) {
                fclose(file);
                return scenario_error(path, line_number, "uart channel must be 0 to 2");
            }
            event->channel = (uint8_t)cycle;
            for (;;) {
                token = next_token(&cursor);
                if (token == NULL) {
                    break;
                }
                if (parse_hex_token(token, event->data, &event->len) != 0) {
                    fclose(file);
                    return scenario_error(path, line_number,
                                          "uart expects an even number of hex digits");
                }
            }
            if (event->len == 0) {
                fclose(file);
                return scenario_error(path, line_number, "uart expects hex bytes");
            }
        } else if (strcmp(token, "relay_feedback") == 0) {
            event->kind = SIM_SCENARIO_RELAY_FEEDBACK;
            token = next_token(&cursor);
            if ((token == NULL) || (parse_on_off(token, &event->value) != 0)) {
                fclose(file);
                return scenario_error(path, line_number,
                                      "relay_feedback expects on|off");
            }
        } else if (strcmp(token, "cover") == 0) {
            event->kind = SIM_SCENARIO_COVER;
            token = next_token(&cursor);
            if (token == NULL) {
                fclose(file);
                return scenario_error(path, line_number, "cover expects open|closed");
            }
            if (strcmp(token, "open") == 0) {
                event->value = 0;
            } else if (strcmp(token, "closed") == 0) {
                event->value = 1;
            } else {
                fclose(file);
                return scenario_error(path, line_number, "cover expects open|closed");
            }
        } else if (strcmp(token, "key") == 0) {
            event->kind = SIM_SCENARIO_KEY;
            token = next_token(&cursor);
            if (token == NULL) {
                fclose(file);
                return scenario_error(path, line_number, "key expects press|release");
            }
            if (strcmp(token, "press") == 0) {
                event->value = 1;
            } else if (strcmp(token, "release") == 0) {
                event->value = 0;
            } else {
                fclose(file);
                return scenario_error(path, line_number, "key expects press|release");
            }
        } else {
            fclose(file);
            return scenario_error(path, line_number, "unknown command");
        }

        token = next_token(&cursor);
        if (token != NULL) {
            fclose(file);
            return scenario_error(path, line_number, "unexpected trailing text");
        }
        scenario_event_count++;
    }

    fclose(file);
    return 0;
}

void sim_scenario_apply(struct instance_t *instance, unsigned cycle)
{
    for (size_t i = 0; i < scenario_event_count; i++) {
        const sim_scenario_event_t *event = &scenario_events[i];

        if (event->cycle != cycle) {
            continue;
        }
        switch (event->kind) {
        case SIM_SCENARIO_POWER:
            scenario_power_on = event->value;
            if (g_sim.verbose) {
                sim_trace_printf("[sim] power %s", event->value ? "on" : "off");
            }
            break;
        case SIM_SCENARIO_UART: {
            struct fifo_t *rx = uart_rx_fifo[event->channel];
            uint16_t written = 0;

            if (rx != NULL) {
                written = fifoBuf_putData(rx, event->data, event->len);
            }
            if (instance->pipe_uart[event->channel].buf_ptr != NULL) {
                fifoBuf_putByte(&instance->pipe_uart[event->channel],
                                IRQ_UART_RX_TM_OUT);
            }
            if (g_sim.verbose) {
                sim_trace_printf("[sim] uart rx ch=%u len=%u written=%u",
                                 event->channel, event->len, written);
            }
            break;
        }
        case SIM_SCENARIO_RELAY_FEEDBACK:
            scenario_relay_off = (uint8_t)!event->value;
            if (g_sim.verbose) {
                sim_trace_printf("[sim] relay_feedback %s",
                                 event->value ? "on" : "off");
            }
            break;
        case SIM_SCENARIO_COVER:
            scenario_cover_closed = event->value;
            if (g_sim.verbose) {
                sim_trace_printf("[sim] cover %s", event->value ? "closed" : "open");
            }
            break;
        case SIM_SCENARIO_KEY:
            scenario_key_pressed = event->value;
            if (g_sim.verbose) {
                sim_trace_printf("[sim] key %s", event->value ? "press" : "release");
            }
            break;
        default:
            break;
        }
    }
}

int sim_scenario_power_on(void) { return scenario_power_on; }
int sim_scenario_relay_is_off(void) { return scenario_relay_off; }
int sim_scenario_cover_closed(void) { return scenario_cover_closed; }
int sim_scenario_key_pressed(void) { return scenario_key_pressed; }
int sim_scenario_key_released(void) { return !scenario_key_pressed; }

int sim_script_open(void)
{
    if (g_sim.uart_tx_path != NULL) {
        uart_tx_file = fopen(g_sim.uart_tx_path, "wb");
        if (uart_tx_file == NULL) {
            perror(g_sim.uart_tx_path);
            return -1;
        }
    }
    if (g_sim.uart_tx_hex_path != NULL) {
        uart_tx_hex_file = fopen(g_sim.uart_tx_hex_path, "w");
        if (uart_tx_hex_file == NULL) {
            perror(g_sim.uart_tx_hex_path);
            sim_script_close();
            return -1;
        }
    }
    return 0;
}

void sim_script_close(void)
{
    if (uart_tx_file != NULL) {
        fclose(uart_tx_file);
        uart_tx_file = NULL;
    }
    if (uart_tx_hex_file != NULL) {
        fclose(uart_tx_hex_file);
        uart_tx_hex_file = NULL;
    }
}

void sim_uart_bind(uint8_t channel, void *tx_fifo, void *rx_fifo)
{
    if (channel < SIM_UART_CHANNELS) {
        uart_tx_fifo[channel] = tx_fifo;
        uart_rx_fifo[channel] = rx_fifo;
    }
}

static void uart_emit(uint8_t byte)
{
    if (uart_tx_file != NULL) {
        fputc(byte, uart_tx_file);
    }
    if (uart_tx_hex_file != NULL) {
        fprintf(uart_tx_hex_file, "%02x\n", byte);
    }
}

void sim_uart_tx_byte(uint8_t byte, unsigned index)
{
    if (index == ND_UART_RS4851) {
        uart_emit(byte);
    }
}

void sim_uart_drain(void)
{
    for (uint8_t channel = 0; channel < SIM_UART_CHANNELS; channel++) {
        struct fifo_t *tx = uart_tx_fifo[channel];

        if (tx == NULL) {
            continue;
        }
        while (fifoBuf_getUsed(tx) > 0) {
            uint8_t byte = fifoBuf_getByte(tx);

            if (channel == UART_RS4851_CHL) {
                uart_emit(byte);
            }
        }
    }
    if (uart_tx_file != NULL) {
        fflush(uart_tx_file);
    }
    if (uart_tx_hex_file != NULL) {
        fflush(uart_tx_hex_file);
    }
    if (g_sim.verbose) {
        for (uint8_t channel = 0; channel < SIM_UART_CHANNELS; channel++) {
            if (uart_rx_fifo[channel] != NULL) {
                uint16_t left = fifoBuf_getUsed(uart_rx_fifo[channel]);

                if (left > 0) {
                    sim_trace_printf("[sim] uart rx ch=%u pending=%u", channel,
                                     left);
                }
            }
        }
    }
}
