#include "targets/energy_control/rn8615_dualcore/board/board.h"

#include "infra/soc/renergy/rn8615/soc.h"

/* Both images define the blob at the same shared-SRAM address. Core 0
 * initializes it; Core 1 only attaches. The bank is non-cacheable for both
 * cores, so the IPC hooks below need no cache maintenance. */
__attribute__((section(".shared_ipc_sram"), aligned(64)))
nd_amp_ipc_storage_t board_shared_ipc;

static void console_pins_init(void)
{
    (void)nd_rn8615_gpio_config(BOARD_CONSOLE_PORT, (uint8_t)BOARD_CONSOLE_RX_PIN,
                                ND_RN8615_GPIO_ALT, (uint8_t)BOARD_CONSOLE_AF);
    (void)nd_rn8615_gpio_config(BOARD_CONSOLE_PORT, (uint8_t)BOARD_CONSOLE_TX_PIN,
                                ND_RN8615_GPIO_ALT, (uint8_t)BOARD_CONSOLE_AF);
}

void board_init(void)
{
    console_pins_init();
    (void)nd_rn8615_uart_init(BOARD_CONSOLE_UART, BOARD_CONSOLE_BAUD);
    (void)nd_rn8615_lvd_enable();
#if defined(ND_RN8615_CORE1)
    (void)nd_rn8615_mailbox_core1_link();
#endif
    /* The bare-metal entry and the RTOS timer both need a live tick source.
     * FreeRTOS re-programs the compare register in its own setup hook. */
    (void)nd_rn8615_lptim_start(0u);
    nd_rn8615_irq_global_enable(1);
    /* Independent fail-safe: the polling entries kick it from task context. */
    nd_rn8615_wdt_start(2000u);
}

uint32_t board_hold_up_ms(void)
{
    return BOARD_HOLDUP_MS;
}

uint32_t board_monotonic_ticks(void)
{
    return nd_rn8615_lptim_raw();
}

uint32_t board_sample_current_milliamp(uint32_t tick)
{
    uint32_t phase = tick % 1000u;

    return BOARD_SAMPLE_MIN_MA
           + (BOARD_SAMPLE_MAX_MA - BOARD_SAMPLE_MIN_MA) * phase / 999u;
}

void board_console_write(const char *text)
{
    const char *cursor = text;

    while (*cursor != '\0') {
        (void)nd_rn8615_uart_write(BOARD_CONSOLE_UART,
                                   (const uint8_t *)cursor, 1u);
        cursor++;
    }
}

int board_console_read_byte(uint8_t *byte)
{
    return nd_rn8615_uart_try_read(BOARD_CONSOLE_UART, byte);
}

void board_watchdog_kick(void)
{
    nd_rn8615_wdt_kick();
}

int board_core1_release(void)
{
    return nd_rn8615_core1_release();
}

int board_core1_hold(void)
{
    return nd_rn8615_core1_hold();
}

int board_lvd_active(void)
{
    return nd_rn8615_lvd_triggered();
}

/* AMP doorbell: core 0 sets OUT_FULL, core 1 sets IN_FULL. The peer clears
 * the bit in its poll loop, so the ring payload stays authoritative. */
void nd_port_ipc_doorbell_ring(void)
{
#if defined(ND_RN8615_CORE1)
    nd_rn8615_mailbox_core1_post();
#else
    nd_rn8615_mailbox_core0_post();
#endif
}

void nd_port_ipc_dcache_clean(void *address, uint32_t bytes)
{
    (void)address;
    (void)bytes;
}

void nd_port_ipc_dcache_inv(void *address, uint32_t bytes)
{
    (void)address;
    (void)bytes;
}
