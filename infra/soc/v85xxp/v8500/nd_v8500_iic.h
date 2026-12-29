#ifndef ND_V8500_IIC_H
#define ND_V8500_IIC_H

#include <stdint.h>

/* Target pin binding supplied by the board's gpio file. */
void nd_iic_eeprom_power_set(int on);
void nd_iic_sda_output(void);
void nd_iic_sda_input(void);
void nd_iic_sda_set(int high);
int nd_iic_sda_read(void);
void nd_iic_scl_output(void);
void nd_iic_scl_set(int high);

/* Shared bit-banged I2C engine. */
void nd_board_iic_init(void);
int nd_board_iic_write(uint8_t device, const uint8_t *prefix,
                       uint16_t prefix_len, const uint8_t *buf, uint16_t len);
int nd_board_iic_read(uint8_t device, const uint8_t *prefix,
                      uint16_t prefix_len, uint8_t *buf, uint16_t len);

#endif
