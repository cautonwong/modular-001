cmake_minimum_required(VERSION 3.20)
project(blade_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

enable_testing()

set(BLADE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_custom_target(products_check ALL
    COMMAND ${Python3_EXECUTABLE} ${BLADE_ROOT}/tools/product_manifest.py --check-all
    COMMENT "Checking product component closures"
)

add_library(unity STATIC third_party/unity/src/unity.c)
target_include_directories(unity PUBLIC third_party/unity/src)

add_library(test_support STATIC support/fake_allocator.c support/file_store.c)
target_include_directories(test_support PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${BLADE_ROOT}
)

file(GLOB DOMAIN_SOURCES CONFIGURE_DEPENDS
    "${BLADE_ROOT}/domain/common/*.c"
    "${BLADE_ROOT}/domain/metering/*.c"
    "${BLADE_ROOT}/domain/tariff/*.c"
    "${BLADE_ROOT}/domain/load_control/*.c"
    "${BLADE_ROOT}/domain/events/*.c"
    "${BLADE_ROOT}/domain/freeze/*.c"
    "${BLADE_ROOT}/domain/display/*.c"
    "${BLADE_ROOT}/domain/report/*.c"
    "${BLADE_ROOT}/domain/security/*.c"
)
add_library(blade_domain STATIC ${DOMAIN_SOURCES})
target_include_directories(blade_domain PUBLIC ${BLADE_ROOT})

add_library(blade_components STATIC
    ${BLADE_ROOT}/components/core/bus/nd_bus.c
    ${BLADE_ROOT}/components/core/buf/nd_buf.c
    ${BLADE_ROOT}/components/services/channel/nd_channel.c
)
target_include_directories(blade_components PUBLIC ${BLADE_ROOT})

add_library(blade_infra STATIC
    ${BLADE_ROOT}/infra/kernel/bitarithm.c
    ${BLADE_ROOT}/infra/kernel/fifo.c
    ${BLADE_ROOT}/infra/kernel/list.c
    ${BLADE_ROOT}/infra/channel/fifo_channel.c
    ${BLADE_ROOT}/infra/memory/arena.c
    ${BLADE_ROOT}/infra/memory/byte_store.c
    ${BLADE_ROOT}/infra/memory/parameter_store.c
)
target_include_directories(blade_infra PUBLIC ${BLADE_ROOT})
target_link_libraries(blade_infra PUBLIC blade_domain)

add_library(blade_target_stategrid STATIC
    ${BLADE_ROOT}/targets/stategrid_meter/persistence/legacy_energy_codec.c
    ${BLADE_ROOT}/targets/stategrid_meter/persistence/legacy_energy_store.c
    ${BLADE_ROOT}/targets/stategrid_meter/persistence/legacy_tariff_parser.c
    ${BLADE_ROOT}/targets/stategrid_meter/tariff_lookup.c
)
target_link_libraries(blade_target_stategrid PUBLIC blade_domain)

add_library(blade_application STATIC
    ${BLADE_ROOT}/application/metering/application.c
    ${BLADE_ROOT}/application/metering/demand_registry.c
    ${BLADE_ROOT}/application/adapters/dl698/dl698_time.c
    ${BLADE_ROOT}/application/adapters/dl698/parameter_port.c
    ${BLADE_ROOT}/application/adapters/dl698/report_list.c
    ${BLADE_ROOT}/application/adapters/dl698/report_encoder.c
    ${BLADE_ROOT}/application/adapters/dl698/security_encoder.c
    ${BLADE_ROOT}/application/adapters/dl645/fr_645_matcher.c
    ${BLADE_ROOT}/application/adapters/dl645/fr_645_pack.c
    ${BLADE_ROOT}/application/adapters/dl645/fr_645_data.c
    ${BLADE_ROOT}/application/adapters/dl645/fr_645_addr.c
    ${BLADE_ROOT}/application/adapters/dl645/fr_645_password.c
    ${BLADE_ROOT}/application/adapters/dl698/fr_698_matcher.c
    ${BLADE_ROOT}/application/adapters/dl698/fr_698_pack.c
    ${BLADE_ROOT}/application/adapters/dl698/fr_axdr_codec.c
    ${BLADE_ROOT}/application/ports/platform.c
)
target_include_directories(blade_application PUBLIC ${BLADE_ROOT})
target_link_libraries(blade_application PUBLIC blade_domain)

add_library(blade_target_host STATIC
    ${BLADE_ROOT}/targets/host/composition.c
)
target_link_libraries(blade_target_host PUBLIC blade_application blade_infra blade_target_stategrid blade_components)

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/unit/*.c")
foreach(src ${TEST_SOURCES})
    get_filename_component(name ${src} NAME_WE)
    add_executable(${name} ${src})
    target_link_libraries(${name} PRIVATE unity test_support blade_target_host)
    add_test(NAME ${name} COMMAND ${name})
endforeach()

target_include_directories(test_file_persistence PRIVATE
    ${BLADE_ROOT}/nidavellir/include
    ${BLADE_ROOT}/targets/stategrid_meter
)

target_sources(test_fr_698_frame PRIVATE
    ${BLADE_ROOT}/application/adapters/dl698/fr_698_frame.c
)
target_sources(test_fr_698_segment PRIVATE
    ${BLADE_ROOT}/application/adapters/dl698/fr_698_segment.c
)
target_sources(test_fr_698_connect_len PRIVATE
    ${BLADE_ROOT}/application/adapters/dl698/fr_698_connect.c
)
target_sources(test_fr_698_get_len PRIVATE
    ${BLADE_ROOT}/application/adapters/dl698/fr_698_get.c
)
target_sources(test_fr_698_set_len PRIVATE
    ${BLADE_ROOT}/application/adapters/dl698/fr_698_set.c
)
target_sources(test_fr_698_client PRIVATE
    ${BLADE_ROOT}/application/adapters/dl698/fr_698_client.c
)
