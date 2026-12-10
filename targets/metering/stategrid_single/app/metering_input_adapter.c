#include "domains/metering/metering_input.h"
#include "targets/metering/stategrid_single/board/meter_config.h"
#include "cpu_surport.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

int nd_metering_input_read(void *ctx, nd_metering_input_t input,
                           int32_t *value)
{
    uint8_t channel;

    (void)ctx;
    switch (input)
    {
        case ND_METERING_INPUT_TEMPERATURE:
            channel = ND_ADC_CHANNEL_TEMPERATURE;
            break;
        case ND_METERING_INPUT_BATTERY:
            channel = ND_ADC_CHANNEL_BATTERY;
            break;
        default:
            return 0;
    }
    if (!mcu_adc_start_once(channel))
    {
        return 0;
    }
    return read_mcu_adc_measure_value(channel, value) != 0;
}
