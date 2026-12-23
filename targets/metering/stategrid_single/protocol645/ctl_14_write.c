#include "targets/metering/stategrid_single/protocol645/645id_table.h"

#include <string.h>

#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/nd_sg645_access.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/protocol/dl698/nd698_types.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

#define PARAM1_BASE ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_parameter_1 << 16))

static unsigned char CommWrite_SpecProc(void *instance, unsigned char *prx,
                                        unsigned long ID)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    stategrid_board_state_t *board = stategrid_board_root();
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t buf[4];
    uint32_t temp = 0;

    if (!nd_mb_valid(instance)) return (unsigned char)-1;
    switch (ID) {
    case 0xA8000202:
        meteric_para_clr(instance, 0);
        emu_calibration_clear(instance);
        break;
    case 0xA8000101: case 0xA8000201: case 0xA8000203:
    case 0xA8000204: case 0xA800020A: case 0xA800020C:
        break;
    case 0xA8000105:
        if (para_init(instance) < 0 || meter_clr(instance) == 0) return (unsigned char)-1;
        break;
    case 0xA6000305:
        memcpy(buf, prx, 4);
        nd_set_index_port(port, PARAM1_BASE + ADJ_Other, buf, 4);
        break;
    case 0xA8000208:
        memcpy(&board->app.factory3.Ua, prx, 4);
        memcpy(&board->app.factory3.Ia, prx + 4, 4);
        memcpy(&board->app.factory3.Pa, prx + 8, 4);
        memcpy(&board->app.factory3.Ian, prx + 48, 4);
        if (board->app.factory3.Pa != 0) board->app.factory3.adjflag |= F_ALadj;
        else board->app.factory3.adjflag &= (uint8_t)~F_ALadj;
        if (board->app.factory3.Ian != 0) board->app.factory3.adjflag |= F_ANadj;
        else board->app.factory3.adjflag &= (uint8_t)~F_ANadj;
        meterchip_adj_self(instance, &board->app.factory3);
        break;
    case 0xA800020B:
        board->app.adj_poffset.tick = 0;
        board->app.adj_poffset.flag = 0xA55AA55A;
        board->app.adj_poffset.power_avg = 0;
        memcpy(&board->app.adj_poffset.ps, prx, 4);
        break;
    case 0xA8F00053:
        m->v_powerdown_tm = (struct tm){
            .tm_sec = BCD_BYTE(prx[0]), .tm_min = BCD_BYTE(prx[1]),
            .tm_hour = BCD_BYTE(prx[2]), .tm_mday = BCD_BYTE(prx[3]),
            .tm_mon = BCD_BYTE(prx[4]) - 1,
            .tm_year = BCD_BYTE(prx[5]) + 100,
        };
        return 0;
    case 0xA8FFFFF0:
    case 0xA8FFFFF1:
        memcpy(&temp, prx, 4);
        if (Energy_Set(instance, temp, ID == 0xA8FFFFF0 ? 0u : 1u) == 0)
            return (unsigned char)-1;
        break;
    default:
        return 1;
    }
    return 0;
}

signed char Comm_Write(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                       uint8_t *len, struct context_645_t *ctx)
{
    return (signed char)nd_sg645_comm_write(instance, p_rx, p_tx, len, ctx,
                                            CommWrite_SpecProc);
}
