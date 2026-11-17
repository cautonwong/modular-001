#include "infra/boards/stategrid_single_phase/board_eeprom.h"
#include "infra/boards/stategrid_single_phase/board_ops.h"
#include "nidavellir.h"

/* Legacy driver_ops bridge for the resource tool. Delete with the device
 * model once the resource tool reads board_eeprom() directly. */
static int legacy_init(struct instance_t *instance,
                       const struct dev_info_t *dev)
{
    (void)instance;
    (void)dev;
    return board_eeprom() != NULL ? 0 : -1;
}

static int legacy_control(struct instance_t *instance,
                          const struct dev_info_t *dev, uint8_t ctrl,
                          void *ctrl_parameter)
{
    (void)instance;
    (void)dev;
    (void)ctrl;
    (void)ctrl_parameter;
    return 0;
}

static int legacy_read(struct instance_t *instance, const struct dev_info_t *dev,
                       uint32_t addr, uint16_t len, void *src)
{
    (void)instance;
    (void)dev;
    return nd_eeprom_read(board_eeprom(), addr & 0xFFFFu, src, len) == 0
               ? 1
               : 0;
}

static int legacy_write(struct instance_t *instance,
                        const struct dev_info_t *dev, uint32_t addr,
                        uint16_t len, void *src)
{
    (void)instance;
    (void)dev;
    return nd_eeprom_write(board_eeprom(), addr & 0xFFFFu, src, len) == 0
               ? 1
               : 0;
}

const struct driver_ops_t eeprom_driver = {
    legacy_init,
    legacy_control,
    legacy_read,
    legacy_write,
};
