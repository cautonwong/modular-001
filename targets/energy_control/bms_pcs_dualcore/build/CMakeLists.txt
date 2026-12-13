cmake_minimum_required(VERSION 3.20)
project(energy_control_bms_pcs_dualcore C)

# targets/energy_control/bms_pcs_dualcore/build -> repository root.
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../..)
set(TARGET_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(BOARD ${TARGET_DIR}/board)
set(CORE0 ${TARGET_DIR}/core0)
set(CORE1 ${TARGET_DIR}/core1)

set(FREERTOS_KERNEL_DIR
    "${ROOT}/infra/third_party/freertos/FreeRTOS-KernelV11.3.3"
    CACHE PATH "FreeRTOS 11.3.3 kernel checkout")
set(FREERTOS ${FREERTOS_KERNEL_DIR})
set(FREERTOS_PORT ${FREERTOS}/portable/GCC/ARM_CM33_NTZ/non_secure)
if(NOT EXISTS "${FREERTOS}/tasks.c" OR NOT EXISTS "${FREERTOS_PORT}/port.c")
    message(FATAL_ERROR
        "FreeRTOS kernel not found at ${FREERTOS}. Set FREERTOS_KERNEL_DIR to a FreeRTOS 11.3.3 checkout.")
endif()

add_compile_options(-fstack-usage -fcallgraph-info=su)
add_compile_options(
    -mcpu=cortex-m33 -mthumb -ffreestanding -Os -g -flto
    -ffunction-sections -fdata-sections -fno-unwind-tables
    -fno-asynchronous-unwind-tables
    -Werror=incompatible-pointer-types)

set(HFP_TARGET_PLANE targets/energy_control/bms_pcs_dualcore)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/product_manifest.py
            --cmake bms_pcs_dualcore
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
    elseif(component MATCHES "^core\\." OR component MATCHES "^ipc\\."
            OR component MATCHES "^services\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    elseif(component MATCHES "^storage\\." OR component MATCHES "^security\\."
            OR component MATCHES "^protocol\\." OR component MATCHES "^profiles\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    elseif(component MATCHES "^driver\\.")
        set(library "hfp_infra_${flat}")
        set(view infra)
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

set(SOC ${ROOT}/infra/soc/nxp/mcxn947)
file(GLOB SOC_SOURCES CONFIGURE_DEPENDS ${SOC}/*.c)
hfp_object_library(hfp_soc VIEW infra SOURCES ${SOC_SOURCES})
target_include_directories(hfp_soc PRIVATE ${SOC})

hfp_object_library(hfp_board
    VIEW domains components infra ${HFP_TARGET_PLANE}
    SOURCES ${BOARD}/board.c)
target_include_directories(hfp_board PRIVATE ${SOC})

hfp_object_library(hfp_freertos
    VIEW infra
    SOURCES
        ${FREERTOS}/tasks.c
        ${FREERTOS}/queue.c
        ${FREERTOS}/list.c
        ${FREERTOS_PORT}/port.c
        ${FREERTOS_PORT}/portasm.c)
target_include_directories(hfp_freertos PRIVATE
    ${FREERTOS}/include
    ${FREERTOS_PORT}
    ${CORE0})
# The hand-written port assembly loads its literals PC-relative; compiling it
# into the whole-program LTO unit at the product's default -O0 let a literal
# pool land more than 4 KiB away (assembler "offset out of range" once the
# closure grew). Keep the vendor port files out of LTO; they are asm-level
# wrappers and lose nothing from it.
set_source_files_properties(
    ${FREERTOS_PORT}/port.c ${FREERTOS_PORT}/portasm.c
    PROPERTIES COMPILE_OPTIONS "-fno-lto")

# Core 0 app sources compile into the executable's own analysis directory;
# that is the layout the W3-02 measured budgets were taken with.
set(CORE0_SOURCES
    ${CORE0}/main.c
    ${CORE0}/app_core.c
    ${CORE0}/freertos_idle.c
    ${ROOT}/infra/rtos/freertos/entry_freertos.c)
set(CORE1_SOURCES
    ${CORE1}/entry_baremetal.c
    ${CORE1}/protection.c)

hfp_include_view(core0_view domains components infra ${HFP_TARGET_PLANE})
hfp_include_view(core1_view domains components infra ${HFP_TARGET_PLANE})

add_executable(core0 ${CORE0_SOURCES} ${CORE0}/image_stub.c)
target_include_directories(core0 PRIVATE
    ${HFP_VIEW_core0_view}
    ${CORE0}
    ${BOARD}
    ${SOC}
    ${FREERTOS}/include
    ${FREERTOS_PORT})
target_link_libraries(core0 PRIVATE
    hfp_board hfp_soc hfp_freertos ${HFP_COMPONENT_LIBS})
target_link_options(core0 PRIVATE
    -mcpu=cortex-m33 -mthumb -nostartfiles -flto
    -fstack-usage -fcallgraph-info=su
    -T ${BOARD}/mcxn947_core0.ld
    -Wl,--gc-sections
    -Wl,--sort-section=alignment
    -Wl,-Map=${CMAKE_BINARY_DIR}/core0.map)
set_target_properties(core0 PROPERTIES SUFFIX ".elf")

add_executable(core1 ${CORE1_SOURCES} ${CORE0}/image_stub.c)
target_include_directories(core1 PRIVATE
    ${HFP_VIEW_core1_view}
    ${CORE1}
    ${BOARD}
    ${SOC})
target_link_libraries(core1 PRIVATE
    hfp_board hfp_soc ${CORE1_COMPONENT_LIBS})
target_link_options(core1 PRIVATE
    -mcpu=cortex-m33 -mthumb -nostartfiles -flto
    -fstack-usage -fcallgraph-info=su
    -T ${BOARD}/mcxn947_core1.ld
    -Wl,--gc-sections
    -Wl,--sort-section=alignment
    -Wl,-Map=${CMAKE_BINARY_DIR}/core1.map)
set_target_properties(core1 PROPERTIES SUFFIX ".elf")

foreach(image core0 core1)
    add_custom_command(TARGET ${image} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${image}>
                ${CMAKE_BINARY_DIR}/${image}.bin
        COMMAND python3 ${ROOT}/tools/generators/size_report.py ${CMAKE_NM}
                $<TARGET_FILE:${image}> ${CMAKE_BINARY_DIR}/${image}.bin
        VERBATIM)
endforeach()
