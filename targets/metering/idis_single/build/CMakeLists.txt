cmake_minimum_required(VERSION 3.20)
project(idis_single C)

# targets/metering/idis_single/build -> repository root.
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../..)
set(BOARD ${ROOT}/targets/metering/idis_single/board)
set(APP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../app)

# One target directory, four images: bare metal or FreeRTOS, poll or IRQ/DMA
# board transport. The switches select the entry file and the board compile
# definitions; no source is copied per runtime.
set(APP_RUNTIME "baremetal" CACHE STRING "baremetal or freertos")
set(ND_BOARD_TRANSPORT "poll" CACHE STRING "poll or irq")
set_property(CACHE APP_RUNTIME PROPERTY STRINGS baremetal freertos)
set_property(CACHE ND_BOARD_TRANSPORT PROPERTY STRINGS poll irq)
if(NOT APP_RUNTIME STREQUAL "baremetal" AND NOT APP_RUNTIME STREQUAL "freertos")
    message(FATAL_ERROR "APP_RUNTIME must be baremetal or freertos")
endif()
if(NOT ND_BOARD_TRANSPORT STREQUAL "poll" AND NOT ND_BOARD_TRANSPORT STREQUAL "irq")
    message(FATAL_ERROR "ND_BOARD_TRANSPORT must be poll or irq")
endif()
if(ND_BOARD_TRANSPORT STREQUAL "irq")
    set(ND_BOARD_UART_MODE 1 CACHE STRING "0 poll, 1 irq")
    set(ND_BOARD_SPI_MODE 2 CACHE STRING "0 poll, 2 dma")
else()
    set(ND_BOARD_UART_MODE 0 CACHE STRING "0 poll, 1 irq")
    set(ND_BOARD_SPI_MODE 0 CACHE STRING "0 poll, 2 dma")
endif()
set(ND_BOARD_IIC_MODE 0 CACHE STRING "0 poll")

set(FREERTOS_KERNEL_DIR
    "${ROOT}/infra/third_party/freertos/FreeRTOS-KernelV11.3.3"
    CACHE PATH "FreeRTOS 11.3.3 kernel checkout")
set(FREERTOS ${FREERTOS_KERNEL_DIR})
if(APP_RUNTIME STREQUAL "freertos" AND NOT EXISTS "${FREERTOS}/tasks.c")
    message(FATAL_ERROR
        "FreeRTOS kernel not found at ${FREERTOS}. Set FREERTOS_KERNEL_DIR to a FreeRTOS 11.3.3 checkout.")
endif()

# Analysis outputs only: check_elf_budgets.py reads the .su frames and .ci
# call graph. These flags must not change codegen or emitted sections.
add_compile_options(-fstack-usage -fcallgraph-info=su)
add_compile_options(
    -mcpu=cortex-m0 -mthumb -ffreestanding -Os -g -flto
    -ffunction-sections -fdata-sections -fno-unwind-tables
    -fno-asynchronous-unwind-tables
    -Werror=incompatible-pointer-types)

set(IDIS_PHASES 1 CACHE STRING "Meter phase count for this product")
add_compile_definitions(
    IDIS_PHASES=${IDIS_PHASES}
    ND_ADC_TEMPERATURE_SUPPORT=0
    ND_BOARD_UART_MODE=${ND_BOARD_UART_MODE}
    ND_BOARD_SPI_MODE=${ND_BOARD_SPI_MODE}
    ND_BOARD_IIC_MODE=${ND_BOARD_IIC_MODE})
if(APP_RUNTIME STREQUAL "freertos")
    add_compile_definitions(ND_BOARD_USE_FREERTOS=1)
endif()

# The target's own plane root is the only targets/ entry its view exposes.
set(HFP_TARGET_PLANE targets/metering/idis_single)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/product_manifest.py
            --cmake meter_electricity_single_phase_idis
            --output ${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake
    RESULT_VARIABLE PRODUCT_RESULT)
if(NOT PRODUCT_RESULT EQUAL 0)
    message(FATAL_ERROR "failed to resolve the product recipe")
endif()
include(${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake)

set(HFP_ROOT ${ROOT})
include(${ROOT}/cmake/hfp_visibility.cmake)

# One object library per selected component, in the recipe's declared order.
# The names keep the plane families: hfp_domains_*, hfp_comp_*, hfp_infra_*.
# PRIVATE include views make a forbidden plane include a compiler error.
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
    if(component MATCHES "^domain\\.")
        set(library "hfp_domains_${flat}")
        set(view domains)
    elseif(component MATCHES "^core\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    elseif(component MATCHES "^driver\\.")
        set(library "hfp_infra_drivers_${flat}")
        set(view infra)
    elseif(component MATCHES "^storage\\.")
        set(library "hfp_comp_storage_${flat}")
        set(view domains components)
    elseif(component MATCHES "^security\\.")
        set(library "hfp_comp_security_${flat}")
        set(view domains components)
    elseif(component MATCHES "^protocol\\.")
        set(library "hfp_comp_protocol_${flat}")
        set(view domains components)
    elseif(component MATCHES "^services\\.")
        set(library "hfp_comp_services_${flat}")
        set(view domains components)
    elseif(component MATCHES "^profiles\\.")
        set(library "hfp_comp_profiles_${flat}")
        set(view domains components)
    else()
        message(FATAL_ERROR "no plane library rule for ${component}")
    endif()
    hfp_object_library(${library} VIEW ${view} SOURCES ${sources})
    if(TARGET ${library})
        if(component STREQUAL "profiles.idis_pack3")
            target_include_directories(${library} PRIVATE
                ${ROOT}/components/profiles/idis_pack3/cosem/generated)
        endif()
        list(APPEND HFP_COMPONENT_LIBS ${library})
    endif()
endforeach()

set(SOC ${ROOT}/${PRODUCT_SOC})
file(GLOB SOC_SOURCES CONFIGURE_DEPENDS
    ${SOC}/*.c
    ${SOC}/vendor/Lib_Driver/src/*.c)
hfp_object_library(hfp_soc
    VIEW infra
    SOURCES ${SOC_SOURCES})
target_include_directories(hfp_soc PRIVATE
    ${SOC}
    ${SOC}/vendor
    ${SOC}/vendor/Lib_Driver/inc
    ${ROOT}/infra/third_party/arm/cmsis)
# The SoC and its vendor driver library are imported as-is. GCC 14 still
# makes an implicit declaration a hard error under -w, so downgrade it for
# the vendor sources only.
set_source_files_properties(${SOC_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-w;-Wno-error=implicit-function-declaration")

set(APP_SOURCES
    ${APP_DIR}/startup.c
    ${APP_DIR}/board_ports.c
    ${APP_DIR}/app_core.c
    ${APP_DIR}/time_link_instance.c
    ${APP_DIR}/wiring_comm.c
    ${APP_DIR}/wiring_metering.c
    ${APP_DIR}/wiring_power.c
    ${APP_DIR}/wiring_storage.c
    ${APP_DIR}/wiring_state.c)
set_source_files_properties(
    ${APP_DIR}/time_link_instance.c
    ${APP_DIR}/wiring_state.c
    PROPERTIES COMPILE_OPTIONS "-fno-lto")

set(FREERTOS_SOURCES)
if(APP_RUNTIME STREQUAL "freertos")
    list(APPEND APP_SOURCES ${APP_DIR}/entry_freertos.c)
    list(APPEND FREERTOS_SOURCES
        ${FREERTOS}/tasks.c
        ${FREERTOS}/queue.c
        ${FREERTOS}/list.c
        ${FREERTOS}/portable/GCC/ARM_CM0/port.c
        ${FREERTOS}/portable/GCC/ARM_CM0/portasm.c
        ${FREERTOS}/portable/GCC/ARM_CM0/mpu_wrappers_v2_asm.c)
    # The CM0 port uses ldr rX,=symbol inside naked functions. LTO can move the
    # literal pool past Thumb-1's 1 KiB range, so keep the kernel out of LTO.
    set_source_files_properties(${FREERTOS_SOURCES} PROPERTIES
        COMPILE_OPTIONS "-fno-lto")
else()
    list(APPEND APP_SOURCES ${APP_DIR}/entry_baremetal.c)
endif()

hfp_object_library(hfp_target
    VIEW domains components infra ${HFP_TARGET_PLANE}
    SOURCES ${APP_SOURCES})
# Quoted local headers resolve from the source directory; the view covers the
# repository-plane includes. Bare SoC register headers need the vendor paths.
target_include_directories(hfp_target PRIVATE
    ${HFP_VIEW_hfp_target}
    ${APP_DIR}
    ${BOARD}
    ${SOC}
    ${SOC}/vendor
    ${SOC}/vendor/Lib_Driver/inc
    ${ROOT}/infra/third_party/arm/cmsis)
if(APP_RUNTIME STREQUAL "freertos")
    target_include_directories(hfp_target PRIVATE
        ${FREERTOS}/include
        ${FREERTOS}/portable/GCC/ARM_CM0)
endif()

# The board is part of the same target view: it sees the planes and its own
# product directory, never another product.
set(HFP_TARGET_VIEW ${HFP_VIEW_hfp_target})
add_subdirectory(${BOARD} ${CMAKE_BINARY_DIR}/board)
if(APP_RUNTIME STREQUAL "freertos")
    target_include_directories(board PRIVATE
        ${FREERTOS}/include
        ${FREERTOS}/portable/GCC/ARM_CM0
        ${APP_DIR})
endif()

set(HFP_LINK_LIBS board hfp_target hfp_soc ${HFP_COMPONENT_LIBS})
if(APP_RUNTIME STREQUAL "freertos")
    hfp_object_library(hfp_freertos
        VIEW infra
        SOURCES ${FREERTOS_SOURCES})
    target_include_directories(hfp_freertos PRIVATE
        ${FREERTOS}/include
        ${FREERTOS}/portable/GCC/ARM_CM0
        ${APP_DIR})
    list(APPEND HFP_LINK_LIBS hfp_freertos)
endif()

set(IMAGE_NAME "idis_${APP_RUNTIME}_${ND_BOARD_TRANSPORT}")
add_executable(${IMAGE_NAME} ${APP_DIR}/image_stub.c)
target_link_libraries(${IMAGE_NAME} PRIVATE ${HFP_LINK_LIBS})
target_link_options(${IMAGE_NAME} PRIVATE
    -mcpu=cortex-m0 -mthumb -nostartfiles -flto
    -fstack-usage -fcallgraph-info=su
    -T ${CMAKE_CURRENT_SOURCE_DIR}/idis.ld
    -Wl,--gc-sections
    -Wl,--sort-section=alignment
    -Wl,-Map=${CMAKE_BINARY_DIR}/${IMAGE_NAME}.map)
set_target_properties(${IMAGE_NAME} PROPERTIES SUFFIX ".elf")

add_custom_command(TARGET ${IMAGE_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${IMAGE_NAME}>
            ${CMAKE_BINARY_DIR}/${IMAGE_NAME}.bin
    COMMAND python3 ${ROOT}/tools/generators/size_report.py ${CMAKE_NM}
            $<TARGET_FILE:${IMAGE_NAME}> ${CMAKE_BINARY_DIR}/${IMAGE_NAME}.bin
    VERBATIM)
