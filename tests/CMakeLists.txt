cmake_minimum_required(VERSION 3.20)
project(blade_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

enable_testing()

set(BLADE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(unity STATIC third_party/unity/src/unity.c)
target_include_directories(unity PUBLIC third_party/unity/src)

add_library(test_support STATIC support/fake_allocator.c)
target_include_directories(test_support PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${BLADE_ROOT}
)

file(GLOB DOMAIN_SOURCES CONFIGURE_DEPENDS
    "${BLADE_ROOT}/domain/common/*.c"
    "${BLADE_ROOT}/domain/metering/*.c"
    "${BLADE_ROOT}/domain/tariff/*.c"
    "${BLADE_ROOT}/domain/load_control/*.c"
    "${BLADE_ROOT}/domain/mbus/*.c"
    "${BLADE_ROOT}/domain/push/*.c"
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

add_library(blade_idis_skeleton STATIC
    ${BLADE_ROOT}/components/protocol/dlms/src/nd_axdr.c
    ${BLADE_ROOT}/components/protocol/dlms/src/nd_dlms_server.c
    ${BLADE_ROOT}/components/protocol/dlms/src/nd_dlms_apdu.c
    ${BLADE_ROOT}/components/protocol/dlms/src/nd_dlms_assoc.c
    ${BLADE_ROOT}/components/protocol/dlms/src/nd_dlms_security.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_cosem_port.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_clock.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_register.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_profile_generic.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_data.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_demand.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_disconnect.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_calendar.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_extended_register.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_script_table.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_register_activation.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_function_control.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_push.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_mbus_client.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_mbus_value.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_mbus_port_setup.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_single_action.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_register_monitor.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_limiter.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_image_transfer.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_setup.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/classes/nd_ic_association.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_mbus.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_average.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_pq.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_profile.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_capture.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_energy_store.c
    ${BLADE_ROOT}/targets/idis_ip_meter/mapper_idis/nd_idis_energy.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_profiles.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_profile_table.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_scheduler.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_event.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_profile_store.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_alarm_state.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_event_map.c
    ${BLADE_ROOT}/targets/idis_ip_meter/cosem/nd_idis_event_desc.c
)
target_include_directories(blade_idis_skeleton PUBLIC ${BLADE_ROOT})

add_library(blade_infra STATIC
    ${BLADE_ROOT}/infra/kernel/bitarithm.c
    ${BLADE_ROOT}/infra/kernel/fifo.c
    ${BLADE_ROOT}/infra/kernel/list.c
    ${BLADE_ROOT}/infra/channel/fifo_channel.c
    ${BLADE_ROOT}/infra/memory/arena.c
    ${BLADE_ROOT}/infra/memory/byte_store.c
    ${BLADE_ROOT}/infra/memory/sector_store.c
    ${BLADE_ROOT}/infra/memory/file_store.c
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
    ${BLADE_ROOT}/application/ports/platform.c
)
target_include_directories(blade_application PUBLIC ${BLADE_ROOT})
target_link_libraries(blade_application PUBLIC blade_domain)

add_library(blade_target_host STATIC
    ${BLADE_ROOT}/targets/host/composition.c
)
target_link_libraries(blade_target_host PUBLIC blade_application blade_infra blade_target_stategrid blade_components)

add_executable(host_runner ${BLADE_ROOT}/targets/host/host_main.c)
target_link_libraries(host_runner PRIVATE blade_target_host)

add_executable(idis_host_runner ${BLADE_ROOT}/targets/host/idis_host_main.c)
target_link_libraries(idis_host_runner PRIVATE blade_idis_skeleton blade_infra)

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/unit/*.c")
foreach(src ${TEST_SOURCES})
    get_filename_component(name ${src} NAME_WE)
    add_executable(${name} ${src})
    target_link_libraries(${name} PRIVATE unity test_support blade_target_host)
    if(name STREQUAL "test_idis_port_skeleton" OR name STREQUAL "test_profile_store" OR name STREQUAL "test_dlms_assoc" OR name STREQUAL "test_alarm_state" OR name STREQUAL "test_dlms_apdu" OR name STREQUAL "test_idis_register" OR name STREQUAL "test_idis_profile_path" OR name STREQUAL "test_idis_event_path" OR name STREQUAL "test_idis_demand" OR name STREQUAL "test_idis_disconnect" OR name STREQUAL "test_idis_calendar" OR name STREQUAL "test_idis_extended" OR name STREQUAL "test_idis_clock" OR name STREQUAL "test_event_desc" OR name STREQUAL "test_idis_pq" OR name STREQUAL "test_idis_energy_store" OR name STREQUAL "test_idis_special_days" OR name STREQUAL "test_idis_profile_table" OR name STREQUAL "test_idis_script_table" OR name STREQUAL "test_idis_scheduler" OR name STREQUAL "test_idis_pq_params" OR name STREQUAL "test_idis_mbus" OR name STREQUAL "test_idis_push" OR name STREQUAL "test_idis_single_action" OR name STREQUAL "test_idis_monitor" OR name STREQUAL "test_idis_limiter" OR name STREQUAL "test_idis_image" OR name STREQUAL "test_idis_setup" OR name STREQUAL "test_idis_association" OR name STREQUAL "test_axdr" OR name STREQUAL "test_idis_access" OR name STREQUAL "test_profile_wear" OR name STREQUAL "test_idis_function")
        target_link_libraries(${name} PRIVATE blade_idis_skeleton)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endforeach()

add_test(NAME acceptance_power_loss
         COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/acceptance/power_loss.sh
                 $<TARGET_FILE:idis_host_runner>)

add_test(NAME acceptance_billing_default
         COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/acceptance/billing_default.sh
                 $<TARGET_FILE:idis_host_runner>)
