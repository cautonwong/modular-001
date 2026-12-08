cmake_minimum_required(VERSION 3.20)
project(edge_ai_arc_diag_node C)

# targets/edge_ai/arc_diag_node/build -> repository root.
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../..)
set(TARGET_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(BOARD ${TARGET_DIR}/board)
set(CORE0 ${TARGET_DIR}/core0)
set(CORE1 ${TARGET_DIR}/core1)

# The kernel is an external checkout; only the target build needs it.
set(FREERTOS_KERNEL_DIR
    "${ROOT}/infra/third_party/freertos/FreeRTOS-KernelV11.3.3"
    CACHE PATH "FreeRTOS 11.3.3 kernel checkout")
set(FREERTOS ${FREERTOS_KERNEL_DIR})
set(FREERTOS_PORT ${FREERTOS}/portable/GCC/ARM_CM33_NTZ/non_secure)
if(NOT EXISTS "${FREERTOS}/tasks.c" OR NOT EXISTS "${FREERTOS_PORT}/port.c")
    message(FATAL_ERROR
        "FreeRTOS kernel not found at ${FREERTOS}. Set FREERTOS_KERNEL_DIR to a FreeRTOS 11.3.3 checkout.")
endif()

# Analysis outputs only: check_elf_budgets.py reads the .su frames and .ci
# call graph. These flags must not change codegen or emitted sections.
add_compile_options(-fstack-usage -fcallgraph-info=su)
add_compile_options(
    -mcpu=cortex-m33 -mthumb -ffreestanding -Os -g
    -ffunction-sections -fdata-sections -fno-unwind-tables
    -fno-asynchronous-unwind-tables
    -Werror=incompatible-pointer-types)

set(HFP_TARGET_PLANE targets/edge_ai/arc_diag_node)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/product_manifest.py
            --cmake arc_diag_node
            --output ${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake
    RESULT_VARIABLE PRODUCT_RESULT)
if(NOT PRODUCT_RESULT EQUAL 0)
    message(FATAL_ERROR "failed to resolve the product recipe")
endif()
include(${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake)

set(HFP_ROOT ${ROOT})
include(${ROOT}/cmake/hfp_visibility.cmake)

# Profile M static module slots. module_slots.c is a target source linked
# into core0; the [modules] values from product.toml are its compile
# definitions, so the reservation and the ARMv8-M RBAR/RLAR table cannot
# drift from the manifest.

# One object library per selected component, in the recipe's declared order.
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
    elseif(component MATCHES "^ai\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    elseif(component MATCHES "^ipc\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    elseif(component MATCHES "^driver\\.")
        set(library "hfp_infra_${flat}")
        set(view infra)
    elseif(component MATCHES "^storage\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    elseif(component MATCHES "^security\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    elseif(component MATCHES "^protocol\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    elseif(component MATCHES "^services\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    elseif(component MATCHES "^profiles\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    elseif(component STREQUAL "mod_abi")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    else()
        message(FATAL_ERROR "no plane library rule for ${component}")
    endif()
    hfp_object_library(${library} VIEW ${view} SOURCES ${sources})
    if(TARGET ${library})
        list(APPEND HFP_COMPONENT_LIBS ${library})
        # Core 1 is the isolated hard-RT image: domains and the IPC mailbox
        # only. It never links the AI runtime or the NPU driver.
        if(component MATCHES "^(domain|ipc)\\.")
            list(APPEND CORE1_COMPONENT_LIBS ${library})
        endif()
    endif()
endforeach()

set(SOC ${ROOT}/infra/soc/nxp/mcxn947)
file(GLOB SOC_SOURCES CONFIGURE_DEPENDS ${SOC}/*.c)
hfp_object_library(hfp_soc VIEW infra SOURCES ${SOC_SOURCES})
target_include_directories(hfp_soc PRIVATE ${SOC})

# One PCB, two independent images. The board owns the shared-SRAM blob.
hfp_object_library(hfp_board
    VIEW domains components infra ${HFP_TARGET_PLANE}
    SOURCES ${BOARD}/board.c)
target_include_directories(hfp_board PRIVATE ${SOC})

set(CORE0_SOURCES
    ${CORE0}/main.c
    ${CORE0}/app_core.c
    ${CORE0}/module_slots.c
    ${CORE0}/wiring_ai.c
    ${CORE0}/model_asset.c
    ${CORE0}/freertos_idle.c
    ${ROOT}/infra/rtos/freertos/entry_freertos.c)
if(DEFINED PRODUCT_MODULES_MAX_MODULES)
    set_source_files_properties(${CORE0}/module_slots.c PROPERTIES
        COMPILE_DEFINITIONS
        "ND_MOD_MAX_MODULES=${PRODUCT_MODULES_MAX_MODULES}\
;ND_MOD_SLOT_FLASH_BASE=${PRODUCT_MODULES_SLOT_FLASH_BASE}\
;ND_MOD_SLOT_FLASH_BYTES=${PRODUCT_MODULES_SLOT_FLASH_BYTES}\
;ND_MOD_SLOT_RAM_BASE=${PRODUCT_MODULES_SLOT_RAM_BASE}\
;ND_MOD_SLOT_RAM_BYTES=${PRODUCT_MODULES_SLOT_RAM_BYTES}\
;ND_MOD_MPU_ALIGN_BYTES=${PRODUCT_MODULES_MPU_ALIGN_BYTES}")
endif()
hfp_object_library(hfp_target_core0
    VIEW domains components infra ${HFP_TARGET_PLANE}
    SOURCES ${CORE0_SOURCES})
target_include_directories(hfp_target_core0 PRIVATE
    ${CORE0}
    ${BOARD}
    ${FREERTOS}/include
    ${FREERTOS_PORT})

set(CORE1_SOURCES
    ${CORE1}/entry_baremetal.c
    ${CORE1}/protection.c)
hfp_object_library(hfp_target_core1
    VIEW domains components infra ${HFP_TARGET_PLANE}
    SOURCES ${CORE1_SOURCES})
target_include_directories(hfp_target_core1 PRIVATE
    ${CORE1}
    ${BOARD})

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

set(CORE0_LINK_LIBS
    hfp_board hfp_target_core0 hfp_soc hfp_freertos ${HFP_COMPONENT_LIBS})
set(CORE1_LINK_LIBS
    hfp_board hfp_target_core1 hfp_soc ${CORE1_COMPONENT_LIBS})

add_executable(core0 ${CORE0}/image_stub.c)
target_link_libraries(core0 PRIVATE ${CORE0_LINK_LIBS})
target_link_options(core0 PRIVATE
    -mcpu=cortex-m33 -mthumb -nostartfiles
    -T ${BOARD}/mcxn947_core0.ld
    -Wl,--gc-sections
    -Wl,--sort-section=alignment
    -Wl,-Map=${CMAKE_BINARY_DIR}/core0.map)
if(DEFINED PRODUCT_MODULES_MAX_MODULES)
    # The linker script reserves the slot spans and keeps the resident image
    # below them; product.toml stays the single source for their addresses.
    target_link_options(core0 PRIVATE
        -Wl,--defsym=ND_MOD_SLOT_FLASH_BASE=${PRODUCT_MODULES_SLOT_FLASH_BASE}
        -Wl,--defsym=ND_MOD_SLOT_RAM_BASE=${PRODUCT_MODULES_SLOT_RAM_BASE})
endif()
set_target_properties(core0 PROPERTIES SUFFIX ".elf")

add_executable(core1 ${CORE0}/image_stub.c)
target_link_libraries(core1 PRIVATE ${CORE1_LINK_LIBS})
target_link_options(core1 PRIVATE
    -mcpu=cortex-m33 -mthumb -nostartfiles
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
