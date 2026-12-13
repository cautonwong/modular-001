#include "components/profiles/stategrid_single/include/message.h"

#include "components/core/ports/record_storage.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

int nd_record_storage_save_index(void *ctx, uint32_t oad,
                                uint32_t *index)
{
    struct record_storage_id_info_t info;

    if ((ctx == NULL) || (index == NULL)) {
        return -1;
    }
    if (get_record_id_info((stategrid_context_t *)ctx, oad, &info) < 0) {
        return -1;
    }
    *index = info.save_index;
    return 0;
}

int nd_record_storage_change_format(void *ctx, uint8_t *des,
                                    const uint8_t *src, uint32_t oad_req,
                                    uint32_t oad_src, int mode)
{
    if (ctx == NULL) {
        return -1;
    }
    return record_change_format((stategrid_context_t *)ctx, des, (uint8_t *)src,
                                oad_req, oad_src,
                                (enum format_conversion_mode)mode);
}

int nd_record_storage_clear_program_list(void *ctx, void *pipeline,
                                         void *mesg)
{
    if (ctx == NULL) {
        return -1;
    }
    return MeterWr_obj_list_clear((stategrid_context_t *)ctx,
                                  (void *)pipeline,
                                  (struct message_t *)mesg);
}

int nd_record_storage_trigger_645_record(void *ctx, uint32_t di,
                                         uint8_t tag)
{
    if (ctx == NULL) {
        return -1;
    }
    return trigger_MeterWr645_record((stategrid_context_t *)ctx, di, tag);
}
