/*!
 * \file      main.c
 *
 * \brief     main implementation
 */
/* Include ----------------------------------------------------------------------*/
#include "Includes.H"
#include "boot_guard.h"

/* type prototype ---------------------------------------------------------------*/
#define UPDATE_SUCCESS         (0x5aa55aa5)
#define UPDATE_DONE            (0xa55aa55a)

#define EEADDR_UpDataFlg       0

enum image_transfer_mode_t
{
	mode_01 = 0x01,
	mode_02 = 0x02,
	mode_03 = 0x03,
	mode_81 = 0x81,
	mode_82 = 0x82,
	mode_83 = 0x83,
};

extern unsigned char DLT97Prog(unsigned char program_ch, unsigned char block_size, unsigned int write_crc);
extern void Uart0Init(void);
extern void Uart4Init(void);
extern void Uart5Init(void);
extern void HD_CLK_InitPwrOn(void);
extern uint8_t HD_Storage_Access(uint32_t Addr, uint8_t *pDataBuf, uint32_t Len, HD_IIC_Operation_e Operate);
typedef struct
{
    uint16_t FileCrc;
    uint32_t FlgUpdate;
    uint32_t FileSize;
}GS_File_Ctrl_t;
/* Variables --------------------------------------------------------------------*/
GS_File_Ctrl_t FileCtrl;
uint8_t CodeBuff[256];
/* Const ------------------------------------------------------------------------*/
struct image_transfer_state_t
{
	unsigned char   transfer_enable;
	unsigned char   transfer_mode;
	unsigned char   block_size;
	unsigned char   last_blocksize;

	unsigned char   file_type;
	unsigned char   encryption_type;
	unsigned char   check_type;
	unsigned char   version[20];
	unsigned char   code_crc[16];

	unsigned char   enable_rst[4];
	unsigned char   block_num[4];

	unsigned char   datatime[4];
	unsigned char   image_enable[4];
};
/* End --------------------------------------------------------------------------*/

static int image_transfer_state_valid(const struct image_transfer_state_t *state)
{
    unsigned char mode = (unsigned char)(state->transfer_mode & 0x7Fu);

    return (state->transfer_enable == 0x09u)
           && (state->file_type == 0xFDu)
           && ((state->block_size == 128u) || (state->block_size == 196u))
           && ((mode == 0x01u) || (mode == 0x02u) || (mode == 0x03u));
}

static void image_transfer_state_clear(struct image_transfer_state_t *state)
{
    memset((unsigned char *)state, 0x00, sizeof(*state));
    (void)HD_Storage_Access(EEADDR_UpDataFlg, (uint8_t *)state,
                            sizeof(*state), STORAGE_WRITE);
}

int main(void)
{
    unsigned char fsl_status = 1u;
    unsigned short write_crc = 0u;
    struct image_transfer_state_t image_transfer_state;
    const boot_guard_port_t *guard = boot_guard_hw_port();
    uint32_t payload_addr = 0u;
    uint32_t image_size = 0u;
    unsigned char program_channel = 0u;
    unsigned char update_pending = 0u;
    
    HD_CLK_InitPwrOn();
    g_stSystemApi.pInitPwrOn();
    g_stSystemApi.WDT_Clear();
    g_stSystemApi.Delay_ms(100);
          
    memset((unsigned char *)&image_transfer_state, 0x00, sizeof(image_transfer_state));
    if (HD_Storage_Access(EEADDR_UpDataFlg,
                          (uint8_t *)&image_transfer_state,
                          sizeof(image_transfer_state), STORAGE_READ) == 0u)
    {
        memset((unsigned char *)&image_transfer_state, 0x00,
               sizeof(image_transfer_state));
    }

    if (image_transfer_state_valid(&image_transfer_state))
    {
        program_channel = (unsigned char)(image_transfer_state.transfer_mode & 0x7Fu);
        if (program_channel == 0x01u)
        {
            Uart4Init();
        }
        else if (program_channel == 0x02u)
        {
            Uart0Init();
        }
        else
        {
            Uart5Init();
        }

        HBF_LOOP_LBF((unsigned char *)&write_crc,
                     (unsigned char *)&image_transfer_state.code_crc[0], 2);
        if (boot_guard_prepare_update(guard, BOOT_APP_START_ADDR,
                                      BOOT_APP_CAPACITY) == 0)
        {
            fsl_status = DLT97Prog(program_channel,
                                   image_transfer_state.block_size, write_crc);
        }
        if (fsl_status == 0u)
        {
            image_transfer_state_clear(&image_transfer_state);
            update_pending = 0u;
        }
        else
        {
            update_pending = 1u;
        }
    }
    else
    {
        if ((image_transfer_state.transfer_enable != 0u)
            || (image_transfer_state.file_type != 0u)
            || ((image_transfer_state.block_size != 0u)
                && (image_transfer_state.block_size != 128u)
                && (image_transfer_state.block_size != 196u))
            || (image_transfer_state.transfer_mode != 0u))
        {
            image_transfer_state_clear(&image_transfer_state);
        }
    }

    if (boot_guard_boot(guard, BOOT_APP_START_ADDR, BOOT_APP_CAPACITY,
                        &payload_addr, &image_size) == 0)
    {
        g_stSystemApi.Jump2App(payload_addr);
    }

    while (1)
    {
        g_stSystemApi.WDT_Clear();
        if (update_pending != 0u)
        {
            if (boot_guard_prepare_update(guard, BOOT_APP_START_ADDR,
                                          BOOT_APP_CAPACITY) == 0)
            {
                fsl_status = DLT97Prog(program_channel,
                                       image_transfer_state.block_size,
                                       write_crc);
            }
            if (fsl_status == 0u)
            {
                image_transfer_state_clear(&image_transfer_state);
                update_pending = 0u;
                if (boot_guard_boot(guard, BOOT_APP_START_ADDR,
                                    BOOT_APP_CAPACITY, &payload_addr,
                                    &image_size) == 0)
                {
                    g_stSystemApi.Jump2App(payload_addr);
                }
            }
        }
    }
}

void assert_errhandler(uint8_t* file, uint32_t line)
{
  (void)file;
  (void)line;
  while (1)
  {
  }
}
