#include <stdbool.h>
#include "components/core/fifo/fifo.h"
#include "fr_axdr.h"
#include "fr_698.h"
#include "application/adapters/dl698/fr_698.h"
#include "dl698_time.h"
#include "components/core/types/utils.h"
#include "components/core/ports/pipeline_view.h"


#ifdef WIN32_U_TEST

int __nd_get(void * instance, uint32_t id, uint8_t* buf, uint16_t buf_size, void* ctx)
{
    return nd_get(instance, id, buf, buf_size, ctx);
}

int __nd_set(void * instance, uint32_t id, uint8_t* buf, uint16_t buf_size, void* ctx)
{
    return nd_set(instance, id, buf, buf_size, ctx);
}

int __nd_action(void * instance, uint32_t id, uint8_t* buf, uint16_t buf_size, void* ctx)
{
    return nd_action(instance, id, buf, buf_size, ctx);
}

#endif



int check_oad(uint32_t oad)
{
    uint16_t val = 0xF000&(oad>>16);
    if((val >= 0x8000) && (0xF000 != val)){
        return -DAR_OTHERS_ERROR;
    }
    return 0;
}
