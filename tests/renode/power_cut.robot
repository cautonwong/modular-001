*** Settings ***
Documentation    Virtual power cut on the second data byte of an SPI flash or EEPROM page write, then restart.
Resource         common.robot

*** Test Cases ***
IDIS SPI Flash Power Cut Mid-Program Restarts Cleanly
    Create Machine For    ${IDIS_ELF}
    Execute Command    sysbus.ahb ControlWrite 0x3000 1
    Run Firmware    6
    ${triggered}=    Ahb Command    0x2004
    Should Be Equal As Integers    ${triggered}    1    msg=no SPI page-program data byte was reached after arming; a mid-write cut was not injected
    ${torn}=    Ahb Command    0x2001
    Should Be True    ${torn} >= 1    msg=the model did not record a torn page program
    ${programmed}=    Ahb Command    0x2000
    Should Be True    ${programmed} > 0    msg=no program byte completed before the cut; the cut did not land mid-page
    ${resets}=    Probe Word    0x5C
    Should Be True    ${resets} >= 1    msg=the SysTick cut hook did not reset the machine
    ${post}=    Probe Word    0x40
    Should Be True    ${post} > 0    msg=no watchdog kick after the reset; the firmware did not restart
    ${post_samples}=    Probe Word    0x44
    Should Be True    ${post_samples} > 0    msg=no RTC/SysTick sample after the reset; the CPU did not resume
    Log    programmed=${programmed} torn=${torn} resets=${resets} post-reset kicks=${post} post-reset samples=${post_samples}

IDIS EEPROM Power Cut Mid-Write Restarts Cleanly
    Create Machine For    ${IDIS_ELF}
    Execute Command    sysbus.ahb ControlWrite 0x3000 2
    Run Firmware    8
    ${triggered}=    Ahb Command    0x2004
    Should Be Equal As Integers    ${triggered}    1    msg=no EEPROM data byte was reached after arming; a mid-write cut was not injected
    ${torn}=    Ahb Command    0x2101
    Should Be True    ${torn} >= 1
    ${written}=    Ahb Command    0x2100
    Should Be True    ${written} > 0    msg=no EEPROM byte completed before the cut
    ${resets}=    Probe Word    0x5C
    Should Be True    ${resets} >= 1    msg=the SysTick cut hook did not reset the machine
    ${post}=    Probe Word    0x40
    Should Be True    ${post} > 0    msg=no watchdog kick after the reset; the firmware did not restart
    ${post_samples}=    Probe Word    0x44
    Should Be True    ${post_samples} > 0    msg=no RTC/SysTick sample after the reset; the CPU did not resume
    Log    written=${written} torn=${torn} resets=${resets} post-reset kicks=${post} post-reset samples=${post_samples}

Lossless Recovery Data Equality Is Proven
    Skip    Not implemented: the two tests above prove that the cut lands mid-page and that the firmware restarts, but the suite does not compare the recovered energy book with the pre-cut committed book. Treat losslessness as unproven until that comparison exists; see tests/renode/README.md.

Stategrid SPI Flash Power Cut Mid-Program Restarts Cleanly
    Require Runnable Stategrid Or Skip
    Execute Command    sysbus.ahb ControlWrite 0x3000 1
    Run Firmware    6
    ${triggered}=    Ahb Command    0x2004
    Should Be Equal As Integers    ${triggered}    1    msg=no SPI page-program data byte was reached after arming
    ${post}=    Probe Word    0x40
    Should Be True    ${post} > 0    msg=no watchdog kick after the reset; the firmware did not restart
    ${post_samples}=    Probe Word    0x44
    Should Be True    ${post_samples} > 0    msg=no RTC/SysTick sample after the reset; the CPU did not resume
