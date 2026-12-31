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


static unsigned char CommWrite_SpecProc(void *instance, unsigned char *prx,
                                        unsigned long ID)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    stategrid_board_state_t *board = stategrid_board_root();
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint32_t temp;

    if (!nd_mb_valid(instance)) return (unsigned char)-1;
    uint32_t id = (uint32_t)ID;
    if ((unsigned long)id != ID) return 1;
    switch ((uint16_t)(id >> 16)) {
    case 0xA600:
        if ((uint16_t)id != 0x0305u) return 1;
        sg_param1_io(port, ADJ_Other, prx, 4, 1);
        break;
    case 0xA8F0:
        if ((uint16_t)id != 0x0053u) return 1;
        {
            uint8_t t[6];
            bcd_to_hex_array(t, prx, 6);
            m->v_powerdown_tm = (struct tm){
                .tm_sec = t[0], .tm_min = t[1], .tm_hour = t[2],
                .tm_mday = t[3], .tm_mon = t[4] - 1, .tm_year = t[5] + 100,
            };
        }
        break;
    case 0xA8FF:
        if ((uint16_t)id != 0xFFF0u && (uint16_t)id != 0xFFF1u) return 1;
        temp = buf_to_uint32_lsb(prx);
        if (Energy_Set(instance, temp, id == 0xA8FFFFF0u ? 0u : 1u) == 0)
            return (unsigned char)-1;
        break;
    case 0xA800:
        switch ((uint16_t)id) {
        case 0x0101:
        case 0x0201:
        case 0x0203:
        case 0x0204:
        case 0x020A:
        case 0x020C:
            break;
        case 0x0202:
            meteric_para_clr(instance, 0);
            emu_calibration_clear(instance);
            break;
        case 0x0105:
            if (para_init(instance) < 0 || meter_clr(instance) == 0)
                return (unsigned char)-1;
            break;
        case 0x0208: {
            uint8_t flags = (uint8_t)(board->app.factory3.adjflag
                                      & ~(F_ALadj | F_ANadj));
            memcpy(&board->app.factory3.Ua, prx, 4);
            memcpy(&board->app.factory3.Ia, prx + 4, 4);
            memcpy(&board->app.factory3.Pa, prx + 8, 4);
            memcpy(&board->app.factory3.Ian, prx + 48, 4);
            if (board->app.factory3.Pa != 0) flags |= F_ALadj;
            if (board->app.factory3.Ian != 0) flags |= F_ANadj;
            board->app.factory3.adjflag = flags;
            meterchip_adj_self(instance, &board->app.factory3);
            break;
        }
        case 0x020B:
            board->app.adj_poffset.tick = 0;
            board->app.adj_poffset.flag = 0xA55AA55A;
            board->app.adj_poffset.power_avg = 0;
            memcpy(&board->app.adj_poffset.ps, prx, 4);
            break;
        default:
            return 1;
        }
        break;
    default:
        return 1;
    }
    return 0;
}

__attribute__((noinline))
signed char Comm_Write(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                       uint8_t *len, struct context_645_t *ctx)
{
    return (signed char)nd_sg645_comm_write(instance, p_rx, p_tx, len, ctx,
                                            CommWrite_SpecProc);
}
