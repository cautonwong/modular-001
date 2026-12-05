#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#ifndef WIN32
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#endif // !WIN32


int ACTION_2_Variable(void *instance, uint32_t id, uint8_t* buf, nd_dl698_object_rsp_t *rsp)
{
    const nd_dl698_object_req_t* req = rsp->req;
    uint8_t  method;
    uint16_t oad;
    uint8_t *p = buf;
    uint32_t Temp32A;
    uint8_t channel = 0;

    if((req)&&(req->channel < FR_698_CHL_NUM))
    {
        channel = req->channel;
    }
    
    oad = (unsigned short)((id & 0xFFFF0000) >> 16);
    method = (unsigned char)((id & 0x0000FF00) >> 8);    //方法
    
    if(!nd_mb_valid(instance))
    {
        return -1;
    }
    
    
    switch (oad)
    {
        case 0x2015:
            if(method == 127)// 上报状态确认
            {
                if ((p[0] != TYPE_bit_string) || (p[1] != 32))
                {
                    return -DAR_TYPE_NOT_MATCH;
                }   
                p += 2;

                Temp32A = buf_to_uint32_msb(p);
                p += 4;
                (nd_mbase_report_2015state(nd_mb_mbase(instance)))[channel] &= ~Temp32A;
                report_stat_reset_from_698(instance,  Temp32A);
                stategrid_event_out_check(instance);
                return (p-buf);
            }                
            break;
        
        default:
            break;
    }
    return -DAR_RW_REJECT;
}
