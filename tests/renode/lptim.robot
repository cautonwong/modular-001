*** Settings ***
Documentation    32.768 kHz LPTIM continuity (RTC WKUCNTR) across WFI deep sleep and, when observed, a runtime DFS clock switch.
Resource         common.robot

*** Test Cases ***
IDIS LPTIM Is Monotonic Across WFI Idle Sleep
    Create Machine For    ${IDIS_ELF}
    Run Firmware    4
    ${samples}=    Probe Word    0x00
    Should Be True    ${samples} >= 40    msg=too few RTC counter samples (${samples}); the SysTick-to-RTC path did not run
    ${mono}=    Probe Word    0x04
    Should Be Equal As Integers    ${mono}    0    msg=the LPTIM counter went backwards between firmware reads
    ${rate}=    Probe Word    0x08
    Should Be Equal As Integers    ${rate}    0    msg=LPTIM delta is outside 10 percent of 32.768 kHz
    ${in}=    Probe Word    0x10
    Should Be True    ${in} > 0    msg=the firmware never entered WFI
    ${out}=    Probe Word    0x14
    Should Be True    ${out} > 0    msg=WFI exit was never observed
    ${span}=    Probe Word    0x0C
    Should Be True    ${span} > 0    msg=no LPTIM sample spanned a WFI interval
    Log    RTC samples=${samples} WFI enter=${in} exit=${out} spanning=${span}

IDIS LPTIM Across PMU Deep Sleep Is Proven
    Skip    IDIS bare-metal idles with plain WFI and never calls PMU_EnterSleep_LowPower; the only firmware path that enters PMU Deep Sleep is stategrid_single's cpu_sleep_manage, and its GNU ELF is a link-check image. LPTIM continuity across PMU Deep Sleep is therefore not proven by these images.

IDIS LPTIM Survives A DFS Clock Switch
    Create Machine For    ${IDIS_ELF}
    Run Firmware    4
    ${switches}=    Probe Word    0x18
    Should Be True    ${switches} > 0    msg=the firmware never wrote MISC2 CLKSEL
    ${after}=    Probe Word    0x58
    Skip If    ${after} == 0    IDIS switches clocks only inside mcu_init before the first RTC sample, so no runtime DFS event was exercised; continuity across DFS is not proven by this image
    ${mono}=    Probe Word    0x04
    Should Be Equal As Integers    ${mono}    0
    ${rate}=    Probe Word    0x08
    Should Be Equal As Integers    ${rate}    0

Stategrid LPTIM Is Monotonic Across Deep Sleep And DFS
    Require Runnable Stategrid Or Skip
    Run Firmware    4
    ${samples}=    Probe Word    0x00
    Should Be True    ${samples} >= 40    msg=too few RTC counter samples (${samples})
    ${mono}=    Probe Word    0x04
    Should Be Equal As Integers    ${mono}    0
    ${rate}=    Probe Word    0x08
    Should Be Equal As Integers    ${rate}    0
    ${in}=    Probe Word    0x10
    Should Be True    ${in} > 0    msg=the firmware never entered WFI
    ${after}=    Probe Word    0x58
    Should Be True    ${after} > 0    msg=no runtime DFS switch was observed after the first RTC sample
