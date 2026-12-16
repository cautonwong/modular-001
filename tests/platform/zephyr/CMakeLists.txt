cmake_minimum_required(VERSION 3.20.0)

set(DTC_OVERLAY_FILE ${CMAKE_CURRENT_SOURCE_DIR}/app.overlay)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(hfp_stm32u5_zephyr)

get_filename_component(HFP_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}" REALPATH)
get_filename_component(HFP_ROOT "${HFP_APP_DIR}/../../.." ABSOLUTE)
set(HFP_PLATFORM ${HFP_ROOT}/tests/platform)
set(HFP_ST ${HFP_ROOT}/infra/soc/st/stm32u5)

target_sources(app PRIVATE
    ${HFP_PLATFORM}/rtos/zephyr/entry_zephyr.c
    ${HFP_PLATFORM}/app/main_zephyr.c
    ${HFP_PLATFORM}/app/app_core.c
    ${HFP_PLATFORM}/app/smoke.c
    ${HFP_PLATFORM}/adapters/stm32u5_port.c
    ${HFP_ROOT}/domains/common/power_fsm.c
    ${HFP_ROOT}/domains/common/rtc_event.c
    ${HFP_ROOT}/domains/common/clock_timebase.c
    ${HFP_ROOT}/domains/common/spsc_ring.c
    ${HFP_ROOT}/components/core/fifo/fifo.c
    ${HFP_ST}/clock.c
    ${HFP_ST}/dma.c
    ${HFP_ST}/lptim.c
    ${HFP_ST}/lvd.c
    ${HFP_ST}/mpu.c
    ${HFP_ST}/power.c
    ${HFP_ST}/system.c
    ${HFP_ST}/watchdog.c)

target_include_directories(app PRIVATE
    ${HFP_ROOT}
    ${HFP_PLATFORM}/app
    ${HFP_PLATFORM}/adapters
    ${HFP_PLATFORM}/rtos/zephyr)

zephyr_linker_sources(RAM_SECTIONS ${CMAKE_CURRENT_SOURCE_DIR}/smoke.ld)
