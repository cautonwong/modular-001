
#include "target.h"
#include "target_isr.h"
#include "lib_conf.h"
#include "targets/metering/stategrid_single/board/pin_ops.h"
#include "cpu_surport.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include "targets/metering/stategrid_single/board/relay_config.h"
#include "targets/metering/stategrid_single/board/board_state.h"
#include "targets/metering/stategrid_single/app/driver_entry.h"


#define IS_ACPOWER_OFF  1






#define Isr_Function (stategrid_board_root()->isr_table)

static __attribute__((noinline)) void isr_dispatch(uint8_t irq)
{
    struct isr_reg_ctx_t *entry = &Isr_Function[irq];

    if ((entry->IsrFunctionRegister) && (entry->irq_index == irq))
    {
        entry->IsrFunctionRegister(entry->para);
    }
}

static UART_TypeDef *const uart_irq_ports[6] = {
    UART0, UART1, UART2, UART3, UART4, UART5,
};

static __attribute__((noinline)) void uart_irq_handle(uint8_t uart_index)
{
    UART_TypeDef *uart = uart_irq_ports[uart_index];
    uint8_t irq_tx = (uint8_t)(IRQ_UART0_TX + (uart_index << 1));
    uint8_t irq_rx = (uint8_t)(irq_tx + 1u);

    if (uart->INTSTS & UART_INTSTS_TXDONEIF)
    {
        isr_dispatch(irq_tx);
        uart->INTSTS = UART_INTSTS_TXDONEIF;
    }
    if (uart->INTSTS & UART_INTSTS_RXIF)
    {
        isr_dispatch(irq_rx);
        uart->INTSTS = UART_INTSTS_RXIF;
    }
    if (uart->INTSTS & 0x00000062)
    {
        uart->INTSTS = 0x00000062;
    }
}

uint8_t Isr_handle_regsit(struct isr_reg_ctx_t *isrRegctx , uint8_t irq)
{
   if(irq<IRQ_NUM)
   {
      if(isrRegctx->IsrFunctionRegister != 0)
      {
          struct isr_reg_ctx_t *dst = &Isr_Function[irq];
          dst->IsrFunctionRegister = isrRegctx->IsrFunctionRegister;
          dst->para = isrRegctx->para;
          dst->irq_index = irq;
          return 1;
      }
   }
   return 0;
}


/**
  * @brief  This function handles SVCall exception.
  * @param  None
  * @retval None
  */
void SVC_Handler(void)
{
#if RESET_INFO    
    resetinfo_file = 4;
    //resetinfo_line = 4;
#endif       
}

/**
  * @brief  This function handles PendSVC exception.
  * @param  None
  * @retval None
  */
void PendSV_Handler(void)
{
#if RESET_INFO    
    resetinfo_file = 3;
    //resetinfo_line = 3;
#endif      
}



/*******************************************************************************
* Function Name  : SysTick_Handler
* Description    : This function handles SysTick_Handler.
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/
void HardFault_Handler(void)
{
    __asm("MOV R0, LR");
    __asm("MOVS R1, #0x04");
    /* »ñÈ¡SP´úÂëÎ´Íê³É,µ÷ÊÔÊ±ÇëÊÖ¶¯²é¿´MSP»òPSPµÄÄÚÈÝ.*/
#if RESET_INFO    
    resetinfo_file = 1;
    //resetinfo_line = 1;
#endif    
    
    NVIC_SystemReset();  /* Ö±½Ó¸´Î»CM3¼°ÍâÎ§µçÂ· */
}

/*******************************************************************************
* Function Name  : SysTick_Handler
* Description    : This function handles SysTick_Handler.
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/
void NMI_Handler(void)
{
#if RESET_INFO    
    resetinfo_file = 2;
    //resetinfo_line = 2;
#endif    
    
    __asm("B HardFault_Handler");
}
/*******************************************************************************
* Function Name  : SysTick_Handler
* Description    : This function handles SysTick_Handler.
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/
#define relay_off_chk (stategrid_board_root()->relay_off_chk)
#define relay_on_chk (stategrid_board_root()->relay_on_chk)
void SysTick_Handler(void) //10ms
{    
    isr_dispatch(IRQ_SYSTICK);
    
    nd_board_relay_feedback_input_enable();
    if(nd_board_relay_is_off())   //拉闸状态
    {
         if(relay_off_chk < Relay_Ck_Time)  relay_off_chk++;
         relay_on_chk = 0;
    }
    else    //合闸状态
    {
         if(relay_on_chk < Relay_Ck_Time)   relay_on_chk++;
         relay_off_chk = 0;
    }
}

//¶¨Ê±Æ÷
void TMR0_IRQHandler(void)
{
    
    TMR0->INT |= TMR_INT_INT;
}


void TMR1_IRQHandler(void)
{
   if( TMR_GetINTStatus(TMR1))
    {
        TMR_ClearINTStatus(TMR1);
        
    }
}

/**
  * @brief  This function handles TMR2 interrupt request.
  * @param  None
  * @retval None
  */
void TMR2_IRQHandler(void)
{
}

/**
  * @brief  This function handles TMR3 interrupt request.
  * @param  None
  * @retval None
  */
void TMR3_IRQHandler(void) 
{
    if( TMR_GetINTStatus(TMR3))
    {
        TMR_ClearINTStatus(TMR3);
        isr_dispatch(IRQ_TMR3);
    }
}

/**
  * @brief  This function handles PWM0 interrupt request.
  * @param  None
  * @retval None
  */
void PWM0_IRQHandler(void)
{
}

/**
  * @brief  This function handles PWM1 interrupt request.
  * @param  None
  * @retval None
  */
void PWM1_IRQHandler(void)
{
}

/**
  * @brief  This function handles PWM2 interrupt request.
  * @param  None
  * @retval None
  */
void PWM2_IRQHandler(void)
{
}

/**
  * @brief  This function handles PWM3 interrupt request.
  * @param  None
  * @retval None
  */
void PWM3_IRQHandler(void)
{
}

/**
  * @brief  This function handles DMA interrupt request.
  * @param  None
  * @retval None
  */
void DMA_IRQHandler(void)
{
    isr_dispatch(IRQ_DMA);
}

/**
  * @brief  This function handles FLASH interrupt request.
  * @param  None
  * @retval None
  */
void FLASH_IRQHandler(void)
{
}

/**
  * @brief  This function handles ANA interrupt request.
  * @param  None
  * @retval None
  */
void ANA_IRQHandler(void)
{
}

/**
  * @brief  This function handles SPI2 interrupt request.
  * @param  None
  * @retval None
  */
void SPI2_IRQHandler(void)
{
}


/**
  * @brief  This function handles SPI3 interrupt request.
  * @param  None
  * @retval None
  */
void SPI3_IRQHandler(void)
{
}

/*******************************************************************************
* Function Name  : SysTick_Handler
* Description    : This function handles SysTick_Handler.
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/

void RTC_IRQHandler(void)
{
    if(RTC->INTSTS & BIT(0))
    {        
        isr_dispatch(IRQ_RTC);
    }
    RTC->INTSTS = 0xFF; 
}

/**
  * @brief  This function handles PMU interrupt request.
  * @param  None
  * @retval None
  */
void PMU_IRQHandler(void)
{
    isr_dispatch(IRQ_PMU);
}


/*******************************************************************************
* Function Name  : UART0_HANDLER
* Description    : This function handles UART0 HANDLER.
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/
void UART0_IRQHandler(void)
{
    uart_irq_handle(0);
}
/*******************************************************************************
* Function Name  : UART1_HANDLER
* Description    : This function handles UART1 HANDLER.
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/
void UART1_IRQHandler(void)
{
    uart_irq_handle(1);
}

/*******************************************************************************
* Function Name  : UART2_HANDLER
* Description    : This function handles UART2 HANDLER.
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/
void UART2_IRQHandler(void)
{
    uart_irq_handle(2);
}

/*******************************************************************************
* Function Name  : UART3_HANDLER
* Description    : This function handles UART3 HANDLER.
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/
void UART3_IRQHandler(void)
{
    uart_irq_handle(3);
}
//uint32_t test_ir_RX_CNT = 0;//¸Ä»ØÀ´
/*******************************************************************************
* Function Name  : UART4_HANDLER
* Description    : This function handles UART4 HANDLER.
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/
void UART4_IRQHandler(void)
{
    uart_irq_handle(4);
}

/*******************************************************************************
* Function Name  : UART5_HANDLER
* Description    : This function handles UART5 HANDLER.
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/
void UART5_IRQHandler(void)
{
    uart_irq_handle(5);
}
/*******************************************************************************
* Function Name  : CMP_HANDLER
* Description    : This function handles CMP_HANDLER
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/
void ISO78160_IRQHandler(void)
{
    



}

/*******************************************************************************
* Function Name  : CMP_HANDLER
* Description    : This function handles CMP_HANDLER
* Input          : None
* Output         : None
* Return         : None
*******************************************************************************/
void ISO78161_IRQHandler(void)
{

}

/** @} */

