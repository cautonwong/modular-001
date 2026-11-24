#include "unity.h"

#include <string.h>
#include <time.h>

#include "cpu_surport.h"
#include "lib_pmu.h"
#include "targets/idis_ip_meter/app/board_ports.h"
#include "targets/idis_ip_meter/board/board_eeprom.h"
#include "targets/idis_ip_meter/board/board_flash.h"
#include "targets/idis_ip_meter/board/board_rn8209.h"
#include "targets/idis_ip_meter/board/relay_pins.h"
#include "targets/idis_ip_meter/board/spi_driver.h"
#include "targets/idis_ip_meter/board/uart_driver.h"

#define FLASH_BYTES 4096u

static uint8_t flash_mem[FLASH_BYTES];
static uint8_t flash_opcode;
static uint32_t flash_addr;
static int flash_pp_active;
static int chip_selected;

static void reset_device(void)
{
    memset(flash_mem, 0xFF, sizeof(flash_mem));
    flash_opcode = 0;
    flash_addr = 0;
    flash_pp_active = 0;
    chip_selected = 0;
}

void nd_board_spi_bind(nd_idis_board_state_t *state)
{
    (void)state;
}

void nd_board_spi_init(nd_board_spi_t bus)
{
    (void)bus;
}

void nd_board_spi_select(nd_idis_board_state_t *state, nd_board_spi_t bus,
                         int active)
{
    (void)state;
    (void)bus;
    chip_selected = active;
    if (!active) {
        flash_pp_active = 0;
    }
}

int nd_board_spi_transfer(nd_idis_board_state_t *state, nd_board_spi_t bus,
                          const uint8_t *tx, uint8_t *rx, uint16_t len)
{
    (void)state;
    (void)bus;
    if (tx != NULL) {
        if (flash_pp_active) {
            for (uint16_t i = 0; i < len; i++) {
                if (flash_addr < FLASH_BYTES) {
                    flash_mem[flash_addr] = tx[i];
                }
                flash_addr++;
            }
            return 0;
        }
        flash_opcode = tx[0];
        flash_pp_active = 0;
        if (len >= 4
            && (flash_opcode == 0x03 || flash_opcode == 0x02
                || flash_opcode == 0x20)) {
            flash_addr = ((uint32_t)tx[1] << 16) | ((uint32_t)tx[2] << 8)
                         | (uint32_t)tx[3];
            if (flash_opcode == 0x02) {
                flash_pp_active = 1;
            } else if (flash_opcode == 0x20) {
                for (uint32_t i = 0; i < FLASH_BYTES
                                     && flash_addr + i < FLASH_BYTES; i++) {
                    flash_mem[flash_addr + i] = 0xFFu;
                }
            }
        }
        return 0;
    }
    if (rx != NULL) {
        if (flash_opcode == 0x03) {
            for (uint16_t i = 0; i < len; i++) {
                rx[i] = flash_addr < FLASH_BYTES ? flash_mem[flash_addr]
                                                 : 0xFFu;
                flash_addr++;
            }
        } else if (flash_opcode == 0x9F && len >= 3) {
            rx[0] = 0xC2;
            rx[1] = 0x20;
            rx[2] = 0x16;
        } else {
            memset(rx, 0, len);
        }
    }
    return 0;
}

void nd_spi_flash_power_set(int on)
{
    (void)on;
}

nd_eeprom_t *board_eeprom(struct nd_idis_board_state *state)
{
    (void)state;
    return NULL;
}

void board_rn8209_init(nd_idis_board_state_t *state)
{
    (void)state;
}

nd_rn8209_t *board_rn8209(void)
{
    return NULL;
}

void nd_relay_on_pulse(int active)
{
    (void)active;
}

void nd_relay_off_pulse(int active)
{
    (void)active;
}

int uart_chl_initialize(nd_idis_board_state_t *state,
                        struct uart_chl_init_t *uart_chl)
{
    (void)state;
    (void)uart_chl;
    return 0;
}

nd_idis_calibration_status_t
nd_idis_calibration_load(nd_idis_calibration_record_t *record,
                         const nd_store_t *store)
{
    (void)record;
    (void)store;
    return ND_IDIS_CALIBRATION_NONE;
}

uint8_t Isr_handle_regsit(struct isr_reg_ctx_t *isrRegctx, uint8_t irq)
{
    (void)isrRegctx;
    (void)irq;
    return 0;
}

void PMU_INTConfig(uint32_t INTMask, uint32_t NewState)
{
    (void)INTMask;
    (void)NewState;
}

uint16_t PMU_GetIOAINTStatus(uint16_t INTMask)
{
    (void)INTMask;
    return 0;
}

void PMU_ClearIOAINTStatus(uint16_t INTMask)
{
    (void)INTMask;
}

void PMU_WakeUpPinConfig(uint32_t IOAx, uint32_t Wakeup_Event)
{
    (void)IOAx;
    (void)Wakeup_Event;
}

uint8_t read_mcu_rtc(uint8_t addr, struct tm *time)
{
    (void)addr;
    (void)time;
    return 0;
}

uint8_t mcu_adc_start_once(uint8_t chl_type)
{
    (void)chl_type;
    return 0;
}

uint32_t read_mcu_adc_measure_value(uint8_t chl_type, int32_t *adc_measure)
{
    (void)chl_type;
    (void)adc_measure;
    return 0;
}

void mcu_clear_watchdog(void)
{
}

uint8_t mcu_delay_us(volatile uint16_t count)
{
    (void)count;
    return 0;
}

void setUp(void)
{
    reset_device();
}

void tearDown(void) {}

static void test_null_state_is_rejected(void)
{
    TEST_ASSERT_NULL(board_flash(NULL));
    TEST_ASSERT_NULL(board_flash_port(NULL));
    board_flash_init(NULL);
}

static void test_lazy_init_binds_state_storage(void)
{
    nd_idis_board_state_t state;
    nd_mx25l3206e_t *flash;

    memset(&state, 0, sizeof(state));
    flash = board_flash(&state);
    TEST_ASSERT_NOT_NULL(flash);
    TEST_ASSERT_EQUAL_PTR(flash, state.flash);
    TEST_ASSERT_EQUAL_PTR(&state.flash_storage, (void *)flash);
    TEST_ASSERT_EQUAL_PTR(flash, board_flash(&state));
}

static void test_two_states_have_independent_flash(void)
{
    nd_idis_board_state_t first;
    nd_idis_board_state_t second;

    memset(&first, 0, sizeof(first));
    memset(&second, 0, sizeof(second));
    TEST_ASSERT_TRUE(board_flash(&first) != board_flash(&second));
    TEST_ASSERT_EQUAL_PTR(&first.flash_storage, (void *)first.flash);
    TEST_ASSERT_EQUAL_PTR(&second.flash_storage, (void *)second.flash);
}

static void test_store_port_is_bound_to_state(void)
{
    nd_idis_board_state_t state;

    memset(&state, 0, sizeof(state));
    board_flash_init(&state);
    TEST_ASSERT_NOT_NULL(state.flash);
    TEST_ASSERT_EQUAL_PTR(nd_sector_store_port(&state.flash_store),
                          board_flash_port(&state));
}

static void test_store_read_write_traverse_the_bound_state(void)
{
    nd_idis_board_state_t state;
    nd_store_t *port;
    uint8_t first[4] = { 1, 2, 3, 4 };
    uint8_t second[4] = { 9, 8, 7, 6 };
    uint8_t readback[4] = { 0 };

    memset(&state, 0, sizeof(state));
    board_flash_init(&state);
    port = board_flash_port(&state);
    TEST_ASSERT_NOT_NULL(port);

    TEST_ASSERT_EQUAL_INT(0, nd_store_write(port, 0, first, sizeof(first)));
    TEST_ASSERT_EQUAL_INT(0, nd_store_read(port, 0, readback, sizeof(readback)));
    TEST_ASSERT_EQUAL_MEMORY(first, readback, sizeof(first));

    TEST_ASSERT_EQUAL_INT(0, nd_store_write(port, 0, second, sizeof(second)));
    memset(readback, 0, sizeof(readback));
    TEST_ASSERT_EQUAL_INT(0, nd_store_read(port, 0, readback, sizeof(readback)));
    TEST_ASSERT_EQUAL_MEMORY(second, readback, sizeof(second));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_null_state_is_rejected);
    RUN_TEST(test_lazy_init_binds_state_storage);
    RUN_TEST(test_two_states_have_independent_flash);
    RUN_TEST(test_store_port_is_bound_to_state);
    RUN_TEST(test_store_read_write_traverse_the_bound_state);
    return UNITY_END();
}
