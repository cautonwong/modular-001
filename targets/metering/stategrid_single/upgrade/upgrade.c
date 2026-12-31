#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "targets/metering/stategrid_single/upgrade/upgrade_info.h"
#include "components/core/utils/utils.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

//测试某位是否为1
#define	TEST_BIT_BYTE(a,x)	((a)[(x)/8] & (1<<((x)%8)))

//设置某位为1
#define	SET_BIT_BYTE(a,x)	((a)[(x)/8] |= (1<<((x)%8)))

//清除某位为0
#define	CLR_BIT_BYTE(a,x)	((a)[(x)/8] &= (~(1<<((x)%8))))

/*
 * 0x304000ff
 * 起始升级帧：
 * 上位机发：68 11 11 11 11 11 11  68 7A len1 len2 32 33 73 63  data cs 16
 * len1 len2:如256字节，len1=00 len2-01
 * data: 升级文件前256字节
 * 表回：：68 11 11 11 11 11 11  68 FA len1 len2 32 33 73 63  ret cs 16
 * ret: 0--成功，其他为错误码

 * 0x304000ee
 * 升级帧：
 * 上位机发：68 11 11 11 11 11 11  68 7A len1 len2 21 33 73 63  index1 index2 data cs 16
 * len1 len2:如256字节，len1=00 len2-01;
 * index:2字节，帧序号(0-N), 如序号8  index1=0x08 index2=00;
 * data: 从升级文件256字节开始，分帧下发
 * 表回：：68 11 11 11 11 11 11  68 FA len1 len2 21 33 73 63  ret cs 16
 * ret: 0--成功，其他为错误码

 * 0x304000dd
 * 位图帧：
 * 上位机发：68 11 11 11 11 11 11  68 7A len1 len2 10 33 73 63  bitnum1 bitnum2 cs 16
 * len1 len2:如256字节，len1=00 len2-01;
 * bitnum:2字节，帧序号(0-N), 如8帧 bitnum1=0x11 bitnum2=00;
 * 表回：68 11 11 11 11 11 11  68 FA len1 len2 10 33 73 63  bitnum1 bitnum2 data cs 16
 * bitnum:2字节，帧序号(0-N), 如8帧 bitnum1=0x11 bitnum2=00;
 * data: 位图信息bitmap
 */


int upgrade_file_handle(void *instance, uint8_t *data, uint16_t len, uint8_t *data_tx, uint8_t *tx_len)
{
    struct upgrade_info_t *info =
        &((stategrid_context_t *)instance)->upgrade_info;
    if (len < 4u) {
        return -1;
    }
    uint32_t oad = 0;
    memcpy(&oad, data, 4);
    memcpy(data_tx, data, 4);
    uint8_t n = 4;
    if (oad == 0x304000ff) {
        if (len < 16u) {
            return -1;
        }
        memset(info, 0, sizeof(*info));
        memcpy(&info->magic_num, data + 4, 12);
        data_tx[n] = 1;
        if (info->magic_num == 0xef87) {
            info->status = 0x01;
            info->frm_no_last = 0;
            info->cur_verification = 0x9efc;
            data_tx[n] = 0;
        }
        n++;
    } else if (oad == 0x304000ee) {
        if (len < 8u) {
            return -1;
        }
        data_tx[n] = 1;
        if (info->magic_num == 0xef87) {
            uint16_t frm_no = 0, frm_size = 0;
            memcpy(&frm_no, data + 4, 2);
            memcpy(&frm_size, data + 6, 2);
            data_tx[n] = 2;
            if (frm_size == len - 8 && frm_no < info->frm_num
                && frm_size <= info->frm_size)
                data_tx[n] = 3;
        }
        n++;
    }
    *tx_len = n;
    return 0;
}

int upgrade_check_handle(void *instance)
{
    (void)instance;
    return 0;
}