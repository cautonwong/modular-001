cmake_minimum_required(VERSION 3.20)
project(idis_board C)

# targets/metering/idis_single/board -> repository root.
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../..)
set(SOC ${ROOT}/infra/soc/v85xxp/v8500)
if(NOT DEFINED HFP_TARGET_VIEW)
    set(HFP_TARGET_VIEW ${ROOT})
endif()

set(BOARD_SOURCES
    board_eeprom.c board_flash.c board_esam.c iic_driver.c board_rn8209.c relay.c
    board_io.c iic_pins.c spi_pins.c uart_pins.c rn8209_pins.c esam_pins.c
    relay_pins.c spi_driver.c uart_driver.c board_transport.c
    board_transport_soc.c)

add_library(board OBJECT ${BOARD_SOURCES})
target_include_directories(board PRIVATE
    ${HFP_TARGET_VIEW}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${SOC}
    ${SOC}/vendor
    ${SOC}/vendor/Lib_Driver/inc
    ${ROOT}/infra/third_party/arm/cmsis)
target_compile_options(board PRIVATE
    -mcpu=cortex-m0 -mthumb -ffreestanding -Os -g -flto -ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables
    -Werror=incompatible-pointer-types
    -Wno-error=implicit-function-declaration)

add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/board.elf
    COMMAND ${CMAKE_LINKER} -r -o ${CMAKE_BINARY_DIR}/board.elf
            $<TARGET_OBJECTS:board>
    DEPENDS board
    COMMAND_EXPAND_LISTS
    VERBATIM)
add_custom_target(board_elf ALL DEPENDS ${CMAKE_BINARY_DIR}/board.elf)
add_custom_command(TARGET board_elf POST_BUILD
    COMMAND python3 ${ROOT}/tools/generators/size_report.py ${CMAKE_NM}
            ${CMAKE_BINARY_DIR}/board.elf
    VERBATIM)
