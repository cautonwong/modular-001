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

add_library(test_support STATIC support/file_store.c support/fake_ports.c
    support/pulse_harness.c)
add_library(test_fakes STATIC support/fake_meter_base.c)
target_include_directories(test_fakes PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${BLADE_ROOT})
target_include_directories(test_support PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${BLADE_ROOT}
    ${BLADE_ROOT}/targets/metering/stategrid_single/app
    ${BLADE_ROOT}/components/profiles/stategrid_single/include
)

file(GLOB DOMAIN_SOURCES CONFIGURE_DEPENDS
    "${BLADE_ROOT}/domains/common/*.c"
    "${BLADE_ROOT}/domains/metering/*.c"
    "${BLADE_ROOT}/domains/power_control/tariff/*.c"
    "${BLADE_ROOT}/domains/power_control/load_control/*.c"
    "${BLADE_ROOT}/domains/telemetry/events/*.c"
    "${BLADE_ROOT}/domains/telemetry/ai/*.c"
    "${BLADE_ROOT}/domains/telemetry/freeze/*.c"
    "${BLADE_ROOT}/domains/common/security/*.c"
)
add_library(blade_domain STATIC ${DOMAIN_SOURCES})
target_include_directories(blade_domain PUBLIC ${BLADE_ROOT})

add_library(blade_components STATIC
    ${BLADE_ROOT}/components/core/bus/nd_bus.c
    ${BLADE_ROOT}/components/core/buf/nd_buf.c
    ${BLADE_ROOT}/components/services/maintenance/nd_maintenance.c
    ${BLADE_ROOT}/domains/common/security/esam_result.c
    ${BLADE_ROOT}/components/services/time_format/time_format.c
    ${BLADE_ROOT}/components/services/push/push.c
    ${BLADE_ROOT}/components/services/mbus/mbus_client.c
)
target_include_directories(blade_components PUBLIC ${BLADE_ROOT})
target_link_libraries(blade_components PUBLIC blade_domain)

add_library(blade_ipc STATIC
    ${BLADE_ROOT}/components/ipc/amp/dualcore.c
)
target_include_directories(blade_ipc PUBLIC ${BLADE_ROOT})

add_library(blade_ota STATIC
    ${BLADE_ROOT}/components/services/ota_verify/ota_verify.c
)
target_include_directories(blade_ota PUBLIC ${BLADE_ROOT})

add_library(blade_ed25519 STATIC
    ${BLADE_ROOT}/components/security/ed25519/src/ed25519_impl.c
)
target_include_directories(blade_ed25519 PUBLIC ${BLADE_ROOT})

add_library(blade_modbus STATIC
    ${BLADE_ROOT}/components/protocol/modbus/src/modbus.c
)
target_include_directories(blade_modbus PUBLIC ${BLADE_ROOT})

add_library(blade_mod_abi STATIC
    ${BLADE_ROOT}/components/mod_abi/nd_mod_header.c
    ${BLADE_ROOT}/components/mod_abi/nd_mod_slot.c
)
target_include_directories(blade_mod_abi PUBLIC ${BLADE_ROOT})
target_link_libraries(blade_mod_abi PUBLIC blade_ota)

add_library(blade_ai STATIC
    ${BLADE_ROOT}/components/ai/runner/ai.c
    ${BLADE_ROOT}/components/ai/runner/model.c
)
target_include_directories(blade_ai PUBLIC ${BLADE_ROOT})
target_link_libraries(blade_ai PUBLIC blade_domain blade_ota)

add_library(blade_npu STATIC
    ${BLADE_ROOT}/infra/drivers/npu/virtual_npu/virtual.c
)
target_include_directories(blade_npu PUBLIC ${BLADE_ROOT})

add_library(blade_board_transport STATIC
    ${BLADE_ROOT}/targets/metering/stategrid_single/board/sg_board_transport.c
)
target_include_directories(blade_board_transport PUBLIC
    ${BLADE_ROOT}
    ${BLADE_ROOT}/targets/metering/stategrid_single/board)

add_library(blade_idis_skeleton STATIC
    ${BLADE_ROOT}/components/protocol/dlms/src/nd_axdr.c
    ${BLADE_ROOT}/components/protocol/dlms/src/nd_dlms_server.c
    ${BLADE_ROOT}/components/protocol/dlms/src/nd_dlms_apdu.c
    ${BLADE_ROOT}/components/protocol/dlms/src/nd_dlms_assoc.c
    ${BLADE_ROOT}/components/protocol/dlms/src/nd_dlms_security.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_cosem_port.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_dlms.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_clock.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_register.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_profile_generic.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_data.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_demand.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_disconnect.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_calendar.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_extended_register.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_script_table.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_register_activation.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_function_control.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_push.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_mbus_client.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_mbus_value.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_mbus_port_setup.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_single_action.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_register_monitor.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_limiter.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_image_transfer.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_setup.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_association.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_registry.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_calibration.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_mbus.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_average.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_pq.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_profile.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_capture.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_energy_store.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/mapper_idis/nd_idis_energy.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/mapper_idis/nd_idis_ids.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_profiles.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_profile_table.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_scheduler.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_event.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_profile_store.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_alarm_state.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_event_map.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_event_desc.c
    ${BLADE_ROOT}/components/services/block_transfer/block_transfer.c
)
target_include_directories(blade_idis_skeleton PUBLIC ${BLADE_ROOT} ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/generated)

add_library(blade_infra STATIC
    ${BLADE_ROOT}/components/core/utils/bitarithm.c
    ${BLADE_ROOT}/components/core/fifo/fifo.c
    ${BLADE_ROOT}/components/core/utils/list.c
    ${BLADE_ROOT}/infra/drivers/storage/eeprom/eeprom.c
    ${BLADE_ROOT}/infra/drivers/storage/mx25l3206e/mx25l3206e.c
    ${BLADE_ROOT}/infra/drivers/storage/block/block_ops.c
    ${BLADE_ROOT}/infra/drivers/metering/rn8209/rn8209.c
    ${BLADE_ROOT}/infra/drivers/security/esam/esam.c
    ${BLADE_ROOT}/components/storage/memory/blobstore.c
    ${BLADE_ROOT}/components/storage/memory/byte_store.c
    ${BLADE_ROOT}/components/storage/memory/sector_store.c
    ${BLADE_ROOT}/components/storage/memory/file_store.c
    ${BLADE_ROOT}/components/storage/memory/parameter_store.c
    ${BLADE_ROOT}/components/storage/engine/pulse_store.c
    ${BLADE_ROOT}/components/storage/engine/pulse_snapshot.c
    ${BLADE_ROOT}/components/storage/engine/block_memory.c
    ${BLADE_ROOT}/components/storage/engine/freeze_layout.c
    ${BLADE_ROOT}/components/storage/queue/nd_store_queue.c
)
target_include_directories(blade_infra PUBLIC ${BLADE_ROOT})
target_link_libraries(blade_infra PUBLIC blade_domain)

add_library(blade_target_stategrid STATIC
    ${BLADE_ROOT}/components/profiles/stategrid_single/persistence/legacy_energy_codec.c
    ${BLADE_ROOT}/components/profiles/stategrid_single/persistence/legacy_energy_store.c
    ${BLADE_ROOT}/components/profiles/stategrid_single/persistence/legacy_tariff_parser.c
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/tariff_lookup.c
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/display/backlight_control.c
)
target_link_libraries(blade_target_stategrid PUBLIC blade_domain blade_infra)

add_library(blade_services STATIC
    ${BLADE_ROOT}/components/services/metering/application.c
    ${BLADE_ROOT}/components/services/metering/demand_registry.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_wire.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_axdr_codec.c
)
target_include_directories(blade_services PUBLIC ${BLADE_ROOT})
target_link_libraries(blade_services PUBLIC blade_domain)

add_library(blade_target_host STATIC
    ${BLADE_ROOT}/tests/host/composition.c
)
target_link_libraries(blade_target_host PUBLIC blade_services blade_infra blade_target_stategrid blade_components)

add_executable(host_runner ${BLADE_ROOT}/tests/host/host_main.c)
target_link_libraries(host_runner PRIVATE blade_target_host)

add_executable(idis_host_runner ${BLADE_ROOT}/tests/host/idis_host_main.c
    ${BLADE_ROOT}/tests/host/host_idis_esam.c)
target_link_libraries(idis_host_runner PRIVATE blade_idis_skeleton blade_components blade_infra)

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/unit/*.c"
    "${BLADE_ROOT}/targets/metering/idis_single/tests/unit/*.c"
    "${BLADE_ROOT}/targets/metering/stategrid_single/tests/unit/*.c")
foreach(src ${TEST_SOURCES})
    get_filename_component(name ${src} NAME_WE)
    add_executable(${name} ${src})
    target_link_libraries(${name} PRIVATE unity test_support blade_target_host)
    # Test files provide linker fakes without publishing an interface header
    # and use C brace elision and partial port fixtures.
    target_compile_options(${name} PRIVATE -Wno-missing-prototypes
                                            -Wno-missing-braces
                                            -Wno-missing-field-initializers)
    if(src MATCHES "/targets/metering/idis_single/tests/unit/"
       OR name STREQUAL "test_dlms_assoc"
       OR name STREQUAL "test_dlms_apdu"
       OR name STREQUAL "test_profile_generic"
       OR name STREQUAL "test_axdr")
        target_link_libraries(${name} PRIVATE blade_idis_skeleton)
    endif()
    if(name STREQUAL "test_board_transport")
        target_link_libraries(${name} PRIVATE blade_board_transport)
    endif()
    if(name STREQUAL "test_ipc_amp")
        target_link_libraries(${name} PRIVATE blade_ipc)
    endif()
    if(name STREQUAL "test_mod_abi")
        target_link_libraries(${name} PRIVATE blade_mod_abi)
    endif()
    if(name STREQUAL "test_module_fault")
        # The real arc_diag_node reservation and RBAR/RLAR table, compiled
        # with the same product.toml [modules] values as the target build.
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/targets/edge_ai/arc_diag_node/core0/module_slots.c)
        target_compile_definitions(${name} PRIVATE
            ND_MOD_MAX_MODULES=4
            ND_MOD_SLOT_FLASH_BASE=0x00040000
            ND_MOD_SLOT_FLASH_BYTES=65536
            ND_MOD_SLOT_RAM_BASE=0x20018000
            ND_MOD_SLOT_RAM_BYTES=8192
            ND_MOD_MPU_ALIGN_BYTES=32)
        target_include_directories(${name} PRIVATE
            ${BLADE_ROOT}/targets/edge_ai/arc_diag_node/core0
            ${BLADE_ROOT}/infra/soc/nxp/mcxn947)
        target_link_libraries(${name} PRIVATE blade_mod_abi)
    endif()
    if(name STREQUAL "test_ed25519")
        target_link_libraries(${name} PRIVATE blade_ed25519)
    endif()
    if(name STREQUAL "test_rtos_glue")
        # The four RTOS glue sources compiled against the contract fakes.
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/tests/platform/rtos/threadx/entry_threadx.c
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/rtos/threadx/module_loader.c
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/rtos/zephyr/module_loader.c
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/rtos/rtthread/module_loader.c)
        target_include_directories(${name} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/contract/threadx
            ${CMAKE_CURRENT_SOURCE_DIR}/contract/zephyr
            ${CMAKE_CURRENT_SOURCE_DIR}/contract/rtthread
            ${BLADE_ROOT}/targets/energy_control/bms_pcs_dualcore/core0)
    endif()
    if(name STREQUAL "test_ota_verify")
        target_link_libraries(${name} PRIVATE blade_ed25519)
    endif()
    if(name STREQUAL "test_boot_guard")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/infra/boot/App/Source/boot_guard.c)
        target_include_directories(${name} PRIVATE
            ${BLADE_ROOT}/infra/boot/App/Inc)
        target_compile_definitions(${name} PRIVATE
            BOOT_ALLOW_TEST_PUBLIC_KEY=1)
        target_link_libraries(${name} PRIVATE blade_ota blade_ed25519)
    endif()
    if(name STREQUAL "test_core1_safety")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/targets/energy_control/bms_pcs_dualcore/core1/protection.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_core1_safety_arc")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/targets/edge_ai/arc_diag_node/core1/protection.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_ai_runner" OR name STREQUAL "test_ai_parity")
        target_sources(${name} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/support/ai_model_fixture.c
            ${BLADE_ROOT}/targets/edge_ai/arc_diag_node/core0/model_asset.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
        target_link_libraries(${name} PRIVATE blade_ai blade_npu blade_ed25519)
    endif()
    if(name STREQUAL "test_npu_virtual")
        target_link_libraries(${name} PRIVATE blade_npu)
    endif()
    if(name STREQUAL "test_block_transfer")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/components/services/block_transfer/block_transfer.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_modbus")
        target_link_libraries(${name} PRIVATE blade_modbus)
    endif()
    if(name STREQUAL "test_stategrid_698_regression")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/components/profiles/stategrid_single/protocol698/nd_sg698_set_action.c
            ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_freeze.c
            ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_freeze_key.c
            ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_record.c
            ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_meter_type.c
            ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_other.c
            ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_parameter.c
            ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_event.c
            ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_variable_set.c
            ${BLADE_ROOT}/components/core/utils/utils.c)
        target_include_directories(${name} PRIVATE
            ${BLADE_ROOT}/components/profiles/stategrid_single/object/generated/meta)
        target_compile_options(${name} PRIVATE -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
        target_link_options(${name} PRIVATE -Wl,--gc-sections)
    endif()
    if(name STREQUAL "test_meter_base_port")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_adapters.c)
        target_include_directories(${name} PRIVATE
            ${BLADE_ROOT}/targets/metering/stategrid_single/app)
        target_compile_options(${name} PRIVATE -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
        target_link_options(${name} PRIVATE -Wl,--gc-sections)
    endif()
    if(name STREQUAL "test_nd_bus")
        target_compile_definitions(${name} PRIVATE
            ND_BUS_HEADER="${BLADE_ROOT}/components/core/bus/nd_bus.h")
    endif()
    if(name STREQUAL "test_schema_generated")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/components/profiles/stategrid_single/object/generated/nd_persist_migrate.c)
    endif()
    if(name STREQUAL "test_mbase_search_counts")
        # The 698 resource manager is packed to 4 bytes and hosts 8-byte
        # pointers, so its list nodes are misaligned only on the host. The
        # firmware sim disables alignment checks for the same reason.
        target_compile_options(${name} PRIVATE -fno-sanitize=alignment)
    endif()
    if(name MATCHES "^test_metering_energy_")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/targets/metering/stategrid_single/app/metering_energy_adapter.c)
    endif()
    if(name STREQUAL "test_rt_sched_events")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/components/core/rt_sched/nd_rt_sched.c
            ${BLADE_ROOT}/components/core/rt_events/nd_rt_events.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_idis_app_core"
       OR name STREQUAL "test_idis_wiring_power"
       OR name STREQUAL "test_idis_app_async_sched")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/components/core/rt_sched/nd_rt_sched.c
            ${BLADE_ROOT}/components/core/rt_events/nd_rt_events.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_idis_app_async_sched")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/targets/metering/idis_single/app/app_core.c)
    endif()
    if(name STREQUAL "test_sample_block_dwt")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/components/core/rt_timing/nd_rt_timing.c
            ${BLADE_ROOT}/components/core/sample_block/nd_sample_block.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_jitter_hist")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/components/core/rt_timing/nd_jitter_hist.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_rv32_m2_async")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/components/core/rt_sched/nd_rt_sched.c
            ${BLADE_ROOT}/components/core/rt_events/nd_rt_events.c
            ${BLADE_ROOT}/components/core/rt_timing/nd_rt_timing.c
            ${BLADE_ROOT}/components/core/rt_timing/nd_jitter_hist.c
            ${BLADE_ROOT}/components/ipc/amp/dualcore.c
            ${BLADE_ROOT}/domains/common/power_fsm.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
        add_library(test_rv32_rn8615_app OBJECT
            ${BLADE_ROOT}/targets/energy_control/rn8615_dualcore/core0/app_core.c)
        target_include_directories(test_rv32_rn8615_app PRIVATE
            ${BLADE_ROOT}
            ${BLADE_ROOT}/targets/energy_control/rn8615_dualcore/core0
            ${BLADE_ROOT}/targets/energy_control/rn8615_dualcore/board
            ${BLADE_ROOT}/infra/soc/renergy/rn8615)
        target_compile_definitions(test_rv32_rn8615_app PRIVATE
            app_core_instance=rn8615_app_core_instance
            app_init=rn8615_app_init
            app_tick=rn8615_app_tick
            app_poll_once=rn8615_app_poll_once
            app_core_active_mask=rn8615_app_core_active_mask
            app_core_rings_empty=rn8615_app_core_rings_empty
            app_core_sched_run=rn8615_app_core_sched_run
            app_core_power_state=rn8615_app_core_power_state
            app_core_latest_take=rn8615_app_core_latest_take
            app_core_jitter=rn8615_app_core_jitter
            app_core_timing=rn8615_app_core_timing
            app_core_wdog_ready_and_reset=rn8615_app_core_wdog_ready_and_reset
            app_core_diag_dump=rn8615_app_core_diag_dump)
        add_library(test_rv32_rnc406_app OBJECT
            ${BLADE_ROOT}/targets/edge_ai/rnc406_ref/core0/app_core.c)
        target_include_directories(test_rv32_rnc406_app PRIVATE
            ${BLADE_ROOT}
            ${BLADE_ROOT}/targets/edge_ai/rnc406_ref
            ${BLADE_ROOT}/targets/edge_ai/rnc406_ref/core0
            ${BLADE_ROOT}/infra/soc/renergy/rnc406)
        target_compile_definitions(test_rv32_rnc406_app PRIVATE
            app_core_instance=rnc406_app_core_instance
            app_init=rnc406_app_init
            app_tick=rnc406_app_tick
            app_poll_once=rnc406_app_poll_once
            app_received=rnc406_app_received
            app_ready=rnc406_app_ready
            app_core_active_mask=rnc406_app_core_active_mask
            app_core_rings_empty=rnc406_app_core_rings_empty
            app_core_sched_run=rnc406_app_core_sched_run
            app_core_latest_take=rnc406_app_core_latest_take
            app_core_jitter=rnc406_app_core_jitter
            app_core_timing=rnc406_app_core_timing
            app_core_wdog_ready_and_reset=rnc406_app_core_wdog_ready_and_reset
            app_core_diag_dump=rnc406_app_core_diag_dump
            nd_port_ipc_doorbell_ring=rnc406_port_ipc_doorbell_ring)
        target_sources(${name} PRIVATE
            $<TARGET_OBJECTS:test_rv32_rn8615_app>
            $<TARGET_OBJECTS:test_rv32_rnc406_app>)
    endif()
    if(name STREQUAL "test_pwm_adc_sync")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/infra/drivers/drive/pwm_adc_sync/pwm_adc_sync.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_pca9555")
        target_sources(${name} PRIVATE ${BLADE_ROOT}/infra/drivers/io/pca9555/pca9555.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_can_transceiver")
        target_sources(${name} PRIVATE ${BLADE_ROOT}/infra/drivers/comm/can_transceiver/can_transceiver.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_ssd1306")
        target_sources(${name} PRIVATE ${BLADE_ROOT}/infra/drivers/display/ssd1306/ssd1306.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_ads1115")
        target_sources(${name} PRIVATE ${BLADE_ROOT}/infra/drivers/metering/ads1115/ads1115.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_crash_dump_ota_slots")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/components/core/crash_dump/nd_crash_dump.c
            ${BLADE_ROOT}/components/storage/ota_slots/nd_ota_slots.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_bldc_pump_demo")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/examples/bldc_pump_demo/app/app_core.c
            ${BLADE_ROOT}/domains/drive/bldc_foc.c
            ${BLADE_ROOT}/infra/drivers/drive/pwm_adc_sync/pwm_adc_sync.c
            ${BLADE_ROOT}/components/profiles/drive_pump/nd_drive_modbus_table.c
            ${BLADE_ROOT}/components/core/rt_sched/nd_rt_sched.c
            ${BLADE_ROOT}/components/core/rt_events/nd_rt_events.c
            ${BLADE_ROOT}/components/core/rt_timing/nd_rt_timing.c
            ${BLADE_ROOT}/components/core/sample_block/nd_sample_block.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_target_bldc_pump")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/targets/drive/bldc_pump/app/app_core.c
            ${BLADE_ROOT}/targets/drive/bldc_pump/board/bldc_board.c
            ${BLADE_ROOT}/domains/drive/bldc_foc.c
            ${BLADE_ROOT}/infra/drivers/drive/pwm_adc_sync/pwm_adc_sync.c
            ${BLADE_ROOT}/components/profiles/drive_pump/nd_drive_modbus_table.c
            ${BLADE_ROOT}/components/core/rt_sched/nd_rt_sched.c
            ${BLADE_ROOT}/components/core/rt_events/nd_rt_events.c
            ${BLADE_ROOT}/components/core/rt_timing/nd_rt_timing.c
            ${BLADE_ROOT}/components/core/sample_block/nd_sample_block.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_target_env_monitor")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/targets/sensor/env_monitor/app/app_core.c
            ${BLADE_ROOT}/targets/sensor/env_monitor/board/env_board.c
            ${BLADE_ROOT}/domains/sensor/env_monitor.c
            ${BLADE_ROOT}/components/profiles/env_modbus/nd_env_modbus_table.c
            ${BLADE_ROOT}/infra/drivers/metering/ads1115/ads1115.c
            ${BLADE_ROOT}/infra/drivers/display/ssd1306/ssd1306.c
            ${BLADE_ROOT}/components/core/rt_sched/nd_rt_sched.c
            ${BLADE_ROOT}/components/core/rt_events/nd_rt_events.c
            ${BLADE_ROOT}/components/core/rt_timing/nd_rt_timing.c
            ${BLADE_ROOT}/components/core/rt_timing/nd_jitter_hist.c
            ${BLADE_ROOT}/components/core/sample_block/nd_sample_block.c)
        target_include_directories(${name} PRIVATE ${BLADE_ROOT})
    endif()
    if(name STREQUAL "test_mcxn947_m2_async")
        target_sources(${name} PRIVATE
            ${BLADE_ROOT}/components/core/rt_sched/nd_rt_sched.c
            ${BLADE_ROOT}/components/core/rt_events/nd_rt_events.c
            ${BLADE_ROOT}/components/core/rt_timing/nd_rt_timing.c
            ${BLADE_ROOT}/components/core/rt_timing/nd_jitter_hist.c
            ${BLADE_ROOT}/targets/energy_control/bms_pcs_dualcore/core0/app_core.c
            ${BLADE_ROOT}/targets/edge_ai/arc_diag_node/core0/app_core.c
            ${BLADE_ROOT}/targets/edge_ai/arc_diag_node/core0/module_slots.c
            ${BLADE_ROOT}/targets/edge_ai/arc_diag_node/core0/wiring_ai.c
            ${BLADE_ROOT}/targets/edge_ai/arc_diag_node/core0/model_asset.c)
        set_source_files_properties(
            ${BLADE_ROOT}/targets/energy_control/bms_pcs_dualcore/core0/app_core.c
            PROPERTIES COMPILE_DEFINITIONS
            "app_core_instance=bms_app_core_instance;app_init=bms_app_init;app_tick=bms_app_tick;app_poll_once=bms_app_poll_once;app_core_active_mask=bms_app_core_active_mask;app_core_rings_empty=bms_app_core_rings_empty;app_core_sched_run=bms_app_core_sched_run;app_core_now_us=bms_app_core_now_us;app_core_wdog_ready_and_reset=bms_app_core_wdog_ready_and_reset;app_core_diag_dump=bms_app_core_diag_dump;app_core_sched=bms_app_core_sched;app_core_jitter=bms_app_core_jitter;app_core_cycles=bms_app_core_cycles;app_core_latest=bms_app_core_latest;app_core_power=bms_app_core_power")
        set_source_files_properties(
            ${BLADE_ROOT}/targets/edge_ai/arc_diag_node/core0/app_core.c
            PROPERTIES COMPILE_DEFINITIONS
            "app_core_instance=arc_app_core_instance;app_init=arc_app_init;app_tick=arc_app_tick;app_poll_once=arc_app_poll_once;app_core_active_mask=arc_app_core_active_mask;app_core_rings_empty=arc_app_core_rings_empty;app_core_sched_run=arc_app_core_sched_run;app_core_now_us=arc_app_core_now_us;app_core_wdog_ready_and_reset=arc_app_core_wdog_ready_and_reset;app_core_diag_dump=arc_app_core_diag_dump;app_core_sched=arc_app_core_sched;app_core_jitter=arc_app_core_jitter;app_core_cycles=arc_app_core_cycles;app_core_latest=arc_app_core_latest;app_core_power=arc_app_core_power;app_core_post_event=arc_app_core_post_event;app_core_npu_powered=arc_app_core_npu_powered;app_core_ai_state=arc_app_core_ai_state;app_core_delta=arc_app_core_delta")
        target_compile_definitions(${name} PRIVATE
            ND_MOD_MAX_MODULES=4
            ND_MOD_SLOT_FLASH_BASE=0x00040000
            ND_MOD_SLOT_FLASH_BYTES=65536
            ND_MOD_SLOT_RAM_BASE=0x20018000
            ND_MOD_SLOT_RAM_BYTES=8192
            ND_MOD_MPU_ALIGN_BYTES=32)
        target_include_directories(${name} PRIVATE
            ${BLADE_ROOT}/targets/energy_control/bms_pcs_dualcore/core0
            ${BLADE_ROOT}/targets/edge_ai/arc_diag_node/core0
            ${BLADE_ROOT}/infra/soc/nxp/mcxn947)
        target_link_libraries(${name} PRIVATE
            blade_ipc blade_ai blade_npu blade_modbus blade_components
            blade_mod_abi blade_ed25519 blade_ota blade_domain)
    endif()
    if(name STREQUAL "test_store_queue")
        find_package(Threads REQUIRED)
        target_sources(${name} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/sim/store_timing_model.c)
        target_link_libraries(${name} PRIVATE Threads::Threads)
    endif()
    if(NOT name STREQUAL "test_meter_base_port"
       AND NOT name STREQUAL "test_stategrid_698_regression")
        target_link_libraries(${name} PRIVATE test_fakes)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endforeach()

# Driver behavior-contract tests are explicitly registered so a missing host
# test cannot hide behind the unit/*.c glob.
set(DRIVER_CONTRACT_TESTS
    test_block_ops
    test_eeprom
    test_esam
    test_nor_flash
    test_npu_virtual
    test_rn8209
    test_pwm_adc_sync
    test_pca9555
    test_can_transceiver
    test_ssd1306
    test_ads1115)
foreach(name ${DRIVER_CONTRACT_TESTS})
    if(NOT TARGET ${name})
        message(FATAL_ERROR "driver contract test ${name} is missing from tests/unit")
    endif()
endforeach()

target_include_directories(test_file_persistence PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single
)

target_sources(test_demand_adapter PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/metering/demand_adapter.c
    ${BLADE_ROOT}/components/core/utils/utils.c
)

# rn8209c_get lives in the legacy metering translation unit. The test drives
# that entry directly and supplies the rest of the unit's linker surface.
target_link_libraries(test_time_format PRIVATE blade_components)

target_sources(test_event_catalog PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/protocol698/event_oad_view.c
)
target_sources(test_record_capture PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/protocol698/record_capture_view.c
)
target_sources(test_power_event PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/protocol698/event_oad_view.c
)
target_sources(test_program_list PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/protocol698/event_oad_view.c
)

target_sources(test_security_mode PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_esam_security.c
)
target_compile_options(test_security_mode PRIVATE
    -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
target_link_options(test_security_mode PRIVATE -Wl,--gc-sections)

target_sources(test_ota_verify PRIVATE
    ${BLADE_ROOT}/components/services/ota_verify/ota_verify.c
)

target_sources(test_report_policy PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_report.c
)
target_compile_options(test_report_policy PRIVATE
    -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
target_link_options(test_report_policy PRIVATE -Wl,--gc-sections)
target_sources(test_report_retry PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_report.c
)
target_compile_options(test_report_retry PRIVATE
    -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
target_link_options(test_report_retry PRIVATE -Wl,--gc-sections)

target_sources(test_security_mode_map PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_esam_security.c
)
target_compile_options(test_security_mode_map PRIVATE
    -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
target_link_options(test_security_mode_map PRIVATE -Wl,--gc-sections)

target_sources(test_tariff_check_645 PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/protocol645/ctl_14_check.c
    ${BLADE_ROOT}/components/core/utils/utils.c
)
target_include_directories(test_tariff_check_645 PRIVATE
    ${BLADE_ROOT}/components/protocol/dl645
    ${BLADE_ROOT}/targets/metering/stategrid_single/app
    ${BLADE_ROOT}/targets/metering/stategrid_single
)
target_compile_options(test_tariff_check_645 PRIVATE
    -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>
)
target_link_options(test_tariff_check_645 PRIVATE -Wl,--gc-sections)
set_source_files_properties(
    ${BLADE_ROOT}/targets/metering/stategrid_single/protocol645/ctl_14_check.c
    ${BLADE_ROOT}/components/core/utils/utils.c
    PROPERTIES COMPILE_OPTIONS "-w;-Wno-error=implicit-function-declaration;-ffunction-sections;-fdata-sections"
)

target_sources(test_relay_control_ui PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/relay_control_ui.c
)

target_sources(test_rn8209c_get PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/metering/electrical_measurement.c
)
target_include_directories(test_rn8209c_get PRIVATE
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500
)
target_link_libraries(test_rn8209c_get PRIVATE m)
set_source_files_properties(
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/metering/electrical_measurement.c
    PROPERTIES COMPILE_OPTIONS "-w;-Wno-error=implicit-function-declaration"
)

target_sources(test_nd645_frame PRIVATE
    ${BLADE_ROOT}/components/protocol/dl645/nd645_frame.c
)
target_sources(test_nd645_request PRIVATE
    ${BLADE_ROOT}/components/protocol/dl645/nd645_frame.c
    ${BLADE_ROOT}/components/protocol/dl645/nd645_request.c
)
target_sources(test_nd645_report PRIVATE
    ${BLADE_ROOT}/components/protocol/dl645/nd645_report.c
)
target_sources(test_nd645_engine PRIVATE
    ${BLADE_ROOT}/components/protocol/dl645/nd645_engine.c
    ${BLADE_ROOT}/components/protocol/dl645/nd645_command.c
    ${BLADE_ROOT}/components/protocol/dl645/nd645_frame.c
    ${BLADE_ROOT}/components/protocol/dl645/nd645_report.c
    ${BLADE_ROOT}/components/protocol/dl645/nd645_request.c
)
target_sources(test_dl645_object_port_root PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/protocol/dl645_object_port.c
)
target_sources(test_display_data_port PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_adapters.c
)
target_compile_options(test_display_data_port PRIVATE
    -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
target_link_options(test_display_data_port PRIVATE -Wl,--gc-sections)
target_sources(test_freeze_data_port PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_adapters.c
    ${BLADE_ROOT}/components/core/utils/utils.c
)
target_compile_options(test_freeze_data_port PRIVATE
    -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
target_link_options(test_freeze_data_port PRIVATE -Wl,--gc-sections)
target_sources(test_event_data_port PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_record_engine.c
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_adapters.c
    ${BLADE_ROOT}/components/core/utils/utils.c
)
target_include_directories(test_event_data_port PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/board
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500
)
target_include_directories(test_event_data_port SYSTEM PRIVATE
    ${BLADE_ROOT}/infra/third_party/arm/cmsis
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor/Lib_Driver/inc
)
target_compile_options(test_event_data_port PRIVATE
    -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
target_link_options(test_event_data_port PRIVATE -Wl,--gc-sections -Wl,--allow-multiple-definition)
target_sources(test_time_link PRIVATE
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/time_link.c
)
target_include_directories(test_time_link PRIVATE
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500
)
target_sources(test_nd698_frame PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_frame.c
)
target_sources(test_nd698_segment PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_segment.c
)
target_sources(test_nd698_axdr PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_axdr.c
)
target_sources(test_nd698_session PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_session.c
    ${BLADE_ROOT}/components/core/utils/utils.c
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_esam_security.c
)
target_compile_definitions(test_nd698_session PRIVATE
    SG_ESAM_TEST_EXTERNAL_CHIP=1)
target_compile_options(test_nd698_session PRIVATE
    -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
target_link_options(test_nd698_session PRIVATE -Wl,--gc-sections)
target_sources(test_nd698_security PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_security.c
    ${BLADE_ROOT}/domains/common/security/security_request.c
    ${BLADE_ROOT}/domains/common/security/security_mode.c
)
target_sources(test_nd698_esam PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_esam.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_security.c
)
target_sources(test_dl698_esam_port PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_esam_security.c
)
target_compile_definitions(test_dl698_esam_port PRIVATE
    SG_ESAM_TEST_EXTERNAL_CHIP=1)
target_compile_options(test_dl698_esam_port PRIVATE
    -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
target_link_options(test_dl698_esam_port PRIVATE -Wl,--gc-sections)
target_sources(test_esam_port_bounds PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_esam_security.c
    ${BLADE_ROOT}/components/core/utils/utils.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_esam.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_security.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_axdr_codec.c
)
target_compile_options(test_esam_port_bounds PRIVATE
    -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
target_link_options(test_esam_port_bounds PRIVATE -Wl,--gc-sections)
target_include_directories(test_esam_port_bounds PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/security
    ${BLADE_ROOT}/components/protocol/dl698
)
target_sources(test_nd698_report PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_report.c
)
target_sources(test_nd698_engine PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_engine.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_frame.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_segment.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_request.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_session.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_security.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_esam.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_object.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_record.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_report.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_axdr.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_time.c
    ${BLADE_ROOT}/components/core/utils/utils.c
)
target_sources(test_nd698_security_wrap PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_frame.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_segment.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_request.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_session.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_security.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_esam.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_object.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_record.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_report.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_axdr.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_time.c
    ${BLADE_ROOT}/components/core/utils/utils.c
)
target_sources(test_nd698_request PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_request.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_axdr.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_time.c
    ${BLADE_ROOT}/components/core/utils/utils.c
)
target_sources(test_nd698_object PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_object.c
)
target_sources(test_nd698_record PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_record.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_axdr.c
    ${BLADE_ROOT}/components/core/utils/utils.c
    ${BLADE_ROOT}/components/core/utils/rtc.c
)
target_sources(test_multi_link_interleaved PRIVATE
    ${BLADE_ROOT}/components/protocol/dl698/nd698_engine.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_frame.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_segment.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_request.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_session.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_security.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_esam.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_object.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_record.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_report.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_axdr.c
    ${BLADE_ROOT}/components/protocol/dl698/nd698_time.c
    ${BLADE_ROOT}/components/protocol/dl645/nd645_engine.c
    ${BLADE_ROOT}/components/protocol/dl645/nd645_command.c
    ${BLADE_ROOT}/components/protocol/dl645/nd645_frame.c
    ${BLADE_ROOT}/components/protocol/dl645/nd645_report.c
    ${BLADE_ROOT}/components/protocol/dl645/nd645_request.c
    ${BLADE_ROOT}/components/core/utils/utils.c
)
target_sources(test_idis_board_transport_context PRIVATE
    ${BLADE_ROOT}/targets/metering/idis_single/board/idis_board_transport.c
)
target_sources(test_idis_uart_descriptor PRIVATE
    ${BLADE_ROOT}/targets/metering/idis_single/board/idis_board_uart.c
)
target_include_directories(test_idis_uart_descriptor PRIVATE
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500
)
target_sources(test_idis_board_eeprom_state PRIVATE
    ${BLADE_ROOT}/targets/metering/idis_single/board/idis_board_eeprom.c
    ${BLADE_ROOT}/infra/drivers/storage/eeprom/eeprom.c
)
target_include_directories(test_idis_board_eeprom_state PRIVATE
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500
)
target_sources(test_idis_board_flash_state PRIVATE
    ${BLADE_ROOT}/targets/metering/idis_single/app/board_ports.c
    ${BLADE_ROOT}/targets/metering/idis_single/board/idis_board_flash.c
)
target_sources(test_idis_app_core PRIVATE
    ${BLADE_ROOT}/targets/metering/idis_single/app/app_core.c
)
target_sources(test_idis_wiring_power PRIVATE
    ${BLADE_ROOT}/targets/metering/idis_single/app/wiring_power.c
    ${BLADE_ROOT}/targets/metering/idis_single/app/app_core.c
    ${BLADE_ROOT}/targets/metering/idis_single/app/wiring_state.c
)
target_include_directories(test_idis_wiring_power PRIVATE
    ${BLADE_ROOT}/targets/metering/idis_single/app
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/include
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor/Lib_Driver/inc
)
target_compile_options(test_idis_wiring_power PRIVATE
    -include "${CMAKE_CURRENT_SOURCE_DIR}/sim/include/sim_compat.h"
)
target_include_directories(test_idis_board_flash_state PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/include
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor/Lib_Driver/inc
)
target_compile_options(test_idis_board_flash_state PRIVATE
    -include "${CMAKE_CURRENT_SOURCE_DIR}/sim/include/sim_compat.h"
)
target_sources(test_stategrid_storage_state PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/storage_device.c
    ${BLADE_ROOT}/targets/metering/stategrid_single/board/sg_board_eeprom.c
    ${BLADE_ROOT}/targets/metering/stategrid_single/board/sg_board_flash.c
    ${BLADE_ROOT}/infra/drivers/storage/eeprom/eeprom.c
    ${BLADE_ROOT}/infra/drivers/storage/mx25l3206e/mx25l3206e.c
)
target_include_directories(test_stategrid_storage_state PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/include
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor/Lib_Driver/inc
    ${BLADE_ROOT}/targets/metering/stategrid_single/board
)
target_compile_options(test_stategrid_storage_state PRIVATE
    -include "${CMAKE_CURRENT_SOURCE_DIR}/sim/include/sim_compat.h"
)
target_sources(test_stategrid_esam_state PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/board/sg_board_esam.c
)
target_include_directories(test_stategrid_esam_state PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/include
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor/Lib_Driver/inc
    ${BLADE_ROOT}/targets/metering/stategrid_single/board
)
target_compile_options(test_stategrid_esam_state PRIVATE
    -include "${CMAKE_CURRENT_SOURCE_DIR}/sim/include/sim_compat.h"
)
target_sources(test_stategrid_rn8209_state PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/board/sg_board_rn8209.c
)
target_include_directories(test_stategrid_rn8209_state PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/include
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor/Lib_Driver/inc
    ${BLADE_ROOT}/targets/metering/stategrid_single/board
)
target_compile_options(test_stategrid_rn8209_state PRIVATE
    -include "${CMAKE_CURRENT_SOURCE_DIR}/sim/include/sim_compat.h"
)
target_sources(test_idis_board_esam_state PRIVATE
    ${BLADE_ROOT}/targets/metering/idis_single/board/idis_board_esam.c
)
target_include_directories(test_idis_board_esam_state PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/include
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor
    ${BLADE_ROOT}/infra/soc/v85xxp/v8500/vendor/Lib_Driver/inc
)
target_compile_options(test_idis_board_esam_state PRIVATE
    -include "${CMAKE_CURRENT_SOURCE_DIR}/sim/include/sim_compat.h"
)

# The mbase search count test compiles the legacy resource manager directly.
# It is vendor-style code with implicit declarations and unused helpers, so it
# keeps its own -w; the test file itself stays under the shared warning flags.
target_sources(test_mbase_search_counts PRIVATE
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_param_store.c
    ${BLADE_ROOT}/components/core/utils/utils.c
    ${BLADE_ROOT}/components/core/utils/list.c
)
target_compile_definitions(test_mbase_search_counts PRIVATE ND_RESOURCE_TOOL_TEST=1)
target_compile_options(test_mbase_search_counts PRIVATE -ffunction-sections -fdata-sections $<$<C_COMPILER_ID:GNU>:--param=asan-globals=0>)
target_link_options(test_mbase_search_counts PRIVATE -Wl,--gc-sections)
set_source_files_properties(
    ${BLADE_ROOT}/targets/metering/stategrid_single/app/sg_param_store.c
    ${BLADE_ROOT}/components/core/utils/utils.c
    PROPERTIES COMPILE_OPTIONS "-w;-Wno-error=implicit-function-declaration;-ffunction-sections;-fdata-sections"
)

# ---------------------------------------------------------------------------
# Whole-firmware host simulation
#
# Builds the stategrid_meter application, domain, mapper and resource-manager
# sources from the authoritative IAR project, replacing the board/SOC layers
# with tests/sim stubs and file-backed EEPROM/flash devices. The entry point
# still runs the real baremetal loop; its infinite loop is bounded by
# nd_sim_should_stop().
# ---------------------------------------------------------------------------

option(BLADE_BUILD_SIM "Build the whole-firmware host simulation" ON)
option(BLADE_FIRMWARE_SIM_PROFILE "Build firmware_sim with gprof instrumentation" OFF)

if(BLADE_BUILD_SIM)
set(FIRMWARE_SIM_MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/firmware_sim_manifest.cmake")
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${BLADE_ROOT}/tools/generators/firmware_sim_manifest.py --cmake
    OUTPUT_FILE ${FIRMWARE_SIM_MANIFEST}
    RESULT_VARIABLE FIRMWARE_SIM_MANIFEST_RESULT
)
if(NOT FIRMWARE_SIM_MANIFEST_RESULT EQUAL 0)
    message(FATAL_ERROR "cannot generate firmware simulation manifest")
endif()
include(${FIRMWARE_SIM_MANIFEST})

set(FIRMWARE_SIM_ENTRY ${BLADE_ROOT}/targets/metering/stategrid_single/app/stategrid_meter_entry.c)

# The target app translation units skip the sim's -w so callback signature
# mismatches fail the build. GCC 11 only warns about them unless they are
# made errors.
set(FIRMWARE_SIM_TARGET_APPS)
foreach(source ${FIRMWARE_SIM_SOURCES})
    if(source MATCHES "/targets/metering/stategrid_single/app/")
        list(APPEND FIRMWARE_SIM_TARGET_APPS ${source})
    endif()
endforeach()
list(REMOVE_ITEM FIRMWARE_SIM_SOURCES ${FIRMWARE_SIM_TARGET_APPS})

add_library(firmware_sim_entry OBJECT ${FIRMWARE_SIM_ENTRY})
target_include_directories(firmware_sim_entry PRIVATE ${FIRMWARE_SIM_INCLUDES})
target_compile_definitions(firmware_sim_entry PRIVATE
    ND_FIRMWARE_SIM
    main=nd_firmware_main)
target_compile_options(firmware_sim_entry PRIVATE
    -fcommon
    -fno-stack-protector
    -Werror=incompatible-pointer-types
    # Keep the entry's implicit declarations non-fatal on GCC 14+.
    -Wno-error=implicit-function-declaration
    -include "${BLADE_ROOT}/tests/sim/include/sim_compat.h"
)

add_library(firmware_sim_target_apps OBJECT ${FIRMWARE_SIM_TARGET_APPS})
target_include_directories(firmware_sim_target_apps PRIVATE ${FIRMWARE_SIM_INCLUDES})
target_compile_definitions(firmware_sim_target_apps PRIVATE ND_FIRMWARE_SIM)
target_compile_options(firmware_sim_target_apps PRIVATE
    -fcommon
    -fno-stack-protector
    -Werror=incompatible-pointer-types
    -Wno-error=implicit-function-declaration
    -include "${BLADE_ROOT}/tests/sim/include/sim_compat.h"
)

add_executable(firmware_sim
    ${FIRMWARE_SIM_SOURCES}
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/sim_main.c
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/sim_trace.c
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/sim_devices.c
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/sim_esam.c
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/sim_stubs.c
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/sim_script.c
    ${CMAKE_CURRENT_SOURCE_DIR}/sim/perf_probe.c
    ${CMAKE_CURRENT_SOURCE_DIR}/support/file_store.c
)
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/sim/perf_probe.c
    PROPERTIES COMPILE_OPTIONS "-O2")
# The CRC guardrail must measure optimized code; this file is host-sim only.
set_source_files_properties(
    ${BLADE_ROOT}/components/protocol/dl698/nd698_frame.c
    PROPERTIES COMPILE_OPTIONS "-O2")
target_include_directories(firmware_sim PRIVATE ${FIRMWARE_SIM_INCLUDES})
target_compile_definitions(firmware_sim PRIVATE ND_FIRMWARE_SIM ND_PERF_PROBE)
target_compile_options(firmware_sim PRIVATE
    -fcommon
    -fno-stack-protector
    -w
    # Legacy target sources still rely on implicit declarations; GCC 14 makes
    # them a hard error even under -w. New code is covered by the strict build.
    -Wno-error=implicit-function-declaration
    -include "${BLADE_ROOT}/tests/sim/include/sim_compat.h"
)
target_link_options(firmware_sim PRIVATE -no-pie -Wl,--section-start=.sim_periph=0x40000000)
target_link_libraries(firmware_sim PRIVATE m firmware_sim_entry firmware_sim_target_apps)
if(BLADE_FIRMWARE_SIM_PROFILE)
    target_compile_options(firmware_sim PRIVATE -pg)
    target_compile_options(firmware_sim_entry PRIVATE -pg)
    target_compile_options(firmware_sim_target_apps PRIVATE -pg)
    target_link_options(firmware_sim PRIVATE -pg)
endif()

add_test(NAME firmware_sim
    COMMAND firmware_sim --cycles 3
            --eeprom ${CMAKE_CURRENT_BINARY_DIR}/backupfiles/test_eeprom.bin
            --flash ${CMAKE_CURRENT_BINARY_DIR}/backupfiles/test_flash.bin
)

add_test(NAME firmware_acceptance
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/acceptance/run.py
            --cases ${BLADE_ROOT}/targets/metering/stategrid_single/tests/acceptance
            --sim $<TARGET_FILE:firmware_sim>
            --workdir ${CMAKE_CURRENT_BINARY_DIR}/acceptance/work
            --evidence-dir ${CMAKE_CURRENT_BINARY_DIR}/acceptance/evidence
)
add_test(NAME test_stategrid_645_regression
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/unit/test_stategrid_645_regression.py
            $<TARGET_FILE:firmware_sim>
)
# Each sim run has its own 60 s harness timeout; the suite writes thousands of
# small trace files, so an I/O-loaded host needs more than two minutes.
set_tests_properties(firmware_acceptance PROPERTIES
    LABELS acceptance
    TIMEOUT 600
)
endif()

# Pure C second-order order overlay checks. Compiling the real class sources
# with the synthetic include directory first proves an order can replace its
# tables without editing class .c files or running a generator.
add_executable(test_idis_order_overlay
    ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/idis_order_overlay/overlay_check.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_profile_table.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_register.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_data.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_script_table.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_cosem_port.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/nd_idis_capture.c
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/classes/nd_ic_association.c
)
target_include_directories(test_idis_order_overlay PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/idis_order_overlay
    ${BLADE_ROOT}
    ${BLADE_ROOT}/components/profiles/idis_pack3/cosem/generated
)
target_link_libraries(test_idis_order_overlay PRIVATE
    unity test_support blade_target_host blade_idis_skeleton test_fakes)
target_compile_options(test_idis_order_overlay PRIVATE
    -Wno-missing-prototypes -Wno-missing-braces
    -Wno-missing-field-initializers)
add_test(NAME test_idis_order_overlay COMMAND test_idis_order_overlay)

add_executable(test_sg698_order_overlay
    ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/sg698_order_overlay/overlay_check.c
    ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_variable.c
    ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_meter_type.c
    ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_event.c
    ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_record.c
    ${BLADE_ROOT}/components/profiles/stategrid_single/object/nd_obj_parameter.c
)
target_include_directories(test_sg698_order_overlay PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/sg698_order_overlay
    ${BLADE_ROOT}
    ${BLADE_ROOT}/components/profiles/stategrid_single/object/generated/meta
)
target_compile_options(test_sg698_order_overlay PRIVATE
    -Wno-missing-prototypes -Wno-missing-braces
    -Wno-missing-field-initializers)
add_test(NAME test_sg698_order_overlay COMMAND test_sg698_order_overlay)
