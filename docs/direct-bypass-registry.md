# Strong Real-Time Direct Bypass Registry (C66)

Exceptions that bypass the soft-real-time queue path must be registered here
with a 1:1 match against `[realtime].direct_bypass` in product manifests.
Each entry must name a real C entry function and an explicit measurement state.

| Product | Bypass ID | Entry Function | Max Budget (us) | Measurement Status | Rationale |
| --- | --- | --- | ---: | --- | --- |
| examples/bldc_pump_demo | pwm_trip | nd_pwm_adc_sync_trip_zero | 5 | HOST-TWIN / HIL-PENDING | 过流/过温/失步硬件急停直通，绕过软实时队列 |
| targets/drive/bldc_pump | pwm_trip | nd_pwm_adc_sync_trip_zero | 5 | HOST-TWIN / HIL-PENDING | 过流/过温/失步硬件急停直通，绕过软实时队列 |
