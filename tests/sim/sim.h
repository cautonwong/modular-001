#ifndef ND_TESTS_SIM_SIM_H
#define ND_TESTS_SIM_SIM_H

#include "targets/metering/stategrid_single/app/stategrid_context.h"

#include <stdint.h>
#include "target.h"
typedef struct {
    unsigned cycles;
    unsigned arena_size;
    unsigned fail_malloc_at;
    const char *eeprom_path;
    const char *flash_path;
    const char *trace_path;
    const char *scenario_path;
    const char *uart_tx_path;
    const char *uart_tx_hex_path;
    const char *uart_plc_tx_path;
    const char *uart_ir_tx_path;
    const char *relay_log_path;
    const char *backlight_log_path;
    const char *lcd_log_path;
    const char *start_time;
    const char *perf_json_path;
    int verbose;
} sim_config_t;

extern sim_config_t g_sim;

int sim_devices_init(void);
void sim_meter_set_chip_fault(int fault);
void sim_meter_set_adc(uint8_t channel, int32_t value);
/* Fail every write through the board EEPROM driver; used to drive the
 * storage-fault ACK paths from the acceptance scenario grammar. */
void sim_eeprom_set_write_fault(int fail);
/* Mid-write cut: let n EEPROM writes through, drop the next one and freeze the
 * image; nd_sim_should_stop then ends the run without a graceful save. */
void sim_eeprom_set_write_cut(int writes_before_cut);
int sim_eeprom_write_cut_fired(void);
/* ESAM chip model outcome; `esam ok|deny|fault` in the scenario selects it. */
enum {
    SIM_ESAM_OK = 0,
    SIM_ESAM_DENY = 1,
    SIM_ESAM_FAULT = 2
};
void sim_esam_set_mode(uint8_t mode);
void sim_devices_close(void);

int sim_scenario_load(const char *path);
void sim_scenario_apply(stategrid_context_t *instance, unsigned cycle);
void sim_scenario_apply_stage(const char *name);
int sim_scenario_power_on(void);
int sim_scenario_relay_is_off(void);
int sim_scenario_cover_closed(void);
int sim_scenario_key_pressed(void);
int sim_scenario_key_released(void);

int sim_script_open(void);
void sim_script_close(void);
void sim_uart_bind(uint8_t channel, void *tx_fifo, void *rx_fifo);
void sim_uart_tx_byte(uint8_t byte, unsigned index);
void sim_uart_drain(void);

void sim_log_relay(const char *action);
void sim_log_backlight(int on);
void sim_log_lcd(const uint8_t *segments, unsigned len);

/* Simulator-owned LCD framebuffer; display.c aliases its LCD pointer here. */
LCD_TypeDef *nd_sim_lcd(void);
void nd_sim_lcd_snapshot(void);

int nd_sim_should_stop(stategrid_context_t *instance);
int nd_sim_malloc_should_fail(void);
unsigned nd_sim_malloc_count(void);
void nd_sim_after_run(stategrid_context_t *instance);
void nd_sim_filter(const char *pipeline, uint8_t filter_id, int ret);
void nd_sim_event(uint8_t from, uint8_t to, uint8_t ctrl, uint16_t len);
void nd_sim_stage(const char *name);
void nd_sim_storage_layout(uint32_t used, uint32_t region);
void nd_sim_system_reset(void);

/* Budget measurements recorded by one run. sim_trace.c owns the counters;
 * sim_script.c reports power events, sim_stubs.c reports watchdog kicks, and
 * sim_main.c supplies the host stack high-water mark. */
void sim_stats_power(int on, unsigned cycle);
void sim_stats_watchdog_kick(void);
void sim_stats_stack_high_water(unsigned bytes);
void sim_stats_report(void);
void nd_sim_poweroff(int on);
unsigned sim_eeprom_poweroff_pages(void);
unsigned sim_eeprom_poweroff_ms(void);
unsigned sim_eeprom_poweroff_snapshot_commits(void);

void sim_trace_open(void);
void sim_trace_close(void);
void sim_trace_printf(const char *format, ...);

/* Deterministic performance probes (perf_probe.c). */
void perf_probe_eeprom_read(void);
void perf_probe_pass(void);
void perf_probe_write(const char *path, stategrid_context_t *instance);

#endif /* ND_TESTS_SIM_SIM_H */
