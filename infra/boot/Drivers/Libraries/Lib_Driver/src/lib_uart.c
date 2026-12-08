/**
  ******************************************************************************
  * @file    lib_uart.c 
  * @author  Application Team
  * @version V4.4.0
  * @date    2018-09-27
  * @brief   UART library.
  ******************************************************************************
  * @attention
  *
  ******************************************************************************
  */
#include "lib_uart.h"
#include "lib_clk.h"

#define UART_STATE_RCMsk       (0x3CUL)
#define UART_INTSTS_RCMsk      (0x3FUL)
#define UART_BAUDDIV_RSTValue  (0UL)
#define UART_CTRL_RSTValue     (0UL)
#define UART_CTRL2_RSTValue    (0UL)

/**
  * @brief  Iinitializes the UARTx peripheral registers to their default reset 
            values.
  * @param  UARTx: UART0~UART5
  * @retval None
  */
/*********************************** END OF FILE ******************************/
