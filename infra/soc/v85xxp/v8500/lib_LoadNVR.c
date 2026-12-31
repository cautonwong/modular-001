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
#include "infra/soc/v85xxp/v8500/v85xxp_system.h"
#include "lib_conf.h"

static uint32_t nvr_sum(const volatile uint32_t *p, uint32_t count)
{
  uint32_t sum = 0;
  for (uint32_t i = 0; i < count; i++) {
    sum += p[i];
  }
  return ~sum;
}

static __attribute__((noinline)) int
nvr_pick_pair(const volatile uint32_t *base, uint32_t stride,
              uint32_t *first, uint32_t *second)
{
  for (uint32_t i = 0; i < 2; i++) {
    uint32_t a = base[0];
    uint32_t b = base[1];
    if (~(a + b) == base[2]) {
      *first = a;
      *second = b;
      return 1;
    }
    base += stride;
  }
  return 0;
}

static __attribute__((noinline)) int
nvr_pick_sums(const volatile uint32_t *base, uint32_t stride, uint32_t words,
              uint32_t *out)
{
  for (uint32_t i = 0; i < 2; i++) {
    uint32_t sum = 0;
    for (uint32_t j = 0; j < words; j++) {
      out[j] = base[j];
      sum += out[j];
    }
    if (~sum == base[words]) {
      return 1;
    }
    base += stride;
  }
  return 0;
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
  const volatile uint32_t *base = NVR_ANA_TRIMDATA1;
  for (uint32_t i = 0; i < 2; i++, base += 4) {
    if (nvr_load_ana(base, base + 1, base + 3) == 0) {
      return 0;
    }
  }
  return 1;
}

/**
  * @breif  Get the parameters of ADC voltage measuring.
  * @note   Voltage(unit:V) = aParameter*ADC_DATA + bParameter
  * @retval 0: Function succeeded.
            1: Function failed(Checksum error).
  */
uint32_t NVR_GetADCVoltageParameter(uint32_t Mode, NVR_ADCVOLPARA *Parameter)
{
  const volatile uint32_t *base;
  uint32_t index;

  /* Check the parameters */
  assert_parameters(IS_NVR_ADCVOL_MODE(Mode));

  if (0x100UL & Mode)
  {
    base = NVR_5VPARA_BASEADDR1;
    index = 2u * (Mode - 0x100UL);
  }
  else
  {
    base = NVR_3VPARA_BASEADDR1;
    index = 2u * Mode;
  }

  for (uint32_t i = 0; i < 2; i++, base += 16u)
  {
    if (nvr_sum(base, 14) == base[14])
    {
      return nvr_adc_params(base, index, Parameter);
    }
  }
  return 1;
}

/**
  * @breif  Get BAT Measure result.
  * @param  [out]MEAResult   The pointer to struct NVR_BATMEARES.
  * @retval 0: Function succeeded.
            1: Function failed(Checksum error).
  */
uint32_t NVR_GetBATOffsetRaw(uint32_t *bat_r, uint32_t *bat_c)
{
  return nvr_pick_pair(NVR_BAT_R1, 4, bat_r, bat_c) ? 0u : 1u;
}

uint32_t NVR_GetBATOffset(NVR_BATMEARES *MEAResult)
{
  uint32_t bat_r;
  uint32_t bat_c;

  if (!nvr_pick_pair(NVR_BAT_R1, 4, &bat_r, &bat_c))
  {
    return 1;
  }
  MEAResult->BATRESResult = (float)((int32_t)bat_r / 1000.0f);
  MEAResult->BATCAPResult = (float)((int32_t)bat_c / 1000.0f);
  return 0;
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
  RTC_TypeDef *rtc = RTC;
  uint32_t real_temp, mea_temp;
  uint32_t rtc_data[4];
  uint32_t rtc_p4;
  uint32_t rtc_ack[5];
  uint32_t rtc_acti;
  uint32_t rtc_acktemp;
  uint32_t pclk_div100;
  int16_t TempDelta = 0;
  uint32_t retval = 0;

/*------------------------ Temperature Measure delta -------------------------*/
  if (nvr_pick_pair(NVR_REALTEMP1, 3, &real_temp, &mea_temp))
  {
    TempDelta = (int16_t)real_temp - (int16_t)mea_temp;
  }
  else
  {
    TempDelta = 0;
    retval |= BIT0;
  }
  /* Get Measure delta information */
  RTCTempData->RTCTempDelta = TempDelta;

/*------------------------------ P parameters --------------------------------*/
  /* Wait until the RTC registers be synchronized */
  while (RTC->CE & RTC_CE_BSY) {}
  /* Disable RTC Registers write-protection */
  RTC_WriteProtection(DISABLE);

  /* Get PCLK */
  RTCTempData->APBClock = v8500_get_pclk_freq();
  pclk_div100 = RTCTempData->APBClock / 100u;

  {
    int16_t p0, p1, p5, p6, p7;
    int32_t p2;

    if (nvr_pick_sums(NVR_RTC1_P1_P0, 5, 4, rtc_data))
    {
      p0 = (int16_t)(rtc_data[0]);
      p1 = (int16_t)(rtc_data[0] >> 16);
      p2 = (int32_t)((int32_t)rtc_data[1] + (((int32_t)TempDelta)*256));
      p5 = (int16_t)(rtc_data[2] >> 16);
      p6 = (int16_t)(((int64_t)rtc_data[3] * pclk_div100) >> 16);
      p7 = (int16_t)(rtc_data[3] >> 16);
    }
    else
    {
      p0 = -214;
      p1 = 1060;
      p2 = -19746971 + (TempDelta*256);
      p5 = 6444;
      p6 = (int16_t)(((int64_t)1342 * pclk_div100) >> 16);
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
    volatile uint32_t *acp = &rtc->ACP0;
    acp[0] = (uint16_t)p0;
    acp[1] = (uint16_t)p1;
    acp[2] = (uint32_t)p2;
    acp[5] = (uint16_t)p5;
    acp[6] = (uint16_t)p6;
    acp[7] = (uint16_t)p7;
  }

/*----------------------------------- P4 -------------------------------------*/
  if (nvr_pick_sums(NVR_RTC1_P4, 2, 1, &rtc_p4))
  {
    RTCTempData->RTCTempP4 = (int16_t)rtc_p4;
    rtc->ACP4 = rtc_p4;
  }
  else
  {
    RTCTempData->RTCTempP4 = 0;
    rtc->ACP4 = 0;
    retval |= BIT2;
  }

/*-------------------------- RTC ACKx parameters -----------------------------*/
  {
    if (!nvr_pick_sums(NVR_RTC1_ACK1, 6, 5, rtc_ack))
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
    volatile uint32_t *ack = &rtc->ACK1;
    ack[0] = rtc_ack[0];
    ack[1] = rtc_ack[1];
    ack[2] = rtc_ack[2];
    ack[3] = rtc_ack[3];
    ack[4] = rtc_ack[4];
  }

/*-------------------------- RTC ACTI parameters -----------------------------*/
  if (!nvr_pick_sums(NVR_RTC1_ACTI, 2, 1, &rtc_acti))
  {
    rtc_acti = 0x1800;
    retval |= BIT4;
  }
  /* Get information */
  RTCTempData->RTCACTI = (int16_t)rtc_acti;
  /* Load data to ACKx register */
  rtc->ACTI = rtc_acti;

/*------------------------- RTC ACKTemp parameters ---------------------------*/
  if (!nvr_pick_sums(NVR_RTC1_ACKTEMP, 2, 1, &rtc_acktemp))
  {
    rtc_acktemp = 0x3C2800EC;
    retval |= BIT5;
  }
  /* Get information */
  RTCTempData->RTCACKTemp = rtc_acktemp;
  /* Load data to ACKx register */
  rtc->ACKTEMP = rtc_acktemp;
/*--------------------------------- ACF200 -----------------------------------*/
  {
    uint32_t acf200 = RTCTempData->APBClock >> 1;
    RTCTempData->RTCACF200 = acf200;
    rtc->ACF200 = acf200;
  }

  /* Enable RTC Registers write-protection */
  RTC_WriteProtection(ENABLE);
  /* Wait until the RTC registers be synchronized */
  while (RTC->CE & RTC_CE_BSY) {}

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
  uint32_t v[5];

  if (!nvr_pick_sums(NVR_DVCC_MEA1, 6, 5, v))
  {
    return 1;
  }
  MEAResult->AVCCMEAResult = v[1];
  MEAResult->DVCCMEAResult = v[0];
  MEAResult->BGPMEAResult   = v[2];
  MEAResult->RCLMEAResult   = v[3];
  MEAResult->RCHMEAResult   = v[4];
  return 0;
}

/**
  * @breif  Get Chip ID.
  * @param  [out]ChipID   The pointer to struct NVR_CHIPID.
  * @retval 0: Function succeeded.
            1: Function failed(Checksum error).
  */
uint32_t NVR_GetChipID(NVR_CHIPID *ChipID)
{
  uint32_t id0;
  uint32_t id1;

  if (!nvr_pick_pair(NVR_CHIP1_ID0, 3, &id0, &id1))
  {
    return 1;
  }
  ChipID->ChipID0 = id0;
  ChipID->ChipID1 = id1;
  return 0;
}

/**
  * @breif  Get LCD information.
  * @param  [out]LCDInfo   The pointer to struct NVR_LCDINFO.
  * @retval 0: Function succeeded.
            1: Function failed(Checksum error).
  */
uint32_t NVR_GetLCDInfo(NVR_LCDINFO *LCDInfo)
{
  uint32_t lcd_ldo;
  uint32_t lcd_vol;

  if (!nvr_pick_pair(NVR_LCD_LDO1, 3, &lcd_ldo, &lcd_vol))
  {
    return 1;
  }
  LCDInfo->MEALCDLDO = lcd_ldo;
  LCDInfo->MEALCDVol = lcd_vol;
  return 0;
}

/*********************************** END OF FILE ******************************/
