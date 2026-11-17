#include "infra/boards/stategrid_single_phase/board_flash.h"
#include "infra/boards/stategrid_single_phase/board_ops.h"
#include "cpu_surport.h"
#include "nidavellir.h"

/* Legacy driver_ops bridge for the resource tool. Delete with the device
 * model once the resource tool reads board_flash() directly. */
static int legacy_init(struct instance_t *instance,
                       const struct dev_info_t *dev)
{
    (void)instance;
    (void)dev;
    return board_flash() != NULL ? 0 : -1;
}

static int legacy_control(struct instance_t *instance,
                          const struct dev_info_t *dev, uint8_t ctrl,
                          void *ctrl_parameter)
{
    uint32_t *address = (uint32_t *)ctrl_parameter;

    (void)instance;
    (void)dev;
    if (ctrl != CTRL_FLS_SECTOR_ERASE || address == NULL) {
        return 0;
    }
    return nd_mx25l3206e_erase(board_flash(), *address,
                               ND_MX25L3206E_SECTOR_SIZE) == 0
               ? 1
               : 0;
}

static int legacy_read(struct instance_t *instance, const struct dev_info_t *dev,
                       uint32_t addr, uint16_t len, void *src)
{
    (void)instance;
    (void)dev;
    return nd_mx25l3206e_read(board_flash(), addr, src, len) == 0 ? 1 : 0;
}

static int legacy_write(struct instance_t *instance,
                        const struct dev_info_t *dev, uint32_t addr,
                        uint16_t len, void *src)
{
    (void)instance;
    (void)dev;
    return nd_mx25l3206e_write(board_flash(), addr, src, len) == 0 ? 1 : 0;
}

const struct driver_ops_t nor_flash_driver = {
    legacy_init,
    legacy_control,
    legacy_read,
    legacy_write,
};
