/**
 * @ingroup    drivers_flashdev
 * @brief      nor flash Çý¶¯
 *
 * @{
 * @file
 *
 */
#include "includes.h"

#include "target.h"
#include "HD_Includes.h"
#include "hd_gpio_list.h"
#include "lib_spi.h"
#include "spi_driver.h"
__IO unsigned long nTicks;



#define  PAGE_BLOCK         4096 

/**
  * @brief  Get current ticks. 
  * @param  None
  * @retval None
  */
unsigned long System_GetTick(void)
{
  return nTicks;
}


/**
  * @brief  SPI De-Initialization for flash memory device. 
  * @param  None
  * @retval None
  */
void FlashMem_SPI_DeInit(void)
{
  GPIO_InitType GPIO_InitStruct;
  
  SysTick->CTRL = 0;

  SPI_DeviceInit(SPI_Flash);
  
  /* CSN pin forbidden */
  GPIO_InitStruct.GPIO_Mode = GPIO_Mode_FORBIDDEN;
  GPIO_InitStruct.GPIO_Pin = CSN_Pin;
  GPIOBToF_Init(CSN_GPIO, &GPIO_InitStruct);
}

/**
  * @brief  SPI configure CSN pin. 
  */
void FlashMem_SPI_SetCSN(unsigned char level)
{
  if (level)    GPIOBToF_SetBits(CSN_GPIO, CSN_Pin);
  else          GPIOBToF_ResetBits(CSN_GPIO, CSN_Pin);
}

/**
  * @brief  SPI transfer 
  * @param  
  * @retval 
  */
signed long FlashMem_SPI_Transfer(unsigned char *w_data, unsigned char *r_data, unsigned long len, unsigned long Timeout)
{
  unsigned long tick_cur, Tickstart;
  unsigned long i;
  
  Tickstart = System_GetTick();
  
  for (i=0; i<len; i++)
  {
    /* While until TX FIFO is empty */
    while (SPI_GetStatus(SPI_Flash, SPI_STS_TXEMPTY) == 0U)
    {
      if (Timeout == 0UL)    return -1;
      else
      {
        tick_cur = System_GetTick();
        if (tick_cur >= Tickstart)
        {
          if ((tick_cur-Tickstart) > Timeout)    return -1;
        }
        else
        {
          if ((0xFFFFFFFFUL-Tickstart+tick_cur) > Timeout)    return -1;
        }
      }  
    }
    if (w_data == NULL)
      SPI_SendData(SPI_Flash, 0x00);
    else
      SPI_SendData(SPI_Flash, w_data[i]);
    
    /* Wait until receive FIFO is not empty, receive one byte data */
    while (SPI_GetStatus(SPI_Flash, SPI_STS_RNE) == 0U)
    {
      if (Timeout == 0UL)    return -1;
      else
      {
        tick_cur = System_GetTick();
        if (tick_cur >= Tickstart)
        {
          if ((tick_cur-Tickstart) > Timeout)    return -1;
        }
        else
        {
          if ((0xFFFFFFFFUL-Tickstart+tick_cur) > Timeout)    return -1;
        }
      }  
    }
    if (r_data == NULL)
      SPI_ReceiveData(SPI_Flash);
    else
      r_data[i] = SPI_ReceiveData(SPI_Flash);
  }
  
  while (SPI_GetStatus(SPI_Flash, SPI_STS_BSY) == 1U)
  {
    if (Timeout == 0UL)    return -1;
    else
    {
      tick_cur = System_GetTick();
      if (tick_cur >= Tickstart)
      {
        if ((tick_cur-Tickstart) > Timeout)    return -1;
      }
      else
      {
        if ((0xFFFFFFFFUL-Tickstart+tick_cur) > Timeout)    return -1;
      }
    }    
  }
  
  return 0;
}

/**
  * @brief  Write enable 
  * @param  None
  * @retval ARM_DRIVER_OK or Error code(<0)
  */
signed long FlashMem_WriteEnable(void)
{
  unsigned char tmp;
  signed long retval;

  tmp = FM25Q_WriteEnable;
  FlashMem_SPI_SetCSN(0);
  retval = FlashMem_SPI_Transfer(&tmp, NULL, 1, 2);
  FlashMem_SPI_SetCSN(1);

  return retval;
}

/**
  * @brief  Write disbale 
  * @param  None
  * @retval ARM_DRIVER_OK or Error code(<0)
  */
signed long FlashMem_WriteDisable(void)
{
  unsigned char tmp;
  signed long retval;

  tmp = FM25Q_WriteDisable;
  FlashMem_SPI_SetCSN(0);
  retval = FlashMem_SPI_Transfer(&tmp, NULL, 1, 2);
  FlashMem_SPI_SetCSN(1);

  return retval;
}

/**
  * @brief  Read status register 1
  * @param  [out]data: The pointer of read data
  * @note   S7    S6   S5  S4   S3   S2   S1   S0
  *         SRP0  SEC  TB  BP2  BP1  BP0  WEL  WIP
  * @retval ARM_DRIVER_OK or Error code(<0)
  */
signed long FlashMem_ReadStaReg_1(unsigned char *data)
{
  unsigned char wBuffer[2] = { FM25Q_ReadStatusReg_1, 0x00 };
  unsigned char rBuffer[2] = { 0x00, 0xFF };
  signed long retval;

  if (data == 0)
    return -1;
  FlashMem_SPI_SetCSN(0);
  retval = FlashMem_SPI_Transfer(wBuffer, rBuffer, 2, 2);
  FlashMem_SPI_SetCSN(1);

  *data = (retval == 0) ? rBuffer[1] : 0xFF;
  return retval;
}

/**
  * @brief  Read status register 2
  * @param  [out]data: The pointer of read data
  * @note   S15   S14   S13  S12   S11   S10   S9   S8
  *         SUS   CMP   LB3  LB2   LB1   LB0   QE   SRP1
  * @retval ARM_DRIVER_OK or Error code(<0)
  */
signed long FlashMem_ReadStaReg_2(unsigned char *data)
{
  unsigned char wBuffer[2] = { FM25Q_ReadStatusReg_2, 0x00 };
  unsigned char rBuffer[2] = { 0x00, 0xFF };
  signed long retval;

  if (data == 0)
    return -1;
  FlashMem_SPI_SetCSN(0);
  retval = FlashMem_SPI_Transfer(wBuffer, rBuffer, 2, 2);
  FlashMem_SPI_SetCSN(1);

  *data = (retval == 0) ? rBuffer[1] : 0xFF;
  return retval;
} 

/**
  * @brief  Wait for idle
  */
signed long FlashMem_WaitForIdle(unsigned long Tickstart, unsigned long Timeout)
{
  unsigned char data = 0x01;
  unsigned long tick_cur;

  for (;;)
  {
    if (FlashMem_ReadStaReg_1(&data) != 0)
    {
      return -1;
    }
    if ((data & 0x01u) == 0u)
    {
      return 0;
    }
    if (Timeout == 0UL)
    {
      return -1;
    }
    tick_cur = System_GetTick();
    if (tick_cur >= Tickstart)
    {
      if ((tick_cur-Tickstart) > Timeout)
      {
        return -1;
      }
    }
    else
    {
      if ((0xFFFFFFFFUL-Tickstart+tick_cur) > Timeout)
      {
        return -1;
      }
    }
  }
}

/**
  * @brief  Write status register 1 and 2
  * @param  StaReg1: The value write status register 1
  *         StaReg2: The value write status register 2
  * @note   register 1
  *         S7    S6   S5  S4   S3   S2   S1   S0
  *         SRP0  SEC  TB  BP2  BP1  BP0  WEL  WIP
  *         register 2
  *         S15   S14   S13  S12   S11   S10   S9   S8
  *         SUS   CMP   LB3  LB2   LB1   LB0   QE   SRP1 
  * @retval ARM_DRIVER_OK or Error code(<0)
  */
signed long FlashMem_WriteStaReg(unsigned char StaReg1, unsigned char StaReg2)
{
  signed long retval;
  unsigned char wBuffer[3];
  unsigned long Tickstart;

  retval = FlashMem_WriteEnable();
  if (retval)    return retval;

  wBuffer[0] = FM25Q_Volatile_SR_WriteEnable;
  FlashMem_SPI_SetCSN(0);
  retval = FlashMem_SPI_Transfer(wBuffer, NULL, 1, 2);
  FlashMem_SPI_SetCSN(1);
  if (retval)    return retval;

  wBuffer[0] = FM25Q_WriteStatusReg;
  wBuffer[1] = StaReg1;
  wBuffer[2] = StaReg2;
  FlashMem_SPI_SetCSN(0);
  retval = FlashMem_SPI_Transfer(wBuffer, NULL, 3, 2);
  FlashMem_SPI_SetCSN(1);
  if (retval)    return retval;  

  Tickstart = System_GetTick();
  return FlashMem_WaitForIdle(Tickstart, 2);
}

/**
  * @brief  Sector erase(4K-bytes)
  * @param  addr: The address of specified sector to the erased state of all 1s
  * @retval ARM_DRIVER_OK or Error code(<0)
  */
signed long FlashMem_SectorErase_4KB(unsigned long addr)
{
  signed long retval;
  unsigned char wBuffer[4];
  unsigned long Tickstart;

  retval = FlashMem_WriteEnable();
  if (retval)    return retval;

  wBuffer[0] = FM25Q_SectorErase_4KB;
  wBuffer[1] = (unsigned char)(addr>>16);
  wBuffer[2] = (unsigned char)(addr>>8); 
  wBuffer[3] = (unsigned char)(addr);
  FlashMem_SPI_SetCSN(0);
  retval = FlashMem_SPI_Transfer(wBuffer, NULL, 4, 2);
  FlashMem_SPI_SetCSN(1);
  if (retval)    return retval;

  Tickstart = System_GetTick();
  return FlashMem_WaitForIdle(Tickstart, 300);
}

/**
  * @brief  Block erase(32K-bytes)
  * @param  addr: The address of specified block to the erased state of all 1s
  * @retval ARM_DRIVER_OK or Error code(<0)
  */
signed long FlashMem_BlockErase_32KB(unsigned long addr)
{
  signed long retval;
  unsigned char wBuffer[4];
  unsigned long Tickstart;

  retval = FlashMem_WriteEnable();
  if (retval)    return retval;

  wBuffer[0] = FM25Q_BlockErase_32KB;
  wBuffer[1] = (unsigned char)(addr>>16);
  wBuffer[2] = (unsigned char)(addr>>8); 
  wBuffer[3] = (unsigned char)(addr);
  FlashMem_SPI_SetCSN(0);
  retval = FlashMem_SPI_Transfer(wBuffer, NULL, 4, 2);
  FlashMem_SPI_SetCSN(1);
  if (retval)    return retval;

  Tickstart = System_GetTick();
  return FlashMem_WaitForIdle(Tickstart, 1800);
}

/**
  * @brief  Block erase(64K-bytes)
  * @param  addr: The address of specified block to the erased state of all 1s
  * @retval ARM_DRIVER_OK or Error code(<0)
  */
signed long FlashMem_BlockErase_64KB(unsigned long addr)
{
  signed long retval;
  unsigned char wBuffer[4];
  unsigned long Tickstart;

  retval = FlashMem_WriteEnable();
  if (retval)    return retval;

  wBuffer[0] = FM25Q_BlockErase_64KB;
  wBuffer[1] = (unsigned char)(addr>>16);
  wBuffer[2] = (unsigned char)(addr>>8); 
  wBuffer[3] = (unsigned char)(addr);
  FlashMem_SPI_SetCSN(0);
  retval = FlashMem_SPI_Transfer(wBuffer, NULL, 4, 2);
  FlashMem_SPI_SetCSN(1);
  if (retval)    return retval;

  Tickstart = System_GetTick();
  return FlashMem_WaitForIdle(Tickstart, 2000);
}

/**
  * @brief  Chip erase
  * @retval ARM_DRIVER_OK or Error code(<0)
  */
signed long FlashMem_ChipErase(void)
{
  signed long retval;
  unsigned char wBuffer;
  unsigned long Tickstart;

  retval = FlashMem_WriteEnable();
  if (retval)    return retval;

  wBuffer = FM25Q_ChipErase;
  FlashMem_SPI_SetCSN(0);
  retval = FlashMem_SPI_Transfer(&wBuffer, NULL, 1, 2);
  FlashMem_SPI_SetCSN(1);
  if (retval)    return retval;

  Tickstart = System_GetTick();
  return FlashMem_WaitForIdle(Tickstart, 128000);
}

/**
  * @brief  Read
  * @retval ARM_DRIVER_OK or Error code(<0)
  */
signed long FlashMem_Read(unsigned char *data, unsigned long addr, uint16_t num, unsigned long Timeout)
{
  signed long retval;
  unsigned char wBuffer[4];
  
  wBuffer[0] = FM25Q_ReadData;
  wBuffer[1] = (unsigned char)(addr>>16);
  wBuffer[2] = (unsigned char)(addr>>8); 
  wBuffer[3] = (unsigned char)(addr);

  FlashMem_SPI_SetCSN(0);

  retval = FlashMem_SPI_Transfer(wBuffer, NULL, 4, 2);
  if (retval)
  {    
    FlashMem_SPI_SetCSN(1); 
    return retval;
  }

  retval = FlashMem_SPI_Transfer(NULL, data, num, Timeout);
  FlashMem_SPI_SetCSN(1);

  return retval;
}
/**
  * @brief  Page write
  * @note   This function allows from one byte to 256 bytes (a page) of data to be
  *         programmed at previously erased (FFh) memory locations
  * @retval ARM_DRIVER_OK or Error code(<0)
  */
signed long FlashMem_PageWrite(unsigned char *data, unsigned long addr, uint16_t num, unsigned long Timeout)
{
		signed long retval;
		unsigned char wBuffer[4];
		unsigned long Tickstart;
		if(addr%PAGE_BLOCK == 0x00)
		{
				FlashMem_SectorErase_4KB(addr);
		}
  
	  retval = FlashMem_WriteEnable();
	  if (retval)    return retval;

		wBuffer[0] = FM25Q_PageProgram;
		wBuffer[1] = (unsigned char)(addr>>16);
		wBuffer[2] = (unsigned char)(addr>>8); 
		wBuffer[3] = (unsigned char)(addr);

		FlashMem_SPI_SetCSN(0);
		retval = FlashMem_SPI_Transfer(wBuffer, NULL, 4, 2);
		if (retval)
		{    
			FlashMem_SPI_SetCSN(1); 
			return retval;
		}
		retval = FlashMem_SPI_Transfer(data, NULL, num, 5);
		FlashMem_SPI_SetCSN(1);
			
  if (retval)    return retval;

  Tickstart = System_GetTick();
  return FlashMem_WaitForIdle(Tickstart, Timeout);
}
signed long FlashMem_Write(unsigned char *data, unsigned long addr, uint16_t num, unsigned long Timeout)
{
	signed long retval = 0;
	unsigned char tmp;
  unsigned long cnt;
  if (data == 0)
    return -1;
  while (num)
  {
			tmp = addr & (256 - 1);  /* ????????? */
			if (tmp != 0)
			{
					cnt = 256 - tmp;       /* ?????????????????? */
			}
			else
			{ 
					cnt = 256;             /* ???????????? EEP_PAGE_SIZE */
			}
			if (num < cnt)
			{
					cnt = num;
			}
		  retval = 	FlashMem_PageWrite(data,addr,cnt,Timeout);
			if (retval)    return retval;
			addr += cnt;
      data += cnt;
      num -= cnt;
	}
	return retval;
}
///////////////////////////////////////////////////////////////////////////////////////////////////////

/**
  * @brief  Error_Handler
  */
void Error_Handler(void)
{
  while (1);
}

unsigned char rData[1024];
unsigned char wData[1024];

/**
  * @brief  This is a flash memory device test program
  */
void FlashMemory_Test(void)
{
  signed long retval;
  unsigned long i,j;
  __IO unsigned char err;
  unsigned long Start_Addr;

  /* SPI clock is 6553600 */
  FlashMem_SPI_Init();

  for (i=0; i<1024; i++)
    wData[i] = (unsigned char)(0x33);

  /*- Sector Erase ------------------------------------------------------------------------------------------*/
  Start_Addr = 5*4096;
  retval = FlashMem_SectorErase_4KB(Start_Addr);
  if (retval)    Error_Handler();
#if 1
  err = 0;
  for (i=0; i<4; i++) 
  {
    retval = FlashMem_Read(rData, 1024*i+Start_Addr, 1024, 15);
    if (retval)    Error_Handler();

    for (j=0; j<1024; j++)
    {
      if (rData[j] != 0xFF)
        err = 1;
    }  
  }

  /*- Page write ------------------------------------------------------------------------------------------*/
  err = 0;
  retval = FlashMem_PageWrite(wData, Start_Addr, 256, 15);
  if (retval)    Error_Handler();

  retval = FlashMem_PageWrite(wData+256, Start_Addr+256, 256, 15);
  if (retval)    Error_Handler();

  retval = FlashMem_PageWrite(wData+256*2, Start_Addr+256*2, 256, 15);
  if (retval)    Error_Handler();

  retval = FlashMem_PageWrite(wData+256*3, Start_Addr+256*3, 256, 15);
  if (retval)    Error_Handler();

  retval = FlashMem_Read(rData, Start_Addr, 1024, 10);
  if (retval)    Error_Handler();

  for (i=0; i<1024; i++)
  {
    if (rData[i] != wData[i])
      err = 1;
  }

  /*- Sector Erase ------------------------------------------------------------------------------------------*/
  retval = FlashMem_SectorErase_4KB(Start_Addr);
  if (retval)    Error_Handler();

  err = 0;
  for (i=0; i<4; i++) 
  {
    retval = FlashMem_Read(rData, 1024*i+Start_Addr, 1024, 15);
    if (retval)    Error_Handler();

    for (j=0; j<1024; j++)
    {
      if (rData[j] != 0xFF)
        err = 1;
    }  
  }

  /*- Block Erase 32KB ------------------------------------------------------------------------------------------*/
  Start_Addr = 55*32*1024;
  err = 0;
  retval = FlashMem_BlockErase_32KB(Start_Addr);
  if (retval)    Error_Handler();

  retval = FlashMem_PageWrite(wData, Start_Addr, 256, 15);
  if (retval)    Error_Handler();

  retval = FlashMem_PageWrite(wData+256, Start_Addr+32*1024-256, 256, 15);
  if (retval)    Error_Handler();

  retval = FlashMem_Read(rData, Start_Addr, 256, 15);
  if (retval)    Error_Handler(); 

  retval = FlashMem_Read(rData+256, Start_Addr+32*1024-256, 256, 15);
  if (retval)    Error_Handler(); 

  for (i=0; i<512; i++)
  {
    if (rData[i] != wData[i])
      err = 1;
  }

  retval = FlashMem_BlockErase_32KB(Start_Addr);
  if (retval)    Error_Handler();

  retval = FlashMem_Read(rData, Start_Addr, 256, 15);
  if (retval)    Error_Handler(); 

  retval = FlashMem_Read(rData+256, Start_Addr+32*1024-256, 256, 15);
  if (retval)    Error_Handler(); 

  for (i=0; i<512; i++)
  {
    if (rData[i] != 0xFF)
      err = 1;
  }

  /*- Block Erase 64KB ------------------------------------------------------------------------------------------*/
  Start_Addr = 13*64*1024;
  err = 0;
  retval = FlashMem_BlockErase_64KB(Start_Addr);
  if (retval)    Error_Handler();

  retval = FlashMem_PageWrite(wData, Start_Addr, 256, 15);
  if (retval)    Error_Handler();

  retval = FlashMem_PageWrite(wData+256, Start_Addr+64*1024-256, 256, 15);
  if (retval)    Error_Handler();

  retval = FlashMem_Read(rData, Start_Addr, 256, 10);
  if (retval)    Error_Handler(); 

  retval = FlashMem_Read(rData+256, Start_Addr+64*1024-256, 256, 15);
  if (retval)    Error_Handler(); 

  for (i=0; i<512; i++)
  {
    if (rData[i] != wData[i])
      err = 1;
  }

  retval = FlashMem_BlockErase_64KB(Start_Addr);
  if (retval)    Error_Handler();

  retval = FlashMem_Read(rData, Start_Addr, 256, 15);
  if (retval)    Error_Handler(); 

  retval = FlashMem_Read(rData+256, Start_Addr+64*1024-256, 256, 15);
  if (retval)    Error_Handler(); 

  for (i=0; i<512; i++)
  {
    if (rData[i] != 0xFF)
      err = 1;
  }

  /*- Chip Erase ------------------------------------------------------------------------------------------*/ 
  err = 0;
  retval = FlashMem_ChipErase();
  if (retval)    Error_Handler();

  retval = FlashMem_PageWrite(wData, Start_Addr, 256, 15);
  if (retval)    Error_Handler();

  retval = FlashMem_PageWrite(wData+256, Start_Addr+4*1024*1024-256, 256, 15);
  if (retval)    Error_Handler();

  retval = FlashMem_Read(rData, Start_Addr, 256, 15);
  if (retval)    Error_Handler(); 

  retval = FlashMem_Read(rData+256, Start_Addr+4*1024*1024-256, 256, 15);
  if (retval)    Error_Handler(); 

  for (i=0; i<512; i++)
  {
    if (rData[i] != wData[i])
      err = 1;
  }

  retval = FlashMem_ChipErase();
  if (retval)    Error_Handler();

  retval = FlashMem_Read(rData, Start_Addr, 256, 15);
  if (retval)    Error_Handler(); 

  retval = FlashMem_Read(rData+256, Start_Addr+4*1024*1024-256, 256, 15);
  if (retval)    Error_Handler(); 

  for (i=0; i<512; i++)
  {
    if (rData[i] != 0xFF)
      err = 1;
  }

  //FlashMem_SPI_DeInit();
 #endif
}
