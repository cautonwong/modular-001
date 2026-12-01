#include "targets/stategrid_meter/app/message.h"
#include "targets/stategrid_meter/app/record_storage_adapter.h"

#include "components/core/ports/record_storage.h"
#include "targets/stategrid_meter/app/events/gs_record.h"
#include "targets/stategrid_meter/persistence/legacy_control_block.h"
#include "targets/stategrid_meter/app/stategrid_context.h"

static int target_save_index(void *ctx, uint32_t oad, uint32_t *index)
{
    struct record_storage_id_info_t info;
    if (get_record_id_info((stategrid_context_t *)ctx, oad, &info) < 0) {
        return -1;
    }
    *index = info.save_index;
    return 0;
}

static int target_change_format(void *ctx, uint8_t *des, const uint8_t *src,
                                uint32_t oad_req, uint32_t oad_src, int mode)
{
    return record_change_format((stategrid_context_t *)ctx, des, (uint8_t *)src,
                                oad_req, oad_src,
                                (enum format_conversion_mode)mode);
}

static int target_clear_program_list(void *ctx, void *pipeline, void *mesg)
{
    return MeterWr_obj_list_clear((stategrid_context_t *)ctx,
                                  (void *)pipeline,
                                  (struct message_t *)mesg);
}

static int target_trigger_645_record(void *ctx, uint32_t di, uint8_t tag)
{
    return trigger_MeterWr645_record((stategrid_context_t *)ctx, di, tag);
}

void stategrid_record_storage_attach(stategrid_context_t *instance)
{
    instance->record_storage.ctx = instance;
    instance->record_storage.save_index = target_save_index;
    instance->record_storage.change_format = target_change_format;
    instance->record_storage.clear_program_list = target_clear_program_list;
    instance->record_storage.trigger_645_record = target_trigger_645_record;
}
