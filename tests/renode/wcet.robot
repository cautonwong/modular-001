*** Settings ***
Documentation    Execution-time budget: 2 ms at 26.2144 MHz = 52429 instructions at 1 CPI.
Resource         common.robot

*** Test Cases ***
IDIS SysTick Timebase Step Fits The 2 ms Budget
    Create Machine For    ${IDIS_ELF}
    Run Firmware    4
    ${count}=    Probe Word    0x64
    Should Be True    ${count} > 0    msg=no SysTick interrupt was observed; the NVIC or SysTick model is broken
    ${worst}=    Probe Word    0x60
    Should Be True    ${worst} <= ${WCET_BUDGET_INSTRUCTIONS}    msg=SysTick step executed ${worst} instructions, budget ${WCET_BUDGET_INSTRUCTIONS} (2 ms at 26.2144 MHz, 1 cycle per instruction)
    ${over}=    Probe Word    0x68
    Should Be Equal As Integers    ${over}    0
    Log    SysTick steps=${count} worst=${worst} instructions

IDIS RTC Interrupt Step Fits The 2 ms Budget
    Skip    IDIS never calls init_v85xxp_rtc: NVIC IRQ1 and RTC INTEN are not enabled in the image (init_v85xxp_rtc is not referenced and RTC_IRQHandler has no caller). The RTC interrupt step cannot be exercised on this product; the SysTick timebase step above is the executable budget proxy.

Stategrid RTC Interrupt Step Fits The 2 ms Budget
    Require Runnable Stategrid Or Skip
    Run Firmware    5
    ${count}=    Probe Word    0x2C
    Should Be True    ${count} > 0    msg=no RTC interrupt was observed (IRQ1/exception 17)
    ${worst}=    Probe Word    0x28
    Should Be True    ${worst} <= ${WCET_BUDGET_INSTRUCTIONS}    msg=RTC step executed ${worst} instructions, budget ${WCET_BUDGET_INSTRUCTIONS}
    ${over}=    Probe Word    0x30
    Should Be Equal As Integers    ${over}    0
    Log    RTC steps=${count} worst=${worst} instructions
