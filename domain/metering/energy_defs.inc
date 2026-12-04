/* Private aggregate layout shared by energy.c and metering.c. Never include
 * from a public header or a target. */
struct nd_energy_book {
    nd_energy_channel_t forward;
    nd_energy_channel_t reverse;
    uint32_t meter_const;
    uint8_t cal_word;
    uint32_t save_step;
    nd_energy_amount_t month;
};
