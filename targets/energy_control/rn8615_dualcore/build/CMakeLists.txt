cmake_minimum_required(VERSION 3.20)
project(energy_control_rn8615_dualcore C ASM)

# targets/energy_control/rn8615_dualcore/build -> repository root.
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../..)
set(TARGET_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(BOARD ${TARGET_DIR}/board)
set(CORE0 ${TARGET_DIR}/core0)
set(CORE1 ${TARGET_DIR}/core1)
set(FREESTANDING ${TARGET_DIR}/freestanding)
set(SOC ${ROOT}/infra/soc/renergy/rn8615)

# The pinned RISC-V toolchain ships no C library; every translation unit
# compiles against the two-image freestanding shim.
include_directories(${FREESTANDING}/include)

set(FREERTOS_KERNEL_DIR
    "${ROOT}/infra/third_party/freertos/FreeRTOS-KernelV11.3.3"
    CACHE PATH "FreeRTOS 11.3.3 kernel checkout")
set(FREERTOS_PORT ${FREERTOS_KERNEL_DIR}/portable/GCC/RISC-V)
set(FREERTOS_EXT
    ${FREERTOS_PORT}/chip_specific_extensions/RV32I_CLINT_no_extensions)

# ThreadX 6.4.3 ships an xlen-aware RISC-V GNU port; the chip-specific
# low-level trap/timer glue lives in core0/threadx_trap.S and core0/threadx_port.c.
# A missing checkout skips only core0_threadx; the other images stay buildable.
set(THREADX_KERNEL_DIR
    "$ENV{THREADX_KERNEL_DIR}"
    CACHE PATH "ThreadX 6.4.3 checkout")
set(HFP_REQUIRE_THREADX "$ENV{HFP_REQUIRE_THREADX}" CACHE BOOL
    "Fail configuration when the ThreadX 6.4.3 checkout is missing")
if(EXISTS "${THREADX_KERNEL_DIR}/common/src/tx_initialize_kernel_enter.c")
    set(HFP_HAVE_THREADX ON)
elseif(HFP_REQUIRE_THREADX)
    message(FATAL_ERROR
        "ThreadX 6.4.3 kernel not found. Set THREADX_KERNEL_DIR to a v6.4.3 checkout.")
else()
    set(HFP_HAVE_THREADX OFF)
    message(STATUS
        "ThreadX 6.4.3 kernel not found at '${THREADX_KERNEL_DIR}'; skipping core0_threadx. Set THREADX_KERNEL_DIR or -DHFP_REQUIRE_THREADX=ON to require it.")
endif()
set(THREADX_PORT ${THREADX_KERNEL_DIR}/ports/risc-v64/gnu)

add_compile_options(-ffreestanding -Os -g
    -ffunction-sections -fdata-sections -fno-unwind-tables
    -fno-asynchronous-unwind-tables -fno-stack-protector
    -Werror=incompatible-pointer-types)
add_compile_options($<$<COMPILE_LANGUAGE:C>:-fstack-usage>
                    $<$<COMPILE_LANGUAGE:C>:-fcallgraph-info=su>)

set(HFP_TARGET_PLANE targets/energy_control/rn8615_dualcore)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/product_manifest.py
            --cmake rn8615_dualcore
            --output ${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake
    RESULT_VARIABLE PRODUCT_RESULT)
if(NOT PRODUCT_RESULT EQUAL 0)
    message(FATAL_ERROR "failed to resolve the product recipe")
endif()
include(${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake)

set(HFP_ROOT ${ROOT})
include(${ROOT}/cmake/hfp_visibility.cmake)

set(HFP_COMPONENT_LIBS "")
set(CORE1_COMPONENT_LIBS "")
foreach(component ${PRODUCT_COMPONENT_ORDER})
    string(REPLACE "." "_" variable "${component}")
    string(REPLACE "-" "_" variable "${variable}")
    string(REPLACE "." "_" flat "${component}")
    string(REPLACE "-" "_" flat "${flat}")
    set(sources ${PRODUCT_COMPONENT_${variable}_SOURCES})
    if(NOT sources)
        continue()
    endif()
    list(TRANSFORM sources PREPEND "${ROOT}/")
    if(component MATCHES "^domain\\.")
        set(library "hfp_domains_${flat}")
        set(view domains)
    elseif(component MATCHES "^core\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    elseif(component MATCHES "^protocol\\." OR component MATCHES "^services\\."
            OR component MATCHES "^ipc\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    else()
        message(FATAL_ERROR "no plane library rule for ${component}")
    endif()
    hfp_object_library(${library} VIEW ${view} SOURCES ${sources})
    if(TARGET ${library})
        list(APPEND HFP_COMPONENT_LIBS ${library})
        if(component MATCHES "^(domain|ipc)\\.")
            list(APPEND CORE1_COMPONENT_LIBS ${library})
        endif()
    endif()
endforeach()

file(GLOB SOC_SOURCES CONFIGURE_DEPENDS ${SOC}/*.c ${SOC}/*.S)
hfp_object_library(hfp_soc_core0 VIEW infra SOURCES ${SOC_SOURCES})
target_compile_definitions(hfp_soc_core0 PRIVATE ND_RN8615_SYSTIMER_TICK=327)
target_include_directories(hfp_soc_core0 PRIVATE ${SOC})

hfp_object_library(hfp_soc_core1 VIEW infra SOURCES ${SOC_SOURCES})
target_compile_definitions(hfp_soc_core1 PRIVATE
    ND_RN8615_CORE1 ND_RN8615_SYSTIMER_TICK=327)
target_include_directories(hfp_soc_core1 PRIVATE ${SOC})

hfp_object_library(hfp_board_core0
    VIEW domains components infra ${HFP_TARGET_PLANE}
    SOURCES ${BOARD}/board.c)
target_include_directories(hfp_board_core0 PRIVATE ${SOC} ${BOARD})

hfp_object_library(hfp_board_core1
    VIEW domains components infra ${HFP_TARGET_PLANE}
    SOURCES ${BOARD}/board.c)
target_compile_definitions(hfp_board_core1 PRIVATE ND_RN8615_CORE1)
target_include_directories(hfp_board_core1 PRIVATE ${SOC} ${BOARD})

hfp_object_library(hfp_freestanding
    VIEW domains components infra ${HFP_TARGET_PLANE}
    SOURCES ${FREESTANDING}/libc_min.c)
# Non-LTO so the compiler-emitted calls resolve at link time; the
# LTO partitions then see ordinary definitions.
target_compile_options(hfp_freestanding PRIVATE -fno-builtin -fno-lto)

if(EXISTS "${FREERTOS_KERNEL_DIR}/tasks.c")
    hfp_object_library(hfp_freertos
        VIEW infra
        SOURCES
            ${FREERTOS_KERNEL_DIR}/tasks.c
            ${FREERTOS_KERNEL_DIR}/queue.c
            ${FREERTOS_KERNEL_DIR}/list.c
            ${FREERTOS_PORT}/port.c
            ${FREERTOS_PORT}/portASM.S)
    target_include_directories(hfp_freertos PRIVATE
        ${FREERTOS_KERNEL_DIR}/include
        ${FREERTOS_PORT}
        ${FREERTOS_EXT}
        ${CORE0}
        ${FREESTANDING}/include)
    target_compile_options(hfp_freertos PRIVATE -w)
else()
    message(FATAL_ERROR "FreeRTOS kernel absent at ${FREERTOS_KERNEL_DIR}")
endif()

# The kernel tree stays outside the repository; the port's
# tx_initialize_low_level.S is RV64 and is not compiled - threadx_trap.S
# provides the RV32 version. tx_thread_context_restore.S is also overridden:
# upstream line 263 hardcodes a 240-byte RV64 mepc slot, which reads past the
# 128-byte RV32 frame.
if(HFP_HAVE_THREADX)
    file(GLOB THREADX_COMMON_SOURCES CONFIGURE_DEPENDS
        ${THREADX_KERNEL_DIR}/common/src/*.c)
    add_library(hfp_threadx OBJECT
        ${THREADX_COMMON_SOURCES}
        ${THREADX_PORT}/src/tx_thread_context_save.S
        ${CORE0}/tx_thread_context_restore.S
        ${THREADX_PORT}/src/tx_thread_interrupt_control.S
        ${THREADX_PORT}/src/tx_thread_schedule.S
        ${THREADX_PORT}/src/tx_thread_stack_build.S
        ${THREADX_PORT}/src/tx_thread_system_return.S
        ${THREADX_PORT}/src/tx_timer_interrupt.c)
    target_include_directories(hfp_threadx PRIVATE
        ${THREADX_KERNEL_DIR}/common/inc
        ${THREADX_PORT}/inc
        ${CORE0}
        ${FREESTANDING}/include)
    target_compile_definitions(hfp_threadx PRIVATE TX_INCLUDE_USER_DEFINE_FILE)
endif()

hfp_include_view(core0_view domains components infra ${HFP_TARGET_PLANE})
hfp_include_view(core1_view domains components infra ${HFP_TARGET_PLANE})

add_executable(core0_baremetal
    ${CORE0}/main_baremetal.c ${CORE0}/app_core.c)
target_include_directories(core0_baremetal PRIVATE
    ${HFP_VIEW_core0_view} ${CORE0} ${BOARD} ${SOC}
    ${FREESTANDING}/include)
target_link_libraries(core0_baremetal PRIVATE
    hfp_board_core0 hfp_soc_core0 hfp_freestanding ${HFP_COMPONENT_LIBS} gcc)
target_link_options(core0_baremetal PRIVATE
    -nostdlib -T ${BOARD}/rn8615_core0.ld
    -Wl,-u,app_core_diag_dump
    -Wl,--gc-sections -Wl,--sort-section=alignment
    -Wl,-Map=${CMAKE_BINARY_DIR}/core0_baremetal.map
    -Wl,--start-group -lgcc -Wl,--end-group)
set_target_properties(core0_baremetal PROPERTIES SUFFIX ".elf")
add_custom_command(TARGET core0_baremetal POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:core0_baremetal>
            ${CMAKE_BINARY_DIR}/core0_baremetal.bin
    COMMAND python3 ${ROOT}/tools/generators/size_report.py ${CMAKE_NM}
            $<TARGET_FILE:core0_baremetal>
            ${CMAKE_BINARY_DIR}/core0_baremetal.bin
    VERBATIM)

add_executable(core0_freertos
    ${CORE0}/entry_freertos.c ${CORE0}/app_core.c
    ${CORE0}/freertos_riscv.c ${CORE0}/freertos_idle.c)
target_include_directories(core0_freertos PRIVATE
    ${HFP_VIEW_core0_view} ${CORE0} ${BOARD} ${SOC}
    ${FREERTOS_KERNEL_DIR}/include ${FREERTOS_PORT} ${FREERTOS_EXT}
    ${FREESTANDING}/include)
target_link_libraries(core0_freertos PRIVATE
    hfp_board_core0 hfp_soc_core0 hfp_freertos hfp_freestanding
    ${HFP_COMPONENT_LIBS} gcc)
target_link_options(core0_freertos PRIVATE
    -nostdlib -T ${BOARD}/rn8615_core0.ld
    -Wl,-u,app_core_diag_dump
    -Wl,--gc-sections -Wl,--sort-section=alignment
    -Wl,-Map=${CMAKE_BINARY_DIR}/core0_freertos.map
    -Wl,--start-group -lgcc -Wl,--end-group)
set_target_properties(core0_freertos PROPERTIES SUFFIX ".elf")
add_custom_command(TARGET core0_freertos POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:core0_freertos>
            ${CMAKE_BINARY_DIR}/core0_freertos.bin
    COMMAND python3 ${ROOT}/tools/generators/size_report.py ${CMAKE_NM}
            $<TARGET_FILE:core0_freertos>
            ${CMAKE_BINARY_DIR}/core0_freertos.bin
    VERBATIM)

if(HFP_HAVE_THREADX)
    add_executable(core0_threadx
        ${CORE0}/app_core.c
        ${CORE0}/entry_threadx.c
        ${CORE0}/threadx_port.c ${CORE0}/threadx_trap.S)
    target_include_directories(core0_threadx PRIVATE
        ${HFP_VIEW_core0_view} ${CORE0} ${BOARD} ${SOC}
        ${THREADX_KERNEL_DIR}/common/inc ${THREADX_PORT}/inc
        ${FREESTANDING}/include)
    target_compile_definitions(core0_threadx PRIVATE TX_INCLUDE_USER_DEFINE_FILE)
    target_link_libraries(core0_threadx PRIVATE
        hfp_board_core0 hfp_soc_core0 hfp_threadx hfp_freestanding
        ${HFP_COMPONENT_LIBS} gcc)
    target_link_options(core0_threadx PRIVATE
        -nostdlib -T ${BOARD}/rn8615_core0.ld
        -Wl,-u,app_core_diag_dump
        -Wl,--gc-sections -Wl,--sort-section=alignment
        -Wl,-Map=${CMAKE_BINARY_DIR}/core0_threadx.map
        -Wl,--start-group -lgcc -Wl,--end-group)
    set_target_properties(core0_threadx PROPERTIES SUFFIX ".elf")
    add_custom_command(TARGET core0_threadx POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:core0_threadx>
                ${CMAKE_BINARY_DIR}/core0_threadx.bin
        COMMAND python3 ${ROOT}/tools/generators/size_report.py ${CMAKE_NM}
                $<TARGET_FILE:core0_threadx>
                ${CMAKE_BINARY_DIR}/core0_threadx.bin
        VERBATIM)
endif()

add_executable(core1 ${CORE1}/main.c ${CORE1}/protection.c)
target_include_directories(core1 PRIVATE
    ${HFP_VIEW_core1_view} ${CORE1} ${BOARD} ${SOC}
    ${FREESTANDING}/include)
target_link_libraries(core1 PRIVATE
    hfp_board_core1 hfp_soc_core1 hfp_freestanding ${CORE1_COMPONENT_LIBS} gcc)
target_link_options(core1 PRIVATE
    -nostdlib -T ${BOARD}/rn8615_core1.ld
    -Wl,--gc-sections -Wl,--sort-section=alignment
    -Wl,-Map=${CMAKE_BINARY_DIR}/core1.map
    -Wl,--start-group -lgcc -Wl,--end-group)
set_target_properties(core1 PROPERTIES SUFFIX ".elf")
add_custom_command(TARGET core1 POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:core1>
            ${CMAKE_BINARY_DIR}/core1.bin
    COMMAND python3 ${ROOT}/tools/generators/size_report.py ${CMAKE_NM}
            $<TARGET_FILE:core1> ${CMAKE_BINARY_DIR}/core1.bin
    VERBATIM)
