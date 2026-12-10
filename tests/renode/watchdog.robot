*** Settings ***
Documentation    WDT kick interval must stay below the 2 s PMU watchdog period.
Resource         common.robot

*** Test Cases ***
IDIS Watchdog Is Kicked More Often Than Its 2 s Period
    Create Machine For    ${IDIS_ELF}
    Run Firmware    6
    ${seen}=    Probe Word    0x1C
    Should Be Equal As Integers    ${seen}    1    msg=the PMU WDTEN enable bit was never observed
    ${kicks}=    Probe Word    0x20
    Should Be True    ${kicks} >= 4    msg=only ${kicks} watchdog kicks were observed
    ${maxgap}=    Probe Word    0x24
    Should Be True    ${maxgap} > 0    msg=only one kick was observed; the interval cannot be measured
    Should Be True    ${maxgap} < 2000    msg=maximum WDT kick gap was ${maxgap} ms, at or above the 2000 ms watchdog period
    Log    WDT kicks=${kicks} max-gap=${maxgap} ms

Stategrid Watchdog Is Kicked More Often Than Its 2 s Period
    Require Runnable Stategrid Or Skip
    Run Firmware    6
    ${seen}=    Probe Word    0x1C
    Should Be Equal As Integers    ${seen}    1    msg=the PMU WDTEN enable bit was never observed
    ${kicks}=    Probe Word    0x20
    Should Be True    ${kicks} >= 4    msg=only ${kicks} watchdog kicks were observed
    ${maxgap}=    Probe Word    0x24
    Should Be True    ${maxgap} > 0
    Should Be True    ${maxgap} < 2000    msg=maximum WDT kick gap was ${maxgap} ms
    Log    WDT kicks=${kicks} max-gap=${maxgap} ms
