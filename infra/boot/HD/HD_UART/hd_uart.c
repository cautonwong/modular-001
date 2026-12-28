/*!
 * \file      hd_uart.c
 *
 * \brief     hd_uart implementation
 *
 * \endcode
 *
 * \author	  hxiii
 */
#ifndef _HD_UART_C_
#define _HD_UART_C_
/* Include ----------------------------------------------------------------------*/
#include "target.h"
#include "HD_Includes.h"
#include "hd_uart_typedef.h"
/* Variables --------------------------------------------------------------------*/

/* Const ------------------------------------------------------------------------*/
const HD_UART_API_t g_stUartApi = 
{
    HD_UART_InitPwrOn,
    HD_UART_InitPwrDown,
    HD_HART_Config,
    HD_HART_Send,
    HD_HART_ISR,
    HD_UART_EnableTx,
    HD_UART_EnableRx,
    HD_UART_TimeProc,
    HD_UART_GetRcvData,
    HD_UART_ClrRcvStatus,
    HD_UART_GetSendStatus,
};
/* End --------------------------------------------------------------------------*/
void HD_UART_InitPwrOn(void)
{
    HD_HART_Config(UART_COM, UART_9600BPS);
    for(HD_UART_PhyChnl_e Cnt = PHY_UART0; Cnt < PHY_CHNL_MAX; Cnt++)
    {
        s_stUartx[Cnt].SndSts = UART_SEND_DONE;
        s_stUartx[Cnt].RcvSts = UART_IDLE;
        s_stUartx[Cnt].HPtr = 0;
        s_stUartx[Cnt].Len = 0;
        s_stUartx[Cnt].RxPtr = 0;
        s_stUartx[Cnt].RxLen = 0;
    }
}

void HD_UART_InitPwrDown(void)
{
    UART_TypeDef *pUartX;
    
    for(uint8_t Cnt = PHY_UART0; Cnt < PHY_CHNL_MAX; Cnt++)
    {
        if (pUartXMap[Cnt] == 0)
        {
            continue;
        }
        pUartX = (UART_TypeDef *)pUartXMap[Cnt];
        UART_DeInit(pUartX);
    }
}

HD_UART_PhyChnl_e HD_UART_Chnl_Remap(HD_UART_Chnl_e AbsUartx)
{
    HD_UART_PhyChnl_e PhyUartx = PHY_UART0;
    
    switch(AbsUartx)
    {
        case UART_COM:
        {
            PhyUartx = PHY_UART4;
        }break;
        case UART_RS485:
        {
            PhyUartx = PHY_UART0;
        }break;
        default:
        {
            PhyUartx = PHY_UART0;
        }break;
    }
    
    return (PhyUartx);
}

void HD_HART_Config(HD_UART_Chnl_e AbsUartx, HD_UART_Baud_e Baud)
{
    HD_UART_PhyChnl_e PhyUartx;
    UART_TypeDef *pUartX;
    UART_InitType InitStruct;
    /* get physical uartX-------------------------------------*/
    PhyUartx = HD_UART_Chnl_Remap(AbsUartx);
    if (((uint32_t)PhyUartx >= (uint32_t)PHY_CHNL_MAX) || (pUartXMap[PhyUartx] == 0))
    {
        return;
    }
    pUartX = (UART_TypeDef *)pUartXMap[PhyUartx];
    /* config uartX-------------------------------------------*/
    switch (Baud)
    {
        case UART_9600BPS:
        {
            InitStruct.Baudrate = 9600u;
        }break;
        default:
        {
            InitStruct.Baudrate = 9600u;
        }break;
    }
    InitStruct.FirstBit = UART_FIRSTBIT_LSB;
    InitStruct.Mode = UART_MODE_TX | UART_MODE_RX;

    InitStruct.Parity = UART_PARITY_EVEN_LIB;
    InitStruct.WordLen = UART_WORDLEN_9B;
    
    UART_Init(pUartX, &InitStruct);
    UART_ClearINTStatus(pUartX, UART_INTSTS_TXDONE | UART_INTSTS_RX);
    UART_INTConfig(pUartX, UART_INT_TXDONE | UART_INT_RX, ENABLE);
    switch(PhyUartx)
    {
        case PHY_UART0:
        {
            CORTEX_SetPriority_ClearPending_EnableIRQ(UART0_IRQn, 3);
        }break;

        case PHY_UART4:
        {
            CORTEX_SetPriority_ClearPending_EnableIRQ(UART4_IRQn, 3);
        }break;

        default:
        {
        }break;
    }
    
    UART_Cmd(pUartX, UART_MODE_TX | UART_MODE_RX, ENABLE);
}

void HD_HART_Send(HD_UART_Chnl_e AbsUartx, uint8_t* pBuff, uint16_t DataLen, void (*Hook)(void))
{
    HD_UART_PhyChnl_e PhyUartx;
    UART_TypeDef *pUartX;
    HD_UARTx_Def_t *pstUartCtrl;
    /* get physical uartX-------------------------------------*/
    PhyUartx = HD_UART_Chnl_Remap(AbsUartx);
    if (((uint32_t)PhyUartx >= (uint32_t)PHY_CHNL_MAX)
        || (pUartXMap[PhyUartx] == 0) || (pBuff == 0)
        || (DataLen == 0u) || (DataLen > HD_UART_BUFF_LENGTH))
    {
        return;
    }
    pUartX = (UART_TypeDef *)pUartXMap[PhyUartx];
    pstUartCtrl = &s_stUartx[PhyUartx];
    /* init uartX_Ctrl before send----------------------------*/
    pstUartCtrl->HPtr = 0;
    pstUartCtrl->Len = DataLen;
    pstUartCtrl->RxPtr = 0;
    pstUartCtrl->RxLen = 0;
    memcpy(pstUartCtrl->pBuff, pBuff, DataLen);
    pstUartCtrl->SndSts = UART_SENDING;
	pstUartCtrl->RcvSts = UART_IDLE;
    if(PNULL == Hook)
    {
        pstUartCtrl->Hook = HD_UART_WeakHook;
    }
    else
    {
        pstUartCtrl->Hook = Hook;
    }
    /* put data into shift register---------------------------*/
	UART_Cmd(pUartX, UART_MODE_TX, ENABLE);
	UART_Cmd(pUartX, UART_MODE_RX, DISABLE);
    pUartX->DATA = pstUartCtrl->pBuff[0];
}

void HD_HART_ISR(HD_UART_Chnl_e AbsUartx)
{
    HD_UART_PhyChnl_e PhyUartx;
    UART_TypeDef *pUartX;
    HD_UARTx_Def_t *pstUartCtrl;
    /* get physical uartX-------------------------------------*/
    PhyUartx = HD_UART_Chnl_Remap(AbsUartx);
    if (((uint32_t)PhyUartx >= (uint32_t)PHY_CHNL_MAX) || (pUartXMap[PhyUartx] == 0))
    {
        return;
    }
    pUartX = (UART_TypeDef *)pUartXMap[PhyUartx];
    pstUartCtrl = &s_stUartx[PhyUartx];
    /* data process-------------------------------------------*/
    if(UART_GetINTStatus(pUartX, UART_INTSTS_TXDONE))
    {
        UART_ClearINTStatus(pUartX, UART_INTSTS_TXDONE);
        if(++pstUartCtrl->HPtr < pstUartCtrl->Len)
        {
            pUartX->DATA = pstUartCtrl->pBuff[pstUartCtrl->HPtr];
        }
        else
        {
            pstUartCtrl->HPtr = 0;
            pstUartCtrl->SndSts = UART_SEND_DONE;
            if(pstUartCtrl->Hook != PNULL)
            {
                pstUartCtrl->Hook();
            }
			UART_Cmd(pUartX, UART_MODE_RX, ENABLE);
			UART_Cmd(pUartX, UART_MODE_TX, DISABLE);
        }
    }
    if(UART_GetINTStatus(pUartX, UART_INTSTS_RX))
    {
        UART_ClearINTStatus(pUartX, UART_INTSTS_RX);
        if(pstUartCtrl->RxPtr >= HD_UART_BUFF_LENGTH)
        {
            pstUartCtrl->RxPtr = 0;
        }
		if((pstUartCtrl->Timeout > 0) || (0 == pstUartCtrl->RxPtr))
		{
            pstUartCtrl->pBuff[pstUartCtrl->RxPtr++] = pUartX->DATA;
			pstUartCtrl->RcvSts = UART_RCVING;
	    }
        switch(AbsUartx)
        {
            case UART_RS485:
            {
                pstUartCtrl->Timeout = UART_DLY_500MS;
            }break;

            default:
            {
                pstUartCtrl->Timeout = UART_DLY_500MS;
            }break;
        }
    }
//    UART_ClearINTStatus(pUartX, UART_INTSTS_Msk);
}

void HD_UART_EnableTx(HD_UART_Chnl_e AbsUartx, HD_System_Ctrl_e En)
{
    HD_UART_PhyChnl_e PhyUartx;
    UART_TypeDef *pUartX;
    /* get physical uartX-------------------------------------*/
    PhyUartx = HD_UART_Chnl_Remap(AbsUartx);
    if (((uint32_t)PhyUartx >= (uint32_t)PHY_CHNL_MAX)
        || (pUartXMap[PhyUartx] == 0))
    {
        return;
    }
    pUartX = (UART_TypeDef *)pUartXMap[PhyUartx];
    /* config-------------------------------------------------*/
    UART_Cmd(pUartX, UART_MODE_TX, En);
}

void HD_UART_EnableRx(HD_UART_Chnl_e AbsUartx, HD_System_Ctrl_e En)
{
    HD_UART_PhyChnl_e PhyUartx;
    UART_TypeDef *pUartX;
    /* get physical uartX-------------------------------------*/
    PhyUartx = HD_UART_Chnl_Remap(AbsUartx);
    if (((uint32_t)PhyUartx >= (uint32_t)PHY_CHNL_MAX)
        || (pUartXMap[PhyUartx] == 0))
    {
        return;
    }
    pUartX = (UART_TypeDef *)pUartXMap[PhyUartx];
    /* config-------------------------------------------------*/
    UART_Cmd(pUartX, UART_MODE_RX, En);
}

void HD_UART_TimeProc(void)
{
    for(uint8_t Cnt = 0; Cnt < PHY_CHNL_MAX; Cnt++)
    {
	    if(s_stUartx[Cnt].Timeout > 0)
	    {
	        s_stUartx[Cnt].Timeout -= 1;
			if(0 == s_stUartx[Cnt].Timeout)
			{
	            s_stUartx[Cnt].RcvSts = UART_RCV_DONE;
	            s_stUartx[Cnt].RxLen = s_stUartx[Cnt].RxPtr;
	            s_stUartx[Cnt].RxPtr = 0;
			}
	    }
    }
}

HD_UART_BuffStatus_e HD_UART_GetSendStatus(HD_UART_Chnl_e AbsUartx)
{
    HD_UART_PhyChnl_e PhyUartx;
    HD_UARTx_Def_t *pstUartCtrl;
    HD_UART_BuffStatus_e Status;
    /* get physical uartX-------------------------------------*/
    PhyUartx = HD_UART_Chnl_Remap(AbsUartx);
    pstUartCtrl = &s_stUartx[PhyUartx];
    
    if(pstUartCtrl->SndSts != UART_SEND_DONE)
    {
        Status = UART_BUSY;
    }
    else
    {
        Status = UART_BUFFEMPTY;
    }
    
    return (Status);
}

HD_UART_BuffStatus_e HD_UART_GetRcvData(HD_UART_Chnl_e AbsUartx, uint8_t *pSrcBuff, uint16_t *pLen)
{
    HD_UART_PhyChnl_e PhyUartx;
    HD_UARTx_Def_t *pstUartCtrl;
	HD_UART_BuffStatus_e BuffSts;
    /* get physical uartX-------------------------------------*/
    PhyUartx = HD_UART_Chnl_Remap(AbsUartx);
    if (((uint32_t)PhyUartx >= (uint32_t)PHY_CHNL_MAX)
        || (pSrcBuff == 0) || (pLen == 0))
    {
        return UART_BUFFEMPTY;
    }
    pstUartCtrl = &s_stUartx[PhyUartx];
	BuffSts = UART_BUFFEMPTY;
    if(UART_RCV_DONE == pstUartCtrl->RcvSts)
    {
        uint16_t len = pstUartCtrl->RxLen;
        if (len > HD_UART_BUFF_LENGTH)
        {
            len = HD_UART_BUFF_LENGTH;
        }
        BuffSts = UART_BUFFFULL;
		memcpy(pSrcBuff, pstUartCtrl->pBuff, len);
		*pLen  = len;
        pstUartCtrl->RxLen = 0;
        pstUartCtrl->RxPtr = 0;
        pstUartCtrl->RcvSts = UART_IDLE;
    }
	
	return (BuffSts);
}

void HD_UART_ClrRcvStatus(HD_UART_Chnl_e AbsUartx)
{
    HD_UART_PhyChnl_e PhyUartx;
    HD_UARTx_Def_t *pstUartCtrl;
    /* get physical uartX-------------------------------------*/
    PhyUartx = HD_UART_Chnl_Remap(AbsUartx);
    if ((uint32_t)PhyUartx >= (uint32_t)PHY_CHNL_MAX)
    {
        return;
    }
    pstUartCtrl = &s_stUartx[PhyUartx];

	pstUartCtrl->RcvSts = UART_IDLE;
    pstUartCtrl->RxLen = 0;
    pstUartCtrl->RxPtr = 0;
}

void HD_UART_WeakHook(void)
{
    
}

#endif
