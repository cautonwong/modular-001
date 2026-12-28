# nd-domain-drive: new industry example module (auto-discovered by nd new /
# check_modules; no center whitelist edit).

hfp_module_unit(domain.drive domain)
hfp_module_source(domain.drive domains/drive/bldc_foc.c)
hfp_module_source(domain.drive domains/drive/bldc_foc.h)

hfp_module_unit(driver.drive_pwm_adc_sync platform)
hfp_module_source(driver.drive_pwm_adc_sync infra/drivers/drive/pwm_adc_sync/pwm_adc_sync.c)
hfp_module_source(driver.drive_pwm_adc_sync infra/drivers/drive/pwm_adc_sync/pwm_adc_sync.h)

hfp_module_unit(profiles.drive_pump profiles)
hfp_module_source(profiles.drive_pump components/profiles/drive_pump/nd_drive_modbus_table.c)
hfp_module_source(profiles.drive_pump components/profiles/drive_pump/nd_drive_modbus_table.h)
hfp_module_uses(profiles.drive_pump domain.drive)
