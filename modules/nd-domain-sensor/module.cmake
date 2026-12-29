# nd-domain-sensor: fifth industry example module (auto-discovered by nd new /
# check_modules; no center whitelist edit).

hfp_module_unit(domain.sensor domain)
hfp_module_source(domain.sensor domains/sensor/env_monitor.c)
hfp_module_source(domain.sensor domains/sensor/env_monitor.h)

hfp_module_unit(profiles.env_modbus profiles)
hfp_module_source(profiles.env_modbus components/profiles/env_modbus/nd_env_modbus_table.c)
hfp_module_source(profiles.env_modbus components/profiles/env_modbus/nd_env_modbus_table.h)
hfp_module_uses(profiles.env_modbus domain.sensor)
