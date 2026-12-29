cmake_minimum_required(VERSION 3.20)
project(drive_bldc_pump C)

# targets/drive/bldc_pump/build -> repository root.
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../..)
set(TARGET_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(BOARD ${TARGET_DIR}/board)
set(APP ${TARGET_DIR}/app)

add_compile_options(-fstack-usage -fcallgraph-info=su)
add_compile_options(
    -mcpu=cortex-m33 -mthumb -ffreestanding -Os -g
    -ffunction-sections -fdata-sections -fno-unwind-tables
    -fno-asynchronous-unwind-tables
    -Werror=incompatible-pointer-types)

set(HFP_TARGET_PLANE targets/drive/bldc_pump)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/product_manifest.py
            --cmake bldc_pump
            --output ${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake
    RESULT_VARIABLE PRODUCT_RESULT)
if(NOT PRODUCT_RESULT EQUAL 0)
    message(FATAL_ERROR "failed to resolve the product recipe")
endif()
include(${CMAKE_CURRENT_BINARY_DIR}/product_sources.cmake)

set(HFP_ROOT ${ROOT})
include(${ROOT}/cmake/hfp_visibility.cmake)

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
        set(library "hfp_infra_${flat}")
        set(view infra)
    elseif(component MATCHES "^profiles\\.")
        set(library "hfp_comp_${flat}")
        set(view domains components)
    else()
        message(FATAL_ERROR "no plane library rule for ${component}")
    endif()
    hfp_object_library(${library} VIEW ${view} SOURCES ${sources})
    if(TARGET ${library})
        list(APPEND HFP_COMPONENT_LIBS ${library})
    endif()
endforeach()

set(SOC ${ROOT}/infra/soc/nxp/mcxn947)
file(GLOB SOC_SOURCES CONFIGURE_DEPENDS ${SOC}/*.c)
hfp_object_library(hfp_soc VIEW infra SOURCES ${SOC_SOURCES})
target_include_directories(hfp_soc PRIVATE ${SOC})

hfp_object_library(hfp_board
    VIEW domains components infra ${HFP_TARGET_PLANE}
    SOURCES ${BOARD}/bldc_board.c)
target_include_directories(hfp_board PRIVATE ${BOARD} ${APP} ${SOC})

hfp_object_library(hfp_target_app
    VIEW domains components infra ${HFP_TARGET_PLANE}
    SOURCES ${APP}/app_core.c)
target_include_directories(hfp_target_app PRIVATE ${APP} ${BOARD} ${SOC})

add_executable(bldc_pump ${APP}/entry_baremetal.c)
target_include_directories(bldc_pump PRIVATE ${ROOT} ${APP} ${BOARD} ${SOC})
target_link_libraries(bldc_pump PRIVATE
    hfp_board hfp_target_app hfp_soc ${HFP_COMPONENT_LIBS})
target_link_options(bldc_pump PRIVATE
    -mcpu=cortex-m33 -mthumb -nostartfiles
    -T ${SOC}/mcxn947.ld
    -Wl,--gc-sections
    -Wl,--sort-section=alignment
    -Wl,-Map=${CMAKE_BINARY_DIR}/bldc_pump.map)
set_target_properties(bldc_pump PROPERTIES SUFFIX ".elf")
add_custom_command(TARGET bldc_pump POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:bldc_pump>
            ${CMAKE_BINARY_DIR}/bldc_pump.bin
    COMMAND python3 ${ROOT}/tools/generators/size_report.py ${CMAKE_NM}
            $<TARGET_FILE:bldc_pump> ${CMAKE_BINARY_DIR}/bldc_pump.bin
    VERBATIM)
