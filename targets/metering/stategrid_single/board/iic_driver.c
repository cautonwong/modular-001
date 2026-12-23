#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "target.h"
#include "core_cm0.h"
#include "cpu_surport.h"
#include "targets/metering/stategrid_single/board/board_transport.h"
#include "targets/metering/stategrid_single/board/iic_driver.h"
#include "targets/metering/stategrid_single/board/iic_pins.h"


#define IIC_DELAY()     iic_delay()

static __attribute__((noinline)) void iic_delay(void)
{
    __NOP();__NOP();__NOP();__NOP();__NOP();
    __NOP();__NOP();__NOP();__NOP();__NOP();
    __NOP();__NOP();__NOP();__NOP();__NOP();
    __NOP();__NOP();__NOP();__NOP();__NOP();
    __NOP();__NOP();__NOP();__NOP();__NOP();
    __NOP();__NOP();__NOP();__NOP();__NOP();
    __NOP();__NOP();__NOP();__NOP();__NOP();
    __NOP();__NOP();__NOP();__NOP();__NOP();
    __NOP();__NOP();__NOP();__NOP();__NOP();
    __NOP();__NOP();__NOP();__NOP();__NOP();
}




#if ND_BOARD_IIC_MODE == ND_BOARD_MODE_POLL


static void iic_ctrl(uint8_t ctrl)
{
    if ((ctrl == ACK_1) || (ctrl == ACK_0))
    {
        nd_iic_sda_set(ctrl == ACK_0);
        nd_iic_sda_output();
        IIC_DELAY();
        nd_iic_scl_set(1);
        nd_iic_scl_output();
        nd_iic_scl_set(0);
        return;
    }
    if (ctrl == START)
    {
        IIC_DELAY();
        nd_iic_sda_set(1);
    }
    else if (ctrl == STOP)
    {
        nd_iic_sda_set(0);
    }
    else
    {
        return;
    }
    nd_iic_sda_output();
    IIC_DELAY();
    nd_iic_scl_set(1);
    nd_iic_scl_output();
    IIC_DELAY();
    if (ctrl == START)
    {
        nd_iic_sda_set(0);
        IIC_DELAY();
        nd_iic_scl_set(0);
        IIC_DELAY();
    }
    else
    {
        nd_iic_sda_set(1);
        IIC_DELAY();
    }
}



static int iic_send_byte(uint8_t data)
{
    register uint8_t i;

    nd_iic_scl_set(0);
    nd_iic_sda_output();
    for( i=0;i<8;i++ )
    {
        nd_iic_sda_set((data & 0x00000080u) != 0u);
        IIC_DELAY();
        nd_iic_scl_set(1);
        data=data<<1;
        IIC_DELAY();
        nd_iic_scl_set(0);

    }
    IIC_DELAY();
    nd_iic_sda_input();
    IIC_DELAY();
    nd_iic_scl_set(1);
    IIC_DELAY();

    while (nd_iic_sda_read() != 0)
    {
        if (++i >= 200)
        {
            nd_iic_scl_set(0);
            return false;
        }
    }
    nd_iic_scl_set(0);
    IIC_DELAY();

    return true;
}


static void iic_recive_byte(uint8_t *byte)
{
    register uint32_t rcv_data = 0;
    register uint32_t i;

    nd_iic_sda_input();

    for( i=0;i<8;i++ )
    {
        nd_iic_scl_set(1);
        IIC_DELAY();
        rcv_data = rcv_data<<1;
        rcv_data |= (uint32_t)(nd_iic_sda_read() == 1);
        nd_iic_scl_set(0);
        IIC_DELAY();
    }

    *byte = (uint8_t)(rcv_data&0x000000FF);
}


void nd_board_iic_init(void)
{
    nd_iic_eeprom_power_set(1);
    IIC_DELAY();
    IIC_DELAY();
    IIC_DELAY();
    nd_iic_sda_output();
    nd_iic_sda_set(1);
    IIC_DELAY();
    nd_iic_scl_set(1);
    nd_iic_scl_output();
    IIC_DELAY();
}


static __attribute__((noinline)) int iic_send_block(const uint8_t *buf,
                                                     uint16_t len)
{
    while (len > 0) {
        if (!iic_send_byte(*buf)) {
            return 0;
        }
        buf++;
        len--;
    }
    return 1;
}

int nd_board_iic_write(uint8_t device, const uint8_t *prefix,
                       uint16_t prefix_len, const uint8_t *buf, uint16_t len)
{
    int ok;

    iic_ctrl(START);
    ok = iic_send_byte(device);
    if (ok) {
        ok = iic_send_block(prefix, prefix_len);
    }
    if (ok) {
        ok = iic_send_block(buf, len);
    }
    iic_ctrl(STOP);
    return ok ? 0 : -1;
}


int nd_board_iic_read(uint8_t device, const uint8_t *prefix,
                      uint16_t prefix_len, uint8_t *buf, uint16_t len)
{
    int ok;

    iic_ctrl(START);
    ok = iic_send_byte(device);
    if (ok) {
        ok = iic_send_block(prefix, prefix_len);
    }
    iic_ctrl(START);
    if (ok) {
        ok = iic_send_byte((uint8_t)(device | 0x01u));
    }
    while (ok && len > 0) {
        uint8_t byte;

        iic_recive_byte(&byte);
        iic_ctrl(len > 1 ? ACK_1 : ACK_0);
        *buf = byte;
        buf++;
        len--;
    }
    iic_ctrl(STOP);
    return ok ? 0 : -1;
}


/** @} */

#else

/*
 * The vendor lib_i2c controller API blocks in a status poll with no timeout
 * and its interrupt entry is not wired. Until that changes there is no IRQ or
 * DMA I2C transport; this build compiles but fails closed.
 */
void nd_board_iic_init(void)
{
}

int nd_board_iic_write(uint8_t device, const uint8_t *prefix,
                       uint16_t prefix_len, const uint8_t *buf, uint16_t len)
{
    (void)device;
    (void)prefix;
    (void)prefix_len;
    (void)buf;
    (void)len;
    return -1;
}

int nd_board_iic_read(uint8_t device, const uint8_t *prefix,
                      uint16_t prefix_len, uint8_t *buf, uint16_t len)
{
    (void)device;
    (void)prefix;
    (void)prefix_len;
    (void)buf;
    (void)len;
    return -1;
}

#endif
