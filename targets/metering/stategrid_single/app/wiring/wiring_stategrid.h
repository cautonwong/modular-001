#ifndef ND_TARGET_STATEGRID_WIRING_H
#define ND_TARGET_STATEGRID_WIRING_H

#include "targets/metering/stategrid_single/board/time_link_instance.h"
#include "targets/metering/stategrid_single/board/uart_driver.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_frame.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_report_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_connect_security_port.h"
#include "targets/metering/stategrid_single/security/dl698_esam_port.h"
#include "components/core/ports/pipeline_view.h"
#include "components/core/utils/utils.h"
#include "components/core/bus/nd_bus.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "targets/metering/stategrid_single/board/meter_config.h"
#include "targets/metering/stategrid_single/board/meter_status.h"
#include "components/profiles/stategrid_single/protocol698/factory_cfg.h"
#include "targets/metering/stategrid_single/app/display/display_data_port.h"
#include "components/profiles/stategrid_single/include/freeze_data_port.h"
#include "components/profiles/stategrid_single/include/event_data_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_object_port.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_record_port.h"
#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_security_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl645_object_port.h"
#include "resource_tool.h"
#include "cpu_surport.h"
#include "targets/metering/stategrid_single/app/app_entry.h"
#include "targets/metering/stategrid_single/app/pids.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/app/ram_budget.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "targets/metering/stategrid_single/board/board_flash.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/profiles/stategrid_single/persistence/legacy_energy_layout.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/driver_entry.h"
#include "targets/metering/stategrid_single/app/iar_linker_symbols.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "targets/metering/stategrid_single/app/key_config.h"
#include "targets/metering/stategrid_single/app/uart_timeout.h"
#include "app_core.h"
#include "components/protocol/dl645/nd645_engine.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "domains/power_control/load_control/load_control.h"
#include "components/profiles/stategrid_single/include/demand_adapter.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "targets/metering/stategrid_single/board/board_eeprom.h"
#include "infra/drivers/storage/block/block_ops.h"
#include "components/storage/engine/pulse_snapshot.h"
#include <string.h>

/* The supply callbacks take void *instance; register_* declares a typed
 * instance pointer. The ABI is identical, so match it here. */
typedef int16_t (*resource_supply_fn)(stategrid_context_t *, uint16_t,
                                      uint32_t *, uint32_t *, uint32_t *);
typedef int (*resource_map_fn)(stategrid_context_t *, uint32_t, uint8_t *,
                               uint16_t, void *, uint16_t);

#ifdef ND_FIRMWARE_SIM
int nd_sim_should_stop(stategrid_context_t * instance);
void nd_sim_after_run(stategrid_context_t * instance);
void nd_sim_event(uint8_t from, uint8_t to, uint8_t ctrl, uint16_t len);
void nd_sim_filter(const char *pipeline, uint8_t filter_id, int ret);
void nd_sim_storage_layout(uint32_t used, uint32_t region);
#endif

int stategrid_wiring_power_init(stategrid_context_t *ctx);
int stategrid_wiring_storage_cache(stategrid_context_t *ctx);
int stategrid_wiring_storage_resources(stategrid_context_t *ctx);
int stategrid_wiring_storage_restore(stategrid_context_t *ctx);
int stategrid_wiring_comm_buffers(stategrid_context_t *ctx);
int stategrid_wiring_comm_698_block(stategrid_context_t *ctx);
int stategrid_wiring_comm_645_block(stategrid_context_t *ctx);
int stategrid_wiring_comm_bus(stategrid_context_t *ctx);
int stategrid_wiring_metering_mbase(stategrid_context_t *ctx);
int stategrid_wiring_metering_regions(stategrid_context_t *ctx);
int stategrid_wiring_metering_apps(stategrid_context_t *ctx);
void stategrid_comm_publish_event(stategrid_context_t *ctx,
                                  nd_event_topic_t topic);
void stategrid_comm_publish_power_event(stategrid_context_t *ctx, uint8_t on);
void csstack_base_init(void);

#endif
