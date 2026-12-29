#include "board_transport.h"
#include "board_state.h"

#include "cpu_surport.h"
#include "target.h"
#include "components/core/types/type_def.h"
#include "core_cm0.h"
#include "v85xxp_system.h"
#include "lib_dma.h"
#include "infra/soc/v85xxp/v8500/nd_v8500_transport.h"


#if ND_BOARD_UART_MODE == ND_BOARD_MODE_IRQ

static void uart_rx_isr(void *para)
{
    nd_idis_uart_irq_t *unit = (nd_idis_uart_irq_t *)para;
    uint8_t byte;

    if (unit != NULL && mcu_uart_recive_byte(&byte, unit->index)) {
        nd_board_uart_rx_isr(&unit->rx, byte);
    }
}

static void uart_tx_isr(void *para)
{
    nd_idis_uart_irq_t *unit = (nd_idis_uart_irq_t *)para;

    if (unit != NULL) {
        nd_board_op_complete(&unit->tx, ND_BOARD_OK);
    }
}

void nd_board_uart_irq_init(nd_idis_board_state_t *state, size_t index,
                            const void *config)
{
    struct isr_reg_ctx_t reg;
    nd_idis_uart_irq_t *unit;

    if (state == NULL || index >= ND_BOARD_UART_CHANNELS) {
        return;
    }
    unit = &state->uart[index];
    unit->index = (uint8_t)index;
    nd_board_uart_rx_init(&unit->rx);
    (void)nd_board_op_init(&unit->tx);

    reg.IsrFunctionRegister = uart_rx_isr;
    reg.para = unit;
    reg.irq_index = 0;
    (void)Isr_handle_regsit(&reg, IRQ_UART0_RX + (index << 1));

    reg.IsrFunctionRegister = uart_tx_isr;
    reg.para = unit;
    reg.irq_index = 0;
    (void)Isr_handle_regsit(&reg, IRQ_UART0_TX + (index << 1));

    (void)mcu_uart_init((void *)config, (uint8_t)index, 0);
    mcu_uart_recive_enable(1, index);
}

void nd_board_uart_irq_tx_enable(nd_idis_board_state_t *state, size_t index,
                                 uint8_t enable)
{
    (void)state;
    if (index < ND_BOARD_UART_CHANNELS) {
        mcu_uart_send_enable(enable != 0 ? 1 : 0, index);
    }
}

void nd_board_uart_irq_rx_enable(nd_idis_board_state_t *state, size_t index,
                                 uint8_t enable)
{
    (void)state;
    if (index < ND_BOARD_UART_CHANNELS) {
        mcu_uart_recive_enable(enable != 0 ? 1 : 0, index);
    }
}

int nd_board_uart_irq_write(nd_idis_board_state_t *state, size_t index,
                            uint8_t byte)
{
    if (state == NULL || index >= ND_BOARD_UART_CHANNELS) {
        return -1;
    }
    nd_board_op_reset(&state->uart[index].tx);
    return mcu_uart_send_byte(byte, index) ? 0 : -1;
}

int nd_board_uart_irq_tx_done(nd_idis_board_state_t *state, size_t index)
{
    if (state == NULL || index >= ND_BOARD_UART_CHANNELS) {
        return 0;
    }
    return nd_board_op_take(&state->uart[index].tx);
}

int nd_board_uart_irq_read(nd_idis_board_state_t *state, size_t index,
                           uint8_t *byte)
{
    if (state == NULL || index >= ND_BOARD_UART_CHANNELS) {
        return -1;
    }
    return nd_board_uart_rx_read(&state->uart[index].rx, byte,
                              ND_BOARD_UART_RX_TIMEOUT_US)
               == ND_BOARD_OK
           ? 0
           : -1;
}

int nd_board_uart_irq_rx_done(nd_idis_board_state_t *state, size_t index)
{
    if (state == NULL || index >= ND_BOARD_UART_CHANNELS) {
        return 0;
    }
    return nd_board_uart_rx_statue(&state->uart[index].rx);
}

#endif

#if ND_BOARD_SPI_MODE == ND_BOARD_MODE_DMA

#define ND_BOARD_SPI_DMA_TX_CH DMA_CHANNEL_2
#define ND_BOARD_SPI_DMA_RX_CH DMA_CHANNEL_3



static void spi_dma_isr(void *para)
{
    nd_idis_board_state_t *state = (nd_idis_board_state_t *)para;
    nd_board_spi_dma_t *dma;

    if (state == NULL || state->active_dma == NULL) {
        return;
    }
    dma = state->active_dma;
    if (DMA_GetINTStatus(DMA_INTSTS_C2DA)) {
        DMA_ClearINTStatus(DMA_INTSTS_C2DA);
        DMA_INTConfig(DMA_INT_C2DA, DISABLE);
        nd_board_spi_dma_tx_done(dma);
    }
    if (DMA_GetINTStatus(DMA_INTSTS_C3DA)) {
        DMA_ClearINTStatus(DMA_INTSTS_C3DA);
        DMA_INTConfig(DMA_INT_C3DA, DISABLE);
        nd_board_spi_dma_rx_done(dma);
    }
    if (dma->tx_active == 0 && dma->rx_active == 0) {
        nd_v8500_dma_spi_stop();
    }
}

void nd_board_spi_dma_hw_active(void *ctx, nd_board_spi_dma_t *dma)
{
    nd_idis_board_state_t *state = (nd_idis_board_state_t *)ctx;

    if (state != NULL) {
        state->active_dma = dma;
    }
}

int nd_board_spi_dma_hw_start(void *ctx, const uint8_t *tx, uint8_t *rx,
                              uint16_t len)
{
    nd_idis_board_state_t *state = (nd_idis_board_state_t *)ctx;
    DMA_InitType cfg;

    if (state == NULL) {
        return -1;
    }
    if (state->spi_dma_ready == 0) {
        struct isr_reg_ctx_t reg;

        reg.IsrFunctionRegister = spi_dma_isr;
        reg.para = state;
        reg.irq_index = 0;
        (void)Isr_handle_regsit(&reg, IRQ_DMA);
        state->spi_dma_ready = 1;
    }

    DMA_DeInit(ND_BOARD_SPI_DMA_TX_CH);
    DMA_DeInit(ND_BOARD_SPI_DMA_RX_CH);

    if (rx != NULL) {
        nd_v8500_dma_spi_config(&cfg, (uint32_t)(uintptr_t)&SPI2->RXDAT,
                       (uint32_t)(uintptr_t)rx, len, DMA_REQSRC_SPI2RX,
                       DMA_SRCADDRMODE_FIX, DMA_DESTADDRMODE_PEND);
        DMA_Init(&cfg, ND_BOARD_SPI_DMA_RX_CH);
        DMA_INTConfig(DMA_INT_C3DA, ENABLE);
    }
    if (tx != NULL) {
        nd_v8500_dma_spi_config(&cfg, (uint32_t)(uintptr_t)tx,
                       (uint32_t)(uintptr_t)&SPI2->TXDAT, len,
                       DMA_REQSRC_SPI2TX, DMA_SRCADDRMODE_PEND,
                       DMA_DESTADDRMODE_FIX);
        DMA_Init(&cfg, ND_BOARD_SPI_DMA_TX_CH);
        DMA_INTConfig(DMA_INT_C2DA, ENABLE);
    }

    NVIC_EnableIRQ(DMA_IRQn);
    if (rx != NULL) {
        DMA_Cmd(ND_BOARD_SPI_DMA_RX_CH, ENABLE);
    }
    if (tx != NULL) {
        DMA_Cmd(ND_BOARD_SPI_DMA_TX_CH, ENABLE);
    }
    return 0;
}

void nd_board_spi_dma_hw_stop(void)
{
    nd_v8500_dma_spi_stop();
}

void nd_board_spi_dma_hw_wait_idle(void)
{
    nd_v8500_spi_wait_idle();
}

#else

int nd_board_spi_dma_hw_start(void *ctx, const uint8_t *tx, uint8_t *rx,
                              uint16_t len)
{
    (void)ctx;
    (void)tx;
    (void)rx;
    (void)len;
    return -1;
}

void nd_board_spi_dma_hw_stop(void)
{
}

void nd_board_spi_dma_hw_wait_idle(void)
{
}

#endif
