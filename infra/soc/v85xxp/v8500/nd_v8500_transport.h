#ifndef ND_V8500_TRANSPORT_H
#define ND_V8500_TRANSPORT_H

#include <stdint.h>

#include "cpu_surport.h"
#include "lib_dma.h"
#include "target.h"
#include "v85xxp_system.h"

#define ND_V8500_SPI_DMA_TX_CH DMA_CHANNEL_2
#define ND_V8500_SPI_DMA_RX_CH DMA_CHANNEL_3
#define ND_V8500_SPI_TIMEOUT_US 20000u

void nd_board_watchdog_kick(void);

static inline int nd_v8500_dma_spi_config(void *raw_cfg, uint32_t src,
                                          uint32_t dst, uint16_t len,
                                          uint32_t request,
                                          uint32_t src_mode,
                                          uint32_t dst_mode)
{
    DMA_InitType *cfg = (DMA_InitType *)raw_cfg;

    if (cfg == NULL || len == 0u || len > 256u) {
        return -1;
    }
    cfg->DestAddr = dst;
    cfg->SrcAddr = src;
    cfg->FrameLen = 0;
    cfg->PackLen = (uint8_t)(len - 1u);
    cfg->ContMode = DMA_CONTMODE_DISABLE;
    cfg->TransMode = DMA_TRANSMODE_PACK;
    cfg->ReqSrc = request;
    cfg->DestAddrMode = dst_mode;
    cfg->SrcAddrMode = src_mode;
    cfg->TransSize = DMA_TRANSSIZE_BYTE;
    return 0;
}

static inline void nd_v8500_dma_spi_stop(void)
{
    DMA_StopTransmit(ND_V8500_SPI_DMA_TX_CH, ENABLE);
    DMA_Cmd(ND_V8500_SPI_DMA_TX_CH, DISABLE);
    DMA_INTConfig(DMA_INT_C2DA, DISABLE);
    DMA_ClearINTStatus(DMA_INTSTS_C2DA);
    DMA_StopTransmit(ND_V8500_SPI_DMA_RX_CH, ENABLE);
    DMA_Cmd(ND_V8500_SPI_DMA_RX_CH, DISABLE);
    DMA_INTConfig(DMA_INT_C3DA, DISABLE);
    DMA_ClearINTStatus(DMA_INTSTS_C3DA);
    DMA_StopTransmit(ND_V8500_SPI_DMA_TX_CH, DISABLE);
    DMA_StopTransmit(ND_V8500_SPI_DMA_RX_CH, DISABLE);
}

static inline void nd_v8500_spi_wait_idle(void)
{
    uint32_t timeout = ND_V8500_SPI_TIMEOUT_US;

    while (timeout > 0u) {
        if ((SPI2->MISC_ & SPI_MISC_BSY_Msk) == 0
            && (SPI2->MISC_ & SPI_MISC_TFE) != 0) {
            return;
        }
        timeout--;
        if ((timeout % 64u) == 0u) {
            nd_board_watchdog_kick();
        }
        (void)mcu_delay_us(1);
    }
}

#endif
