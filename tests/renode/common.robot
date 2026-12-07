*** Variables ***
${IDIS_ELF}                     ${EMPTY}
${STAGEGRID_ELF}                ${EMPTY}
${WCET_BUDGET_INSTRUCTIONS}     52429

*** Keywords ***
Create Machine For
    [Arguments]    ${elf}
    Should Not Be Empty    ${elf}    msg=pass --variable IDIS_ELF:<path> or STAGEGRID_ELF:<path> to renode-test
    Execute Command    mach create
    Execute Command    machine LoadPlatformDescription @${CURDIR}/v85xxp.repl
    Execute Command    sysbus LoadELF @${elf}
    Execute Command    cpu VectorTableOffset 0
    Install Hooks
    Enable Rtc Tick

Install Hooks
    ${rtc_read}=    Catenate    SEPARATOR=\n
    ...    if offset == 0x48CC: ms = int(machine.ElapsedVirtualTime.TimeElapsed.TotalMilliseconds); count = int(ms * 32.768) & 0xFFFFFF; machine['sysbus.probe'].ControlWrite(0x100, (ms << 24) | count)
    ...    elif offset == 0x4850: value = 1
    ...    elif offset == 0x4848: value = 0
    Execute Command    sysbus SetHookAfterPeripheralRead sysbus.apb """${rtc_read}"""
    ${pmu_write}=    Catenate    SEPARATOR=\n
    ...    if offset == 0x4044: machine['sysbus.probe'].ControlWrite(0x104, value & 1)
    ...    elif offset == 0x4048 and value == 0x55AAAA55: machine['sysbus.probe'].ControlWrite(0x105, int(machine.ElapsedVirtualTime.TimeElapsed.TotalMilliseconds))
    ...    elif offset == 0x3E04: machine['sysbus.probe'].ControlWrite(0x103, int(machine.ElapsedVirtualTime.TimeElapsed.TotalMilliseconds))
    Execute Command    sysbus SetHookBeforePeripheralWrite sysbus.apb """${pmu_write}"""
    Execute Command    cpu AddHookAtInterruptBegin """if exceptionIndex == 17 or exceptionIndex == 1: machine['sysbus.rtcTick'].WriteDoubleWord(0x10C, 1); machine['sysbus.probe'].ControlWrite(0x106, self.ExecutedInstructions)"""
    Execute Command    cpu AddHookAtInterruptEnd """if exceptionIndex == 17 or exceptionIndex == 1: machine['sysbus.probe'].ControlWrite(0x107, self.ExecutedInstructions)"""
    Execute Command    cpu AddHookAtInterruptBegin """if exceptionIndex == 15 and machine['sysbus.ahb'].ControlRead(0x2004, 0) != 0 and machine['sysbus.ahb'].ControlRead(0x2008, 0) == 0: machine['sysbus.ahb'].ControlWrite(0x3001, 0); machine['sysbus.ahb'].ControlWrite(0x3003, 1); machine['sysbus.probe'].ControlWrite(0x10C, 1); machine.RequestReset()"""
    Execute Command    cpu AddHookAtInterruptBegin """if exceptionIndex == 15: machine['sysbus.probe'].ControlWrite(0x108, self.ExecutedInstructions)"""
    Execute Command    cpu AddHookAtInterruptEnd """if exceptionIndex == 15: machine['sysbus.probe'].ControlWrite(0x109, self.ExecutedInstructions)"""
    Execute Command    cpu AddHookAtWfiStateChange """machine['sysbus.probe'].ControlWrite(0x101 if isInWfi else 0x102, int(machine.ElapsedVirtualTime.TimeElapsed.TotalMilliseconds))"""

Enable Rtc Tick
    Execute Command    sysbus.rtcTick WriteDoubleWord 0x100 66000000
    Execute Command    sysbus.rtcTick WriteDoubleWord 0x108 3

Run Firmware
    [Arguments]    ${seconds}
    Execute Command    start
    Execute Command    emulation RunFor "${seconds}"

Probe Word
    [Arguments]    ${offset}
    ${value}=    Execute Command    sysbus.probe ReadDoubleWord ${offset}
    ${value}=    Convert To Integer    ${value}    base=0
    [Return]    ${value}

Ahb Command
    [Arguments]    ${command}    ${argument}=0
    ${value}=    Execute Command    sysbus.ahb ControlRead ${command} ${argument}
    ${value}=    Convert To Integer    ${value}    base=0
    [Return]    ${value}

Stategrid Has Interrupt Handlers
    ${rtc}=    Run Keyword And Return Status    Execute Command    sysbus GetSymbolAddress "RTC_IRQHandler"
    ${tick}=    Run Keyword And Return Status    Execute Command    sysbus GetSymbolAddress "SysTick_Handler"
    ${ok}=    Evaluate    ${rtc} and ${tick}
    [Return]    ${ok}

Require Runnable Stategrid Or Skip
    Create Machine For    ${STAGEGRID_ELF}
    ${ok}=    Stategrid Has Interrupt Handlers
    Skip If    not ${ok}    stategrid_single GNU ELF is a link-check image: startup.c exports only the 16 core exception vectors, so RTC_IRQHandler and SysTick_Handler are not in the image and no RTC/WDT/power-cut assertion can be evaluated. Provide a runnable stategrid ELF first.
