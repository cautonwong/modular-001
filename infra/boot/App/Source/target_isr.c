/**
  * @file    target_isr.c
  * @brief   Bootloader interrupt forwarders.
  */
#include "target_isr.h"
#include "Includes.H"

unsigned char Ir_Cou;

static void boot_forward_isr(uint32_t offset)
{
    uint32_t vector = *(__IO uint32_t*)(APP_START_ADDR + offset);
    uint32_t entry = vector & ~1u;
    pFunc target;

    if (((vector & 1u) == 0u) || (entry < APP_START_ADDR)
        || (entry >= APP_END_ADDR))
    {
        return;
    }
    target = (pFunc)vector;
    (*target)();
}

void NMI_Handler(void)
{
    boot_forward_isr(NMI_HAND_OFFSET);
}

void HardFault_Handler(void)
{
    boot_forward_isr(HardFault_HAND_OFFSET);
}

void SVC_Handler(void)
{
    boot_forward_isr(SVC_HAND_OFFSET);
}

void PendSV_Handler(void)
{
    boot_forward_isr(PendSV_HAND_OFFSET);
}

void SysTick_Handler(void)
{
    boot_forward_isr(SysTick_HAND_OFFSET);
}

void PMU_IRQHandler(void)
{
    boot_forward_isr(PMU_HAND_OFFSET);
}

void RTC_IRQHandler(void)
{
    boot_forward_isr(RTC_HAND_OFFSET);
}

void U32K0_IRQHandler(void)
{
    boot_forward_isr(U32K0_HAND_OFFSET);
}

void U32K1_IRQHandler(void)
{
    boot_forward_isr(U32K1_HAND_OFFSET);
}

void I2C_IRQHandler(void)
{
    boot_forward_isr(I2C_HAND_OFFSET);
}

void SPI1_IRQHandler(void)
{
    boot_forward_isr(SPI1_HAND_OFFSET);
}

void UART0_IRQHandler(void)
{
    boot_forward_isr(UART0_HAND_OFFSET);
}

void UART1_IRQHandler(void)
{
    boot_forward_isr(UART1_HAND_OFFSET);
}

void UART2_IRQHandler(void)
{
    boot_forward_isr(UART2_HAND_OFFSET);
}

void UART3_IRQHandler(void)
{
    boot_forward_isr(UART3_HAND_OFFSET);
}

void UART4_IRQHandler(void)
{
    boot_forward_isr(UART4_HAND_OFFSET);
}

void UART5_IRQHandler(void)
{
    boot_forward_isr(UART5_HAND_OFFSET);
}

void ISO78160_IRQHandler(void)
{
    boot_forward_isr(ESAM0_HAND_OFFSET);
}

void ISO78161_IRQHandler(void)
{
    boot_forward_isr(ESAM1_HAND_OFFSET);
}

void TMR0_IRQHandler(void)
{
    boot_forward_isr(TMR0_HAND_OFFSET);
}

void TMR1_IRQHandler(void)
{
    boot_forward_isr(TMR1_HAND_OFFSET);
}

void TMR2_IRQHandler(void)
{
    boot_forward_isr(TMR2_HAND_OFFSET);
}

void TMR3_IRQHandler(void)
{
    boot_forward_isr(TMR3_HAND_OFFSET);
}

void PWM0_IRQHandler(void)
{
    boot_forward_isr(PWM0_HAND_OFFSET);
}

void PWM1_IRQHandler(void)
{
    boot_forward_isr(PWM1_HAND_OFFSET);
}

void PWM2_IRQHandler(void)
{
    boot_forward_isr(PWM2_HAND_OFFSET);
}

void PWM3_IRQHandler(void)
{
    boot_forward_isr(PWM3_HAND_OFFSET);
}

void DMA_IRQHandler(void)
{
    boot_forward_isr(DMA_HAND_OFFSET);
}

void FLASH_IRQHandler(void)
{
    boot_forward_isr(FLASH_HAND_OFFSET);
}

void ANA_IRQHandler(void)
{
    boot_forward_isr(ANA_HAND_OFFSET);
}

void SPI2_IRQHandler(void)
{
    boot_forward_isr(SPI2_HAND_OFFSET);
}
