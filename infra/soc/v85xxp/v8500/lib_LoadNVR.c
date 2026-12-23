/**
  ******************************************************************************
  * @file    lib_LoadNVR.c 
  * @author  Application Team
  * @version V4.7.0
  * @date    2019-12-12
  * @brief   Load information from NVR.
  ******************************************************************************
  * @attention
  *
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "lib_LoadNVR.h"
#include "lib_conf.h"

static uint32_t nvr_sum(const volatile uint32_t *p, uint32_t count)
{
  uint32_t sum = 0;
  for (uint32_t i = 0; i < count; i++) {
    sum += p[i];
  }
  return ~sum;
}

static uint32_t nvr_adc_params(const volatile uint32_t *base, uint32_t index,
                               NVR_ADCVOLPARA *Parameter)
{
  int32_t tmp_int;

  tmp_int = (int32_t)base[index];
  Parameter->aParameter = (float)(tmp_int / 100000000.0f);
  tmp_int = (int32_t)base[index + 1];
  Parameter->bParameter = (float)(tmp_int / 100000000.0f);
  return 0;
}

static uint32_t nvr_load_ana(const volatile uint32_t *trim,
                             const volatile uint32_t *op,
                             const volatile uint32_t *chk)
{
  uint32_t ana_data = *trim;
  uint32_t op_reg = *op;

  if (~(ana_data + op_reg + 0xFFFFFFFFu) != *chk) {
    return 1;
  }
  ANA->REGB = (uint8_t)(ana_data);
  ANA->REGC = (uint8_t)(ana_data >> 8);
  ANA->REGD = (uint8_t)(ana_data >> 16);
  ANA->REGE = (uint8_t)(ana_data >> 24);
  return 0;
}

/**
  * @breif  Load Analog trim data from NVR manually.
  * @note   Successful Operation:
  *           - Load [0x40DC0] or [0x40DD0] to ANA registers(B C D E), return 0.
  *         Operation failed:
  *           - return 1.
  * @param  None
  * @retval 0: Function succeeded.
            1: Function failed(Checksum error). 
  */
uint32_t NVR_LoadANADataManual(void)
{
  if (nvr_load_ana(NVR_ANA_TRIMDATA1, NVR_ANA_OPREG1, NVR_ANA_CHECKSUM1) == 0)
  {
    return 0;
  }
  if (nvr_load_ana(NVR_ANA_TRIMDATA2, NVR_ANA_OPREG2, NVR_ANA_CHECKSUM2) == 0)
  {
    return 0;
  }
  return 1;
}

/**
  * @breif  Get the parameters of ADC voltage measuring.
  * @note   Voltage(unit:V) = aParameter*ADC_DATA + bParameter
  *             ADC_DATA: ADC channel original data
  *             aParameter/bParameter: Get from this function
  * @param  [in]Mode:
  *                NVR_3V_EXTERNAL_NODIV
  *                NVR_3V_EXTERNAL_RESDIV
  *                NVR_3V_EXTERNAL_CAPDIV
  *                NVR_3V_VDD_RESDIV
  *                NVR_3V_VDD_CAPDIV
  *                NVR_3V_BATRTC_RESDIV
  *                NVR_3V_BATRTC_CAPDIV
  *                NVR_5V_EXTERNAL_NODIV
  *                NVR_5V_EXTERNAL_RESDIV
  *                NVR_5V_EXTERNAL_CAPDIV
  *                NVR_5V_VDD_RESDIV
  *                NVR_5V_VDD_CAPDIV
  *                NVR_5V_BATRTC_RESDIV
  *                NVR_5V_BATRTC_CAPDIV
  * @param  [out]Parameter: The parameters get from NVR
  * @retval 0: Function succeeded.
            1: Function failed(Checksum error). 
  */
uint32_t NVR_GetADCVoltageParameter(uint32_t Mode, NVR_ADCVOLPARA *Parameter)
{
  const volatile uint32_t *base1;
  const volatile uint32_t *base2;
  uint32_t index;

  /* Check the parameters */
  assert_parameters(IS_NVR_ADCVOL_MODE(Mode));

  if (0x100UL & Mode)
  {
    base1 = NVR_5VPARA_BASEADDR1;
    base2 = NVR_5VPARA_BASEADDR2;
    index = 2u * (Mode - 0x100UL);
  }
  else
  {
    base1 = NVR_3VPARA_BASEADDR1;
    base2 = NVR_3VPARA_BASEADDR2;
    index = 2u * Mode;
  }

  if (nvr_sum(base1, 14) == base1[14])
  {
    return nvr_adc_params(base1, index, Parameter);
  }
  if (nvr_sum(base2, 14) == base2[14])
  {
    return nvr_adc_params(base2, index, Parameter);
  }
  return 1;
}

/**
  * @breif  Get BAT Measure result.
  * @param  [out]MEAResult   The pointer to struct NVR_BATMEARES.
  * @retval 0: Function succeeded.
            1: Function failed(Checksum error). 
  */
uint32_t NVR_GetBATOffset(NVR_BATMEARES *MEAResult)
{
  for (uint32_t i = 0; i < 2; i++)
  {
    const volatile uint32_t *r = i ? NVR_BAT_R2 : NVR_BAT_R1;
    const volatile uint32_t *c = i ? NVR_BAT_C2 : NVR_BAT_C1;
    const volatile uint32_t *chk = i ? NVR_BATMEA_CHECHSUM2 : NVR_BATMEA_CHECHSUM1;
    uint32_t bat_r = *r;
    uint32_t bat_c = *c;

    if (~(bat_r + bat_c) == *chk)
    {
      MEAResult->BATRESResult = (float)((int32_t)bat_r / 1000.0f);
      MEAResult->BATCAPResult = (float)((int32_t)bat_c / 1000.0f);
      return 0;
    }
  }
  return 1;
}

/**
  * @breif  Load RTC ACPx pramameters from NVR to RTC registers.
            Get RTC pramameters.
  * @param  [out]RTCTempData   The pointer to struct NVR_RTCINFO.
  * @retval 0: Function succeeded.
           !0: Function not succeeded, load default value to registers.
            bit[0]=1: Temperature Measure delta information checksum error, default value is 0.
            bit[1]=1: P paramters checksum error, default value as follows
                [P0]-214, [P1]1060, [P2]-19746971, [P5]6444, [P6]1342, [P7]0 
            bit[2]=1: P4 checksum error, default value is 0
            bit[3]=1: ACKx checksum error,  default value as follows
                [K1]20827, [K2]21496, [K3]22020, [K4]24517, [K5]25257
            bit[4]=1: ACTI checksum error, default value is 0x1800(24.0)
            bit[5]=1: ACKTEMP checksum error, defalut value is 0x3C2800EC
  */
uint32_t NVR_GetInfo_LoadRTCData(NVR_RTCINFO *RTCTempData)
{
  uint32_t real_temp, mea_temp;
  uint32_t rtc_data1, rtc_data2, rtc_data3, rtc_data4;
  uint32_t rtc_p4;
  uint32_t rtc_ack[5];
  uint32_t rtc_acti;
  uint32_t rtc_acktemp;
  uint32_t checksum;
  float pclk_mul;
  
  int16_t TempDelta = 0;
  uint32_t retval = 0;
  uint32_t i;
  
/*------------------------ Temperature Measure delta -------------------------*/
  for (i = 0; i < 2; i++)
  {
    const volatile uint32_t *rt = i ? NVR_REALTEMP2 : NVR_REALTEMP1;
    const volatile uint32_t *mt = i ? NVR_MEATEMP2 : NVR_MEATEMP1;
    const volatile uint32_t *chk = i ? NVR_TEMP_CHECKSUM2 : NVR_TEMP_CHECKSUM1;

    real_temp = *rt;
    mea_temp  = *mt;
    if (~(real_temp + mea_temp) == *chk)
    {
      TempDelta = (int16_t)real_temp - (int16_t)mea_temp;
      break;
    }
  }
  if (i >= 2)
  {
    TempDelta = 0;
    retval |= BIT0;
  }
  /* Get Measure delta information */
  RTCTempData->RTCTempDelta = TempDelta;
  
/*------------------------------ P parameters --------------------------------*/
  /* Wait until the RTC registers be synchronized */
  RTC_WaitForSynchro(); 
  /* Disable RTC Registers write-protection */
  RTC_WriteProtection(DISABLE);
  
  /* Get PCLK */
  RTCTempData->APBClock = CLK_GetPCLKFreq();
  pclk_mul = RTCTempData->APBClock / 6553600.0f;
  
  rtc_data1 = 0;
  rtc_data2 = 0;
  rtc_data3 = 0;
  rtc_data4 = 0;
  for (i = 0; i < 2; i++)
  {
    const volatile uint32_t *pb = i ? NVR_RTC2_P1_P0 : NVR_RTC1_P1_P0;
    const volatile uint32_t *chk = i ? NVR_RTC2_PCHECHSUM : NVR_RTC1_PCHECHSUM;

    rtc_data1 = pb[0];
    rtc_data2 = pb[1];
    rtc_data3 = pb[2];
    rtc_data4 = pb[3];
    if (~(rtc_data1 + rtc_data2 + rtc_data3 + rtc_data4) == *chk)
    {
      break;
    }
  }
  {
    int16_t p0, p1, p5, p6, p7;
    int32_t p2;

    if (i < 2)
    {
      p0 = (int16_t)(rtc_data1);
      p1 = (int16_t)(rtc_data1 >> 16);
      p2 = (int32_t)((int32_t)rtc_data2 + (((int32_t)TempDelta)*256));
      p5 = (int16_t)(rtc_data3 >> 16);
      p6 = (int16_t)(rtc_data4 * pclk_mul);
      p7 = (int16_t)(rtc_data4 >> 16);
    }
    else
    {
      p0 = -214;
      p1 = 1060;
      p2 = -19746971 + (TempDelta*256);
      p5 = 6444;
      p6 = (int16_t)((int32_t)(1342*pclk_mul));
      p7 = 0;
      retval |= BIT1;
    }

    /* Get information */
    RTCTempData->RTCTempP0 = p0;
    RTCTempData->RTCTempP1 = p1;
    RTCTempData->RTCTempP2 = p2;
    RTCTempData->RTCTempP5 = p5;
    RTCTempData->RTCTempP6 = p6;
    RTCTempData->RTCTempP7 = p7;

    /* Load data to ACPx register */
    RTC->ACP0 = (uint16_t)p0;
    RTC->ACP1 = (uint16_t)p1;
    RTC->ACP2 = (uint32_t)p2;
    RTC->ACP5 = (uint16_t)p5;
    RTC->ACP6 = (uint16_t)p6;
    RTC->ACP7 = (uint16_t)p7;
  }
 
/*----------------------------------- P4 -------------------------------------*/
  for (i = 0; i < 2; i++)
  {
    const volatile uint32_t *src = i ? NVR_RTC2_P4 : NVR_RTC1_P4;
    const volatile uint32_t *chk = i ? NVR_RTC2_P4_CHKSUM : NVR_RTC1_P4_CHKSUM;

    rtc_p4 = *src;
    if (~rtc_p4 == *chk)
    {
      break;
    }
  }
  if (i < 2)
  {
    rtc_p4 = *NVR_RTC1_P4;
    RTCTempData->RTCTempP4 = (int16_t)rtc_p4;
    RTC->ACP4 = rtc_p4;
  }
  else
  {
    RTCTempData->RTCTempP4 = 0;
    RTC->ACP4 = 0;
    retval |= BIT2;
  }

/*-------------------------- RTC ACKx parameters -----------------------------*/
  {
    uint32_t ack_ok = 0;

    for (i = 0; i < 2; i++)
    {
      const volatile uint32_t *base = i ? NVR_RTC2_ACK1 : NVR_RTC1_ACK1;
      const volatile uint32_t *chk = i ? NVR_RTC2_ACK_CHKSUM : NVR_RTC1_ACK_CHKSUM;

      checksum = 0;
      for (uint32_t j = 0; j < 5; j++)
      {
        rtc_ack[j] = base[j];
        checksum += rtc_ack[j];
      }
      if (~checksum == *chk)
      {
        ack_ok = 1;
        break;
      }
    }
    if (!ack_ok)
    {
      rtc_ack[0] = 20827;
      rtc_ack[1] = 21496;
      rtc_ack[2] = 22020;
      rtc_ack[3] = 24517;
      rtc_ack[4] = 25257;
      retval |= BIT3;
    }

    /* Get information */
    RTCTempData->RTCTempK1 = (int16_t)rtc_ack[0];
    RTCTempData->RTCTempK2 = (int16_t)rtc_ack[1];
    RTCTempData->RTCTempK3 = (int16_t)rtc_ack[2];
    RTCTempData->RTCTempK4 = (int16_t)rtc_ack[3];
    RTCTempData->RTCTempK5 = (int16_t)rtc_ack[4];

    /* Load data to ACKx register */
    RTC->ACK1 = rtc_ack[0];
    RTC->ACK2 = rtc_ack[1];
    RTC->ACK3 = rtc_ack[2];
    RTC->ACK4 = rtc_ack[3];
    RTC->ACK5 = rtc_ack[4];
  }
  
/*-------------------------- RTC ACTI parameters -----------------------------*/
  for (i = 0; i < 2; i++)
  {
    const volatile uint32_t *src = i ? NVR_RTC2_ACTI : NVR_RTC1_ACTI;
    const volatile uint32_t *chk = i ? NVR_RTC2_ACTI_CHKSUM : NVR_RTC1_ACTI_CHKSUM;

    rtc_acti = *src;
    if (~rtc_acti == *chk)
    {
      break;
    }
  }
  if (i >= 2)
  {
    rtc_acti = 0x1800;
    retval |= BIT4;
  }
  /* Get information */
  RTCTempData->RTCACTI = (int16_t)rtc_acti;
  /* Load data to ACKx register */
  RTC->ACTI = rtc_acti;
  
/*------------------------- RTC ACKTemp parameters ---------------------------*/
  for (i = 0; i < 2; i++)
  {
    const volatile uint32_t *src = i ? NVR_RTC2_ACKTEMP : NVR_RTC1_ACKTEMP;
    const volatile uint32_t *chk = i ? NVR_RTC2_ACKTEMP_CHKSUM : NVR_RTC1_ACKTEMP_CHKSUM;

    rtc_acktemp = *src;
    if (~rtc_acktemp == *chk)
    {
      break;
    }
  }
  if (i >= 2)
  {
    rtc_acktemp = 0x3C2800EC;
    retval |= BIT5;
  }
  /* Get information */
  RTCTempData->RTCACKTemp = rtc_acktemp;
  /* Load data to ACKx register */
  RTC->ACKTEMP = rtc_acktemp;
/*--------------------------------- ACF200 -----------------------------------*/
  RTCTempData->RTCACF200 = (uint32_t)((int32_t)(pclk_mul*0x320000));
  RTC->ACF200 = (uint32_t)((int32_t)(pclk_mul*0x320000));

  /* Enable RTC Registers write-protection */
  RTC_WriteProtection(ENABLE);
  /* Wait until the RTC registers be synchronized */
  RTC_WaitForSynchro(); 
  
  return retval;
}

/**
  * @breif  Get Power/Clock Measure result.
  * @param  [out]MEAResult   The pointer to struct NVR_PWRMEARES.
  * @retval 0: Function succeeded.
            1: Function failed(Checksum error). 
  */
uint32_t NVR_GetMISCGain(NVR_MISCGain *MEAResult)
{
  for (uint32_t i = 0; i < 2; i++)
  {
    const volatile uint32_t *base = i ? NVR_DVCC_MEA2 : NVR_DVCC_MEA1;
    const volatile uint32_t *chk = i ? NVR_PWR_CHECKSUM2 : NVR_PWR_CHECKSUM1;
    uint32_t avcc_data = base[1];
    uint32_t dvcc_data = base[0];
    uint32_t bgp_data = base[2];
    uint32_t rcl_data = base[3];
    uint32_t rch_data = base[4];

    if (~(avcc_data + dvcc_data + bgp_data + rcl_data + rch_data) == *chk)
    {
      MEAResult->AVCCMEAResult = avcc_data;
      MEAResult->DVCCMEAResult = dvcc_data;
      MEAResult->BGPMEAResult   = bgp_data;
      MEAResult->RCLMEAResult   = rcl_data;
      MEAResult->RCHMEAResult   = rch_data;
      return 0;
    }
  }
  return 1;
}

/**
  * @breif  Get Chip ID.
  * @param  [out]ChipID   The pointer to struct NVR_CHIPID.
  * @retval 0: Function succeeded.
            1: Function failed(Checksum error). 
  */
uint32_t NVR_GetChipID(NVR_CHIPID *ChipID)
{
  for (uint32_t i = 0; i < 2; i++)
  {
    const volatile uint32_t *base = i ? NVR_CHIP2_ID0 : NVR_CHIP1_ID0;
    const volatile uint32_t *chk = i ? NVR_CHIP2_CHECKSUM : NVR_CHIP1_CHECKSUM;
    uint32_t id0 = base[0];
    uint32_t id1 = base[1];

    if (~(id0 + id1) == *chk)
    {
      ChipID->ChipID0 = id0;
      ChipID->ChipID1 = id1;
      return 0;
    }
  }
  return 1;
}

/**
  * @breif  Get LCD information.
  * @param  [out]LCDInfo   The pointer to struct NVR_LCDINFO.
  * @retval 0: Function succeeded.
            1: Function failed(Checksum error). 
  */
uint32_t NVR_GetLCDInfo(NVR_LCDINFO *LCDInfo)
{
  for (uint32_t i = 0; i < 2; i++)
  {
    const volatile uint32_t *base = i ? NVR_LCD_LDO2 : NVR_LCD_LDO1;
    const volatile uint32_t *chk = i ? NVR_LCD_CHECKSUM2 : NVR_LCD_CHECKSUM1;
    uint32_t lcd_ldo = base[0];
    uint32_t lcd_vol = base[1];

    if (~(lcd_ldo + lcd_vol) == *chk)
    {
      LCDInfo->MEALCDLDO = lcd_ldo;
      LCDInfo->MEALCDVol = lcd_vol;
      return 0;
    }
  }
  return 1;
}

/*********************************** END OF FILE ******************************/
