cmake_minimum_required(VERSION 3.20)
project(hfp_platform_matrix C ASM)

# Multi-SoC / multi-RTOS composition matrix. Every image links the same
# domains/common and components/core sources; only the SoC package, its
# adapter and the RTOS entry change. Configure with
# cmake/toolchains/arm-none-eabi.cmake.

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(APP ${CMAKE_CURRENT_SOURCE_DIR}/app)
set(ADAPTERS ${CMAKE_CURRENT_SOURCE_DIR}/adapters)
set(STUBS ${CMAKE_CURRENT_SOURCE_DIR}/stubs/include)
set(ST ${ROOT}/infra/soc/st/stm32u5)
set(NXP ${ROOT}/infra/soc/nxp/mcxn947)

set(FREERTOS_KERNEL_DIR "" CACHE PATH "FreeRTOS 11.3.3 checkout")
set(THREADX_KERNEL_DIR "" CACHE PATH "ThreadX 6.4.3 checkout")
set(UCOS3_KERNEL_DIR "" CACHE PATH "uC/OS-III 3.08.02 checkout")
set(RTTHREAD_KERNEL_DIR "$ENV{RTTHREAD_KERNEL_DIR}" CACHE PATH "RT-Thread 5.1.0 checkout")

set(HFP_WARN
    -std=c11 -Wall -Wextra -Werror -Wshadow -Wundef
    -Wstrict-prototypes -Wmissing-prototypes -Wvla)
set(HFP_COMMON
    -mcpu=cortex-m33 -mthumb -Os -g -ffunction-sections -fdata-sections
    -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-stack-protector)

set(SHARED_SOURCES
    ${APP}/app_core.c
    ${APP}/smoke.c
    ${APP}/libc_smoke.c
    ${ROOT}/domains/common/power_fsm.c
    ${ROOT}/domains/common/rtc_event.c
    ${ROOT}/domains/common/clock_timebase.c
    ${ROOT}/domains/common/spsc_ring.c
    ${ROOT}/components/core/fifo/fifo.c)
set_source_files_properties(${APP}/libc_smoke.c
    PROPERTIES COMPILE_OPTIONS "-fno-builtin")

function(hfp_image name linker)
    add_executable(${name} ${ARGN} ${SHARED_SOURCES})
    target_include_directories(${name} PRIVATE ${ROOT} ${APP} ${ADAPTERS})
    target_compile_options(${name} PRIVATE ${HFP_COMMON}
        $<$<COMPILE_LANGUAGE:C>:${HFP_WARN}>)
    target_link_options(${name} PRIVATE ${HFP_COMMON} -nostdlib
        -T ${linker} -Wl,--gc-sections -Wl,--sort-section=alignment
        -Wl,-Map=${CMAKE_BINARY_DIR}/${name}.map
        -Wl,--start-group -lgcc -Wl,--end-group)
    set_target_properties(${name} PROPERTIES SUFFIX ".elf")
endfunction()

hfp_image(stm32u5_baremetal ${ST}/stm32u5.ld
    ${ST}/clock.c ${ST}/dma.c ${ST}/lptim.c ${ST}/lvd.c ${ST}/mpu.c
    ${ST}/power.c ${ST}/startup.c ${ST}/system.c ${ST}/watchdog.c
    ${ADAPTERS}/stm32u5_port.c ${APP}/main_baremetal.c)
target_include_directories(stm32u5_baremetal PRIVATE ${ST})

hfp_image(mcxn947_baremetal ${NXP}/mcxn947.ld
    ${NXP}/clock.c ${NXP}/dma.c ${NXP}/lptim.c ${NXP}/lvd.c ${NXP}/mpu.c
    ${NXP}/power.c ${NXP}/startup.c ${NXP}/system.c ${NXP}/watchdog.c
    ${ADAPTERS}/mcxn947_port.c ${APP}/main_baremetal.c)
target_include_directories(mcxn947_baremetal PRIVATE ${NXP})

# Contract compile: the four kernels without a local checkout. The stub
# headers carry exactly the native calls each entry uses.
function(hfp_contract name entry)
    add_library(${name} OBJECT ${entry})
    target_include_directories(${name} PRIVATE ${STUBS} ${APP} ${ROOT})
    target_compile_options(${name} PRIVATE ${HFP_COMMON} ${HFP_WARN})
endfunction()

hfp_contract(contract_zephyr ${ROOT}/tests/platform/rtos/zephyr/entry_zephyr.c)
hfp_contract(contract_rtems ${ROOT}/tests/platform/rtos/rtems/entry_rtems.c)
hfp_contract(contract_ucos3 ${ROOT}/tests/platform/rtos/ucos3/entry_ucos3.c)
hfp_contract(contract_rtthread ${ROOT}/tests/platform/rtos/rtthread/entry_rtthread.c)

if(EXISTS "${FREERTOS_KERNEL_DIR}/tasks.c")
    set(FR ${FREERTOS_KERNEL_DIR}/portable/GCC/ARM_CM33_NTZ/non_secure)
    hfp_image(mcxn947_freertos ${NXP}/mcxn947.ld
        ${NXP}/clock.c ${NXP}/dma.c ${NXP}/lptim.c ${NXP}/lvd.c ${NXP}/mpu.c
        ${NXP}/power.c ${NXP}/startup.c ${NXP}/system.c ${NXP}/watchdog.c
        ${ADAPTERS}/mcxn947_port.c ${APP}/main_freertos.c ${APP}/freertos_idle.c
        ${ROOT}/tests/platform/rtos/freertos/entry_freertos.c
        ${FREERTOS_KERNEL_DIR}/tasks.c
        ${FREERTOS_KERNEL_DIR}/queue.c
        ${FREERTOS_KERNEL_DIR}/list.c
        ${FR}/port.c ${FR}/portasm.c)
    target_include_directories(mcxn947_freertos PRIVATE ${NXP}
        ${ROOT}/tests/platform/rtos/freertos
        ${FREERTOS_KERNEL_DIR}/include ${FR}
        ${CMAKE_CURRENT_SOURCE_DIR}/config
        ${CMAKE_CURRENT_SOURCE_DIR}/config/freertos)
    set_source_files_properties(
        ${FREERTOS_KERNEL_DIR}/tasks.c ${FREERTOS_KERNEL_DIR}/queue.c
        ${FREERTOS_KERNEL_DIR}/list.c ${FR}/port.c ${FR}/portasm.c
        PROPERTIES COMPILE_OPTIONS "-w;-std=gnu11")
else()
    message(STATUS "FreeRTOS kernel absent: mcxn947_freertos SKIP")
endif()

if(EXISTS "${THREADX_KERNEL_DIR}/common/src/tx_initialize_kernel_enter.c")
    file(GLOB THREADX_COMMON ${THREADX_KERNEL_DIR}/common/src/*.c)
    file(GLOB THREADX_PORT ${THREADX_KERNEL_DIR}/ports/cortex_m33/gnu/src/*.S)
    list(APPEND THREADX_PORT ${THREADX_KERNEL_DIR}/ports/cortex_m33/gnu/src/tx_thread_secure_stack.c)
    hfp_image(stm32u5_threadx ${ST}/stm32u5.ld
        ${ST}/clock.c ${ST}/dma.c ${ST}/lptim.c ${ST}/lvd.c ${ST}/mpu.c
        ${ST}/power.c ${ST}/startup.c ${ST}/system.c ${ST}/watchdog.c
        ${ADAPTERS}/stm32u5_port.c ${APP}/main_threadx.c
        ${ROOT}/tests/platform/rtos/threadx/entry_threadx.c
        ${THREADX_COMMON} ${THREADX_PORT})
    target_include_directories(stm32u5_threadx PRIVATE ${ST}
        ${ROOT}/tests/platform/rtos/threadx
        ${THREADX_KERNEL_DIR}/common/inc
        ${THREADX_KERNEL_DIR}/ports/cortex_m33/gnu/inc)
    set_source_files_properties(${THREADX_COMMON} ${THREADX_PORT}
        PROPERTIES COMPILE_OPTIONS "-w;-std=gnu11")
else()
    message(STATUS "ThreadX kernel absent: stm32u5_threadx SKIP")
endif()

if(EXISTS "${UCOS3_KERNEL_DIR}/Source/os_core.c")
    file(GLOB UCOS3_SOURCES ${UCOS3_KERNEL_DIR}/Source/*.c)
    # The __dbg unit duplicates the OS_GLOBALS storage that os_var.c owns.
    list(FILTER UCOS3_SOURCES EXCLUDE REGEX "__dbg")
    hfp_image(stm32u5_ucos3 ${ST}/stm32u5.ld
        ${ST}/clock.c ${ST}/dma.c ${ST}/lptim.c ${ST}/lvd.c ${ST}/mpu.c
        ${ST}/power.c ${ST}/startup.c ${ST}/system.c ${ST}/watchdog.c
        ${ADAPTERS}/stm32u5_port.c ${APP}/main_ucos3.c
        ${ROOT}/tests/platform/rtos/ucos3/entry_ucos3.c
        ${ROOT}/tests/platform/rtos/ucos3/port_shim.c
        ${UCOS3_SOURCES}
        ${UCOS3_KERNEL_DIR}/Ports/ARM-Cortex-M/ARMv7-M/os_cpu_c.c
        ${UCOS3_KERNEL_DIR}/Ports/ARM-Cortex-M/ARMv7-M/GNU/os_cpu_a.S)
    target_include_directories(stm32u5_ucos3 PRIVATE ${ST}
        ${ROOT}/tests/platform/rtos/ucos3
        ${ROOT}/tests/platform/rtos/ucos3/app_cfg
        ${UCOS3_KERNEL_DIR}/Source
        ${UCOS3_KERNEL_DIR}/Ports/ARM-Cortex-M/ARMv7-M
        ${UCOS3_KERNEL_DIR}/Ports/ARM-Cortex-M/ARMv7-M/GNU)
    set_source_files_properties(${UCOS3_SOURCES}
        ${UCOS3_KERNEL_DIR}/Ports/ARM-Cortex-M/ARMv7-M/os_cpu_c.c
        ${UCOS3_KERNEL_DIR}/Ports/ARM-Cortex-M/ARMv7-M/GNU/os_cpu_a.S
        PROPERTIES COMPILE_OPTIONS "-w;-std=gnu11")
else()
    message(STATUS "uC/OS-III kernel absent: stm32u5_ucos3 SKIP")
endif()

if(EXISTS "${RTTHREAD_KERNEL_DIR}/src/thread.c")
    set(RTTHREAD_SOURCES
        ${RTTHREAD_KERNEL_DIR}/src/clock.c
        ${RTTHREAD_KERNEL_DIR}/src/components.c
        ${RTTHREAD_KERNEL_DIR}/src/cpu.c
        ${RTTHREAD_KERNEL_DIR}/src/idle.c
        ${RTTHREAD_KERNEL_DIR}/src/ipc.c
        ${RTTHREAD_KERNEL_DIR}/src/irq.c
        ${RTTHREAD_KERNEL_DIR}/src/kservice.c
        ${RTTHREAD_KERNEL_DIR}/src/object.c
        ${RTTHREAD_KERNEL_DIR}/src/scheduler_comm.c
        ${RTTHREAD_KERNEL_DIR}/src/scheduler_up.c
        ${RTTHREAD_KERNEL_DIR}/src/thread.c
        ${RTTHREAD_KERNEL_DIR}/src/timer.c
        ${RTTHREAD_KERNEL_DIR}/src/klibc/kstdio.c
        ${RTTHREAD_KERNEL_DIR}/src/klibc/kstring.c
        ${RTTHREAD_KERNEL_DIR}/libcpu/arm/cortex-m33/context_gcc.S
        ${RTTHREAD_KERNEL_DIR}/libcpu/arm/cortex-m33/cpuport.c
        ${RTTHREAD_KERNEL_DIR}/libcpu/arm/cortex-m33/trustzone.c)
    hfp_image(stm32u5_rtthread ${ST}/stm32u5.ld
        ${ST}/clock.c ${ST}/dma.c ${ST}/lptim.c ${ST}/lvd.c ${ST}/mpu.c
        ${ST}/power.c ${ST}/startup.c ${ST}/system.c ${ST}/watchdog.c
        ${ADAPTERS}/stm32u5_port.c ${APP}/main_rtthread.c
        ${ROOT}/tests/platform/rtos/rtthread/entry_rtthread.c
        ${ROOT}/tests/platform/rtos/rtthread/rtthread_port.c
        ${RTTHREAD_SOURCES})
    target_include_directories(stm32u5_rtthread PRIVATE ${ST}
        ${ROOT}/tests/platform/rtos/rtthread
        ${RTTHREAD_KERNEL_DIR}/include
        ${RTTHREAD_KERNEL_DIR}/libcpu/arm/cortex-m33
        ${CMAKE_CURRENT_SOURCE_DIR}/config
        ${CMAKE_CURRENT_SOURCE_DIR}/config/rtthread)
    set_source_files_properties(${RTTHREAD_SOURCES} PROPERTIES
        COMPILE_OPTIONS "-w;-std=gnu11;-D__RT_KERNEL_SOURCE__;-D__RT_IPC_SOURCE__")
else()
    message(STATUS "RT-Thread kernel absent: stm32u5_rtthread SKIP")
endif()
