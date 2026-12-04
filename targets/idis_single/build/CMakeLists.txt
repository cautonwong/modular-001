cmake_minimum_required(VERSION 3.20)
project(idis_single C)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
set(BOARD ${ROOT}/targets/idis_single/board)
set(SOC ${ROOT}/infra/soc/v85xxp/v8500)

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

set(IDIS_PHASES 1 CACHE STRING "Meter phase count for this product")
# Analysis outputs only: check_elf_budgets.py reads the .su frames and .ci
# call graph. These flags must not change codegen or emitted sections.
add_compile_options(-fstack-usage -fcallgraph-info=su)
set(APP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../app)

add_subdirectory(${BOARD} ${CMAKE_BINARY_DIR}/board)
target_compile_definitions(board PRIVATE
    ND_BOARD_UART_MODE=${ND_BOARD_UART_MODE}
    ND_BOARD_SPI_MODE=${ND_BOARD_SPI_MODE}
    ND_BOARD_IIC_MODE=${ND_BOARD_IIC_MODE})
if(APP_RUNTIME STREQUAL "freertos")
    target_compile_definitions(board PRIVATE ND_BOARD_USE_FREERTOS=1)
    target_include_directories(board PRIVATE
        ${FREERTOS}/include
        ${FREERTOS}/portable/GCC/ARM_CM0
        ${APP_DIR})
endif()

file(GLOB SOC_SOURCES CONFIGURE_DEPENDS
    ${SOC}/v8500_for_single.c
    ${SOC}/lib_CodeRAM.c
    ${SOC}/lib_LoadNVR.c
    ${SOC}/lib_cortex.c
    ${SOC}/nd_v8500_irq.c
    ${SOC}/vendor/Lib_Driver/src/*.c)

set(PRODUCT meter_electricity_single_phase_idis)
find_package(Python3 COMPONENTS Interpreter REQUIRED)
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/product_manifest.py
            --cmake ${PRODUCT}
            --output ${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake
    RESULT_VARIABLE PRODUCT_RESULT)
if(NOT PRODUCT_RESULT EQUAL 0)
    message(FATAL_ERROR "failed to resolve product ${PRODUCT}")
endif()
include(${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake)
list(TRANSFORM PRODUCT_SOURCES PREPEND "${ROOT}/")
# The SoC and its vendor library are imported as-is by the source list above;
# they are not compiled twice through the component closure.
list(FILTER PRODUCT_SOURCES EXCLUDE REGEX "/infra/soc/|/infra/third_party/")
set(LAYER_SOURCES ${PRODUCT_SOURCES})
# The engines that live under infra/memory and the SoC clock/timebase are not
# product components; the composition root links them explicitly.
set(INFRA_SOURCES
    ${ROOT}/infra/memory/byte_store.c
    ${ROOT}/infra/memory/sector_store.c
    ${ROOT}/infra/soc/v85xxp/v8500/time_link.c
    ${ROOT}/infra/soc/v85xxp/v8500/clock_timebase.c)

set(APP_SOURCES
    ${APP_DIR}/startup.c
    ${APP_DIR}/board_ports.c
    ${APP_DIR}/app_core.c
    ${APP_DIR}/wiring_idis.c)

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

set(IMAGE_NAME "idis_${APP_RUNTIME}_${ND_BOARD_TRANSPORT}")
add_executable(${IMAGE_NAME}
    ${APP_SOURCES}
    ${SOC_SOURCES}
    ${LAYER_SOURCES}
    ${INFRA_SOURCES}
    ${FREERTOS_SOURCES})

set(INCLUDES
    ${ROOT}
    ${APP_DIR}
    ${BOARD}
    ${ROOT}/components/protocol/dlms/include
    ${SOC}
    ${SOC}/vendor
    ${SOC}/vendor/Lib_Driver/inc
    ${ROOT}/infra/third_party/arm/cmsis)
if(APP_RUNTIME STREQUAL "freertos")
    list(APPEND INCLUDES
        ${FREERTOS}/include
        ${FREERTOS}/portable/GCC/ARM_CM0)
endif()
target_include_directories(${IMAGE_NAME} PRIVATE ${INCLUDES})

set(ND_ADC_TEMPERATURE_SUPPORT 0 CACHE STRING
    "0 compiles out the temperature ADC channel; IDIS has no caller")
target_compile_definitions(${IMAGE_NAME} PRIVATE
    IDIS_PHASES=${IDIS_PHASES}
    ND_ADC_TEMPERATURE_SUPPORT=${ND_ADC_TEMPERATURE_SUPPORT}
    ND_BOARD_UART_MODE=${ND_BOARD_UART_MODE}
    ND_BOARD_SPI_MODE=${ND_BOARD_SPI_MODE}
    ND_BOARD_IIC_MODE=${ND_BOARD_IIC_MODE})
if(APP_RUNTIME STREQUAL "freertos")
    target_compile_definitions(${IMAGE_NAME} PRIVATE ND_BOARD_USE_FREERTOS=1)
endif()

target_compile_options(${IMAGE_NAME} PRIVATE
    -mcpu=cortex-m0 -mthumb -ffreestanding -Os -g -flto
    -ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables
    -Werror=incompatible-pointer-types)
# The SoC and its vendor driver library are imported as-is. GCC 14 still
# makes an implicit declaration a hard error under -w, so downgrade it for
# the vendor sources only.
set_source_files_properties(${SOC_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-w;-Wno-error=implicit-function-declaration")

target_link_libraries(${IMAGE_NAME} PRIVATE board)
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
    COMMAND python3 ${ROOT}/tools/size_report.py ${CMAKE_NM}
            $<TARGET_FILE:${IMAGE_NAME}> ${CMAKE_BINARY_DIR}/${IMAGE_NAME}.bin
    VERBATIM)
