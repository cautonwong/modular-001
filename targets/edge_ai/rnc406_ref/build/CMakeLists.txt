cmake_minimum_required(VERSION 3.20)
project(edge_ai_rnc406_ref C ASM)

# targets/edge_ai/rnc406_ref/build -> repository root.
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../..)
set(TARGET_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(BOARD ${TARGET_DIR}/board)
set(CORE0 ${TARGET_DIR}/core0)
set(CORE1 ${TARGET_DIR}/core1)
set(COMMON ${TARGET_DIR}/common)

set(FREERTOS_KERNEL_DIR
    "${ROOT}/infra/third_party/freertos/FreeRTOS-KernelV11.3.3"
    CACHE PATH "FreeRTOS 11.3.3 kernel checkout")
set(THREADX_KERNEL_DIR
    "$ENV{THREADX_KERNEL_DIR}"
    CACHE PATH "ThreadX 6.4.3 checkout")
set(HFP_REQUIRE_THREADX "$ENV{HFP_REQUIRE_THREADX}" CACHE BOOL
    "Fail configuration when the ThreadX 6.4.3 checkout is missing")
if(NOT EXISTS "${FREERTOS_KERNEL_DIR}/tasks.c")
    message(FATAL_ERROR
        "FreeRTOS kernel not found at ${FREERTOS_KERNEL_DIR}.")
endif()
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
set(FREERTOS_PORT ${FREERTOS_KERNEL_DIR}/portable/GCC/RISC-V)
set(THREADX_PORT ${THREADX_KERNEL_DIR}/ports/risc-v64/gnu)

add_compile_options(-march=rv32imac -mabi=ilp32)
add_compile_options(
    $<$<COMPILE_LANGUAGE:C>:-ffreestanding>
    $<$<COMPILE_LANGUAGE:C>:-Os>
    $<$<COMPILE_LANGUAGE:C>:-g>
    $<$<COMPILE_LANGUAGE:C>:-fno-builtin>
    $<$<COMPILE_LANGUAGE:C>:-fno-common>
    $<$<COMPILE_LANGUAGE:C>:-msmall-data-limit=0>
    $<$<COMPILE_LANGUAGE:C>:-ffunction-sections>
    $<$<COMPILE_LANGUAGE:C>:-fdata-sections>
    $<$<COMPILE_LANGUAGE:C>:-fno-unwind-tables>
    $<$<COMPILE_LANGUAGE:C>:-fno-asynchronous-unwind-tables>
    $<$<COMPILE_LANGUAGE:C>:-fstack-usage>
    $<$<COMPILE_LANGUAGE:C>:-fcallgraph-info=su>
    $<$<COMPILE_LANGUAGE:C>:-Werror=incompatible-pointer-types>
    $<$<COMPILE_LANGUAGE:ASM>:-ffunction-sections>
    $<$<COMPILE_LANGUAGE:ASM>:-fdata-sections>)

set(HFP_TARGET_PLANE targets/edge_ai/rnc406_ref)
find_package(Python3 COMPONENTS Interpreter REQUIRED)
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/product_manifest.py
            --cmake rnc406_ref
            --output ${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake
    RESULT_VARIABLE PRODUCT_RESULT)
if(NOT PRODUCT_RESULT EQUAL 0)
    message(FATAL_ERROR "failed to resolve the product recipe")
endif()
include(${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake)
set(HFP_ROOT ${ROOT})
include(${ROOT}/cmake/hfp_visibility.cmake)

hfp_include_view(core0_view domains components infra ${HFP_TARGET_PLANE})
hfp_include_view(core1_view domains components infra ${HFP_TARGET_PLANE})

# One object library per selected component. The only non-platform selection
# here is ipc.amp; the SoC package is compiled from PRODUCT_SOC below.
set(HFP_COMPONENT_LIBS "")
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
    hfp_object_library(hfp_comp_${flat} VIEW domains components SOURCES ${sources})
    list(APPEND HFP_COMPONENT_LIBS hfp_comp_${flat})
endforeach()

set(SOC ${ROOT}/infra/soc/renergy/rnc406)
file(GLOB SOC_SOURCES CONFIGURE_DEPENDS ${SOC}/*.c ${SOC}/*.S)
hfp_object_library(hfp_soc VIEW infra SOURCES ${SOC_SOURCES})
target_include_directories(hfp_soc PRIVATE ${SOC})

hfp_object_library(hfp_board
    VIEW domains components infra ${HFP_TARGET_PLANE}
    SOURCES ${BOARD}/board.c)
target_include_directories(hfp_board PRIVATE ${BOARD} ${TARGET_DIR} ${SOC})

add_library(hfp_freertos OBJECT
    ${FREERTOS_KERNEL_DIR}/tasks.c
    ${FREERTOS_KERNEL_DIR}/queue.c
    ${FREERTOS_KERNEL_DIR}/list.c
    ${FREERTOS_PORT}/port.c
    ${FREERTOS_PORT}/portASM.S)
target_include_directories(hfp_freertos PRIVATE
    ${FREERTOS_KERNEL_DIR}/include
    ${FREERTOS_PORT}
    ${FREERTOS_PORT}/chip_specific_extensions/RV32I_CLINT_no_extensions
    ${COMMON}/freestanding
    ${CORE0})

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
        ${COMMON}/freestanding
        ${CORE0})
    target_compile_definitions(hfp_threadx PRIVATE TX_INCLUDE_USER_DEFINE_FILE)
endif()

function(rnc406_executable name linker view)
    add_executable(${name} ${ARGN})
    target_include_directories(${name} PRIVATE
        ${view} ${CORE0} ${CORE1} ${COMMON} ${COMMON}/freestanding ${BOARD}
        ${TARGET_DIR} ${SOC})
    target_link_libraries(${name} PRIVATE
        hfp_board hfp_soc ${HFP_COMPONENT_LIBS} ${RNC406_EXTRA_LIBS})
    target_link_options(${name} PRIVATE
        -march=rv32imac -mabi=ilp32 -nostartfiles -nostdlib
        -T ${linker}
        -Wl,--gc-sections
        -Wl,--sort-section=alignment
        -Wl,-Map=${CMAKE_BINARY_DIR}/${name}.map)
    target_link_libraries(${name} PRIVATE gcc)
    set_target_properties(${name} PROPERTIES SUFFIX ".elf")
    add_custom_command(TARGET ${name} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${name}>
                ${CMAKE_BINARY_DIR}/${name}.bin
        COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/generators/size_report.py
                ${CMAKE_NM} $<TARGET_FILE:${name}>
                ${CMAKE_BINARY_DIR}/${name}.bin
        VERBATIM)
endfunction()

set(RNC406_EXTRA_LIBS "")
rnc406_executable(core0_baremetal ${BOARD}/rnc406_core0.ld
    ${HFP_VIEW_core0_view}
    ${CORE0}/entry_baremetal.c
    ${CORE0}/app_core.c
    ${COMMON}/support.c)
target_link_options(core0_baremetal PRIVATE -Wl,-u,app_core_diag_dump)

set(RNC406_EXTRA_LIBS hfp_freertos)
target_include_directories(hfp_freertos PUBLIC ${CORE0})
rnc406_executable(core0_freertos ${BOARD}/rnc406_core0.ld
    ${HFP_VIEW_core0_view}
    ${CORE0}/entry_freertos.c
    ${CORE0}/freertos_port.c
    ${CORE0}/app_core.c
    ${COMMON}/support.c)
target_link_options(core0_freertos PRIVATE -Wl,-u,app_core_diag_dump)
target_include_directories(core0_freertos PRIVATE
    ${FREERTOS_KERNEL_DIR}/include
    ${FREERTOS_PORT}
    ${FREERTOS_PORT}/chip_specific_extensions/RV32I_CLINT_no_extensions)

if(HFP_HAVE_THREADX)
    set(RNC406_EXTRA_LIBS hfp_threadx)
    rnc406_executable(core0_threadx ${BOARD}/rnc406_core0.ld
        ${HFP_VIEW_core0_view}
        ${CORE0}/entry_threadx.c
        ${CORE0}/threadx_port.c
        ${CORE0}/threadx_trap.S
        ${CORE0}/app_core.c
        ${COMMON}/support.c)
    target_link_options(core0_threadx PRIVATE -Wl,-u,app_core_diag_dump)
    target_include_directories(core0_threadx PRIVATE
        ${THREADX_KERNEL_DIR}/common/inc
        ${THREADX_PORT}/inc)
    target_compile_definitions(core0_threadx PRIVATE TX_INCLUDE_USER_DEFINE_FILE)
endif()

set(RNC406_EXTRA_LIBS "")
rnc406_executable(core1_baremetal ${BOARD}/rnc406_core1.ld
    ${HFP_VIEW_core1_view}
    ${CORE1}/entry_baremetal.c
    ${CORE1}/protection.c
    ${COMMON}/support.c)
