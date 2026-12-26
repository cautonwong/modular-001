#include "targets/metering/stategrid_single/board/time_link_instance.h"
#include "cpu_surport.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "lib_conf.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "uart_driver.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include "targets/metering/stategrid_single/board/uart_pins.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "components/profiles/stategrid_single/include/display_applications.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/board/board_eeprom.h"
#include "targets/metering/stategrid_single/board/board_flash.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "infra/soc/v85xxp/v8500/v85xxp_system.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "targets/metering/stategrid_single/app/driver_entry.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

#define over_Imax (stategrid_board.app.over_Imax)

const UART_InitType  Uart_InitType_485 =
{
    UART_MODE_Msk,
    UART_PARITY_EVEN_LIB,
    UART_WORDLEN_9B,
    UART_FIRSTBIT_LSB,
    9600,
};
const UART_InitType  Uart_InitType_module = 
{
    UART_MODE_Msk,
    UART_PARITY_EVEN_LIB,
    UART_WORDLEN_9B,
    UART_FIRSTBIT_LSB,
    9600,
};
const UART_InitType  Uart_InitType_ir = 
{
    UART_MODE_Msk,
    UART_PARITY_EVEN_LIB,
    UART_WORDLEN_9B,
    UART_FIRSTBIT_LSB,
    1200,
};

typedef struct {
    volatile uint32_t *reg;
    uint32_t and_mask;
    uint32_t or_mask;
} gpio_reg_op_t;

static void gpio_apply_ops(const gpio_reg_op_t *ops, uint8_t n)
{
    for (uint8_t i = 0; i < n; i++) {
        volatile uint32_t *r = ops[i].reg;
        *r = (*r & ops[i].and_mask) | ops[i].or_mask;
    }
}

static const gpio_reg_op_t k_eeprom_on_ops[] = {
    { &GPIOC->OEN, ~(BIT4 | BIT5 | BIT6), 0 },
    { &GPIOC->IE, ~(BIT4 | BIT5 | BIT6), 0 },
    { &GPIOC->DAT, ~0u, BIT6 },
};

static const gpio_reg_op_t k_forbid_bc_ops[] = {
    { &GPIOB->OEN, ~0u, GPIO_Pin_All }, { &GPIOB->IE, ~GPIO_Pin_All, 0 },
    { &GPIOC->OEN, ~0u, GPIO_Pin_All }, { &GPIOC->IE, ~GPIO_Pin_All, 0 },
};


void RTC_Second(void *para)
{
    stategrid_board_state_t *state = para;

    if (state != NULL) {
        fifoBuf_putByte(&state->irq_fifo, IRQ_RTC);
    }
}

//static uint8_t key_keep_flag = 0;
//static uint8_t key_keep_width = 0;
void IO_Interrupt(void *para)
{
   uint16_t cnt;
   stategrid_board_state_t *state = para;

    if (state == NULL) {
        return;
    }

    if( PMU_GetIOAINTStatus(GPIO_Pin_8))   //有功脉冲
    {
        PMU_ClearIOAINTStatus(GPIO_Pin_8);
        //GPIOF->OEN &=~BIT1;
        //GPIOF->IE &=~BIT1;
        //GPIOF->ATT &=~BIT1;
        //IO_DAT( GPIOF_DAT, 1) = 1;
        state->wpulse_light_open = 0x5a;
        //wpulse_light_flag = 0;
        fnINTTC3_Init(1);
    }

    if(GPIOA->INT & BIT2)  // 按键
    {
        uint8_t push = 0;
        if(ANA->COMPOUT & ANA_STATUS_VDCINDROP)
        {
            if(ANA->COMPOUT & BIT2)//有电池
            {
                for(cnt = 0; cnt< 3; cnt++)
                {
                    if(((GPIOA->STS & BIT2) != 0))
                    {
                        break;
                    }
                }
                if (cnt >= 3) push = 1;
            }
        }
        else
        {
            push = 1;
        }
        if (push) fifoBuf_putByte(&state->irq_fifo, IRQ_PMU);
        PMU->IOAINTSTS = BIT2;
    }
}


static void pulse_pin_write(uint8_t dat)
{
    static const gpio_reg_op_t ops[] = {
        { &GPIOF->OEN, ~BIT1, 0 }, { &GPIOF->IE, ~BIT1, 0 },
        { &GPIOF->ATT, ~BIT1, 0 },
    };
    gpio_apply_ops(ops, 3);
    IO_DAT(GPIOF_DAT, 1) = dat;
}

static void wakeup_pin2_enable(void)
{
    PMU_WakeUpPinConfig(GPIO_Pin_2, IOA_EDGEBOTH);
    PMU_ClearIOAINTStatus(GPIO_Pin_2);
}

static void wakeup_pin8_disable(void)
{
    PMU_WakeUpPinConfig(GPIO_Pin_8, IOA_DISABLE);
}

static void gpio_clock_enable(void)
{
    CLK_AHBPeriphralCmd((CLK_AHBPERIPHRAL_GPIO), ENABLE);
}

void timing_ftr(void *para)
{
      uint8_t dly1,dly2=0;
      stategrid_board_state_t *state = para;

      if (state == NULL) {
          return;
      }

      if(over_Imax == 0x55)
      {
          dly1 = 5;
          dly2 = 16;    //32ms
      }
      else
      {
          dly1 = 10;
          dly2 = 30;
      }
      /******************** 消抖 ********************/
      if(state->wpulse_light_open == 0x5a)
      {
          state->wpulse_light_open_flag = (GPIOA->STS & BIT8)
              ? (uint8_t)(state->wpulse_light_open_flag + 1) : 0;
          if(state->wpulse_light_open_flag >= dly1)//20ms
          {

                state->wpulse_light_open = 0;
                state->wpulse_light_open_flag = 0;
                state->wpulse_light_flag = 0x5A;
                state->wplse_light_width = 0;
                pulse_pin_write(1);
          }
      }

      /******************** 脉宽80ms ********************/
      if(state->wpulse_light_flag == 0x5a)
      {
          state->wplse_light_width++;
          if(state->wplse_light_width > dly2)
          {
               pulse_pin_write(0);
               state->wplse_light_width = 0;
               state->wpulse_light_flag = 0;
               Energy_Pluse_Add(state);
               TMR_INTConfig(TMR3, DISABLE);  //Enable Timer0 interrupt
               TMR_Cmd(TMR3, DISABLE);  //Enable Timer0
          }
/*          else
          {
              GPIOF->OEN &=~BIT1;
              GPIOF->IE &=~BIT1;
              GPIOF->ATT &=~BIT1; 
              IO_DAT( GPIOF_DAT, 1) = 1;
          }*/
      }

}

static void irq_fifo_push(void *instance, uint8_t irq)
{
    stategrid_board_state_t *state = stategrid_context_board(instance);

    if (state != NULL) {
        fifoBuf_putByte(&state->irq_fifo, irq);
    }
}

void rs485_receive_timeout(void *CallBackPara)
{
    irq_fifo_push(CallBackPara, IRQ_RS485_RX_TM_OUT);
}

void plc_receive_timeout(void *CallBackPara)
{
    irq_fifo_push(CallBackPara, IRQ_PLC_RX_TM_OUT);
}

void ir_receive_timeout(void *CallBackPara)
{
    irq_fifo_push(CallBackPara, IRQ_IR_RX_TM_OUT);
}

const uint32_t baud_table[11]={300,600,1200,2400,4800,7200,9600,19200,38400,57600,115200};

static __attribute__((noinline)) uint32_t baud_for(uint32_t baud, uint8_t code)
{
    return code < 11u ? baud_table[code] : baud;
}

void baud_update(void *CallBackSendPara)
{
    static const struct { uint8_t mask; uint16_t field; uint8_t uart; } k[] = {
        { 0x01, nd_mbase_offset_Baut_rs485(), 0 },
        { 0x02, nd_mbase_offset_Baut_plc(), 4 },
        { 0x06, nd_mbase_offset_Baut_plc_neg(), 4 },
    };
    uint32_t baud = 115200;
    stategrid_context_t * instance = (stategrid_context_t *)CallBackSendPara;
    struct mbase_control_block_t* m = instance->mbase;
    uint8_t chg = nd_mbase_baud_chg(m);
    for (uint8_t i = 0; i < 3u; i++) {
        if (chg & k[i].mask) {
            baud = baud_for(baud, *((uint8_t *)m + k[i].field));
            mcu_uart_set_baud(baud, k[i].uart);
        }
    }
    nd_mbase_baud_chg(m) = 0;
}

void rs485_send_timeout(void *CallBackSendPara)
{
    nd_uart_rs485_receiver_enable();
    //这里是发送结束最后一个字节后调用的函数，可以在这里判断是否有波特率修改，并调用修改波特率函数，注意该函数是在中断调用，因此要简洁
    baud_update(CallBackSendPara);
}



typedef struct {
    const void *uart_cfg;
    uint8_t uart_index;
    void (*rx)(void *);
    void (*tx)(void *);
} chl_cfg_t;

static const chl_cfg_t chl_cfg[3] = {
    { &Uart_InitType_485, ND_UART_RS4851, rs485_receive_timeout, rs485_send_timeout },
    { &Uart_InitType_module, ND_UART_MODULE, plc_receive_timeout, baud_update },
    { &Uart_InitType_ir, ND_UART_IR, ir_receive_timeout, baud_update },
};

void communication_chlx_init(struct fifo_t* txfifo , struct fifo_t* rxfifo , uint8_t chl_type , stategrid_context_t * p_instance)
{
    struct uart_chl_init_t chl_init;

    if (chl_type < 3u) {
        chl_init.uart_cfg = chl_cfg[chl_type].uart_cfg;
        chl_init.mcu_uart_index = chl_cfg[chl_type].uart_index;
        chl_init.CallBackReceiveTimeOut = chl_cfg[chl_type].rx;
        chl_init.CallBackSendTimeOut = chl_cfg[chl_type].tx;
    }
    chl_init.CallBackPara = p_instance;
    chl_init.tx_fifo = txfifo;
    chl_init.rx_fifo = rxfifo;
    chl_init.chl_type = chl_type;
    uart_chl_initialize(p_instance->board, &chl_init);
}
void board_irq_bind(stategrid_board_state_t *state)
{
    static const struct { uint8_t irq; void (*fn)(void *); } k[] = {
        { IRQ_RTC, RTC_Second }, { IRQ_PMU, IO_Interrupt },
        { IRQ_TMR3, timing_ftr },
    };
    if (state == NULL) {
        return;
    }
    fifoBuf_init(&state->irq_fifo, state->irq_fifo_buf, 32);
    for (uint8_t i = 0; i < 3u; i++) {
        struct isr_reg_ctx_t reg;
        reg.IsrFunctionRegister = k[i].fn;
        reg.para = state;
        Isr_handle_regsit(&reg, k[i].irq);
    }
    __enable_irq();
}

void irq_transform_to_instance(stategrid_context_t * instance)
{
    uint8_t fifo_irq = 0;
    stategrid_context_t *ctx = ((stategrid_context_t *)instance);
    struct fifo_t *irq_fifo = &ctx->board->irq_fifo;

#ifdef DEBUG
    if(fifoBuf_getUsed(irq_fifo) >0)
#else
    while(fifoBuf_getUsed(irq_fifo) >0)
#endif
    {
       fifo_irq = (uint8_t)fifoBuf_getByte(irq_fifo);
       struct fifo_t *dst;
       uint8_t out_irq;
       switch(fifo_irq)
       {
           case IRQ_RTC:
                dst = &ctx->pipe_rtc; out_irq = IRQ_RTC;
                break;
           case IRQ_PMU:
                dst = &ctx->pipe_key; out_irq = IRQ_PMU;
                break;
           case IRQ_RS485_RX_TM_OUT:
                dst = &ctx->pipe_uart[UART_RS4851_CHL]; out_irq = IRQ_UART_RX_TM_OUT;
                break;
           case IRQ_PLC_RX_TM_OUT:
                dst = &ctx->pipe_uart[UART_MODULE_CHL]; out_irq = IRQ_UART_RX_TM_OUT;
                break;
           case IRQ_IR_RX_TM_OUT:
                dst = &ctx->pipe_uart[UART_IR_CHL]; out_irq = IRQ_UART_RX_TM_OUT;
                break;
           default:
                continue;
       }
       fifoBuf_putByte(dst, out_irq);
    }
}

void IOStateCheckInit(stategrid_board_state_t *state);


__attribute__((noinline)) static void clock_pll_config(uint8_t with_rtc)
{
    CLK_InitTypeDef CLK_Struct;

    CLK_Struct.ClockType = CLK_TYPE_AHBSRC | CLK_TYPE_PLLL | CLK_TYPE_HCLK | CLK_TYPE_PCLK;
    if (with_rtc) CLK_Struct.ClockType |= CLK_TYPE_RTCCLK;
    CLK_Struct.AHBSource = CLK_AHBSEL_LSPLL;
    CLK_Struct.PLLL.Frequency = CLK_PLLL_26_2144MHz;
    CLK_Struct.PLLL.Source = CLK_PLLLSRC_XTALL;
    CLK_Struct.PLLL.State = CLK_PLLL_ON;
    CLK_Struct.HCLK.Divider = 1;
    CLK_Struct.PCLK.Divider = 1;
    if (with_rtc) {
        CLK_Struct.RTCCLK.Source = 0;
        CLK_Struct.RTCCLK.Divider = 0;
    }
    CLK_ClockConfig(&CLK_Struct);
}

void mcu_main_frequency_mode(uint8_t clk_mode)
{
    if (clk_mode)
    {
        clock_pll_config(1);
        uint32_t Periphral = CLK_APBPERIPHRAL_PMU | CLK_APBPERIPHRAL_RTC | CLK_APBPERIPHRAL_ANA
            | CLK_APBPERIPHRAL_TIMER | CLK_APBPERIPHRAL_UART3
            | CLK_APBPERIPHRAL_UART4 | CLK_APBPERIPHRAL_UART5
            | CLK_APBPERIPHRAL_UART0;
        CLK_AHBPeriphralCmd((CLK_AHBPERIPHRAL_LCD | CLK_AHBPERIPHRAL_GPIO), ENABLE);
        CLK_APBPeriphralCmd(Periphral, ENABLE);
    }
}

void dev_init(stategrid_context_t * instance, uint8_t power_mode)
{
    mcu_main_power_on_config(power_mode);
    
    //ndv_timer_init(&ndv_time_link_instance);
	
    IOStateCheckInit(instance->board);
    
    (void)board_eeprom(instance->board);

    nd_board_key_input_enable();

    (void)board_flash(instance->board);

    rn8209_target_power(instance, power_mode == AC_POWER_ON);
    
    esam_698_init(instance, power_mode);
}

void report_port_open(stategrid_context_t * instance)
{
    struct mbase_control_block_t* mbase_cb = ((stategrid_context_t *)instance)->mbase;
    uint8_t code;

    clock_pll_config(0);
    CLK_AHBPeriphralCmd(( CLK_AHBPERIPHRAL_GPIO), ENABLE);
    CLK_APBPeriphralCmd(CLK_APBPERIPHRAL_UART4, ENABLE);

    static const gpio_reg_op_t ops[] = {
        { &GPIOB->ATT, ~0u, BIT0 | BIT6 },
    };
    gpio_apply_ops(ops, 1);
    cm0_systick_init(1);
    uart_chl_open(instance->board, UART_MODULE_CHL);

    code = nd_mbase_Baut_plc_neg(mbase_cb);
    uint32_t baud = baud_table[DEF_BAUT_PLC];
    if (code > 10) {
        code = nd_mbase_Baut_plc(mbase_cb);
    }
    mcu_uart_set_baud(baud_for(baud, code), 4);
}

//关闭用电大户外设的电源，比如背光，LED，串口，高速定时器，tick
static __attribute__((noinline)) void board_tick_io_off(void)
{
    static TMR_TypeDef *const k_tmrs[] = { TMR0, TMR3 };
    static UART_TypeDef *const k_uarts[] = { UART0, UART3, UART4, UART5 };
    cm0_systick_init(0);
    MISC_IRCmd(MISC_IREN_TX5, DISABLE);
    for (uint8_t i = 0; i < 2u; i++) TMR_INTConfig(k_tmrs[i], DISABLE);
    for (uint8_t i = 0; i < 2u; i++) TMR_Cmd(k_tmrs[i], DISABLE);
    for (uint8_t i = 0; i < 4u; i++) {
        UART_INTConfig(k_uarts[i], UART_INT_RX | UART_INT_TXDONE, DISABLE);
    }
}

static __attribute__((noinline)) void lcd_blank_off(void)
 {
    static const gpio_reg_op_t ops[] = {
        { &LCD->CTRL, ~0u, LCD_CTRL_EN }, { &MISC2->HCLKEN, ~0u, BIT6 },
    };
    gpio_apply_ops(ops, 2);
    memset((uint8_t *)(&LCD->FB[0]), 0,
           sizeof(((LCD_TypeDef *)0)->FB));
    lcd_init(AC_POWER_OFF);
 }

static void wakeup_pin_init(void)
 {
    static const gpio_reg_op_t ops[] = {
        { &GPIOA->OEN, ~0u, BIT14 }, { &GPIOA->IE, ~0u, BIT14 },
        { &GPIOA->DAT, ~0u, BIT2 },
    };
    gpio_apply_ops(ops, 3);
    wakeup_pin2_enable();
    PMU_INTConfig(PMU_INT_IOAEN, ENABLE);
    wakeup_pin8_disable();
    CORTEX_SetPriority_ClearPending_EnableIRQ(PMU_IRQn, 0); //优先级高
 }

 static void rtc_comp_init(void)
 {
    RTC_PLLDIVOutputCmd(DISABLE);
    MComp1Init();//电池状态监测初始化   
 }

void device_power_close(stategrid_context_t * instance)
 {
    static const gpio_reg_op_t ops[] = {
        { &GPIOB->OEN, ~0u, GPIO_Pin_All }, { &GPIOB->IE, ~GPIO_Pin_All, 0 },
        { &GPIOD->OEN, ~0u, GPIO_Pin_All }, { &GPIOD->IE, ~GPIO_Pin_All, 0 },
        { &GPIOE->OEN, ~0u, GPIO_Pin_All }, { &GPIOE->IE, ~GPIO_Pin_All, 0 },
        { &GPIOF->OEN, ~0u, GPIO_Pin_All & ~GPIO_Pin_2 },
        { &GPIOF->IE, ~(GPIO_Pin_All & ~GPIO_Pin_2), 0 },
        { &GPIOA->OEN, ~0u, 0xFFFF }, { &GPIOA->IE, ~0xFFFB, 0 },
    };
    wakeup_pin8_disable();
    board_tick_io_off();
    gpio_apply_ops(ops, sizeof(ops) / sizeof(ops[0]));
    wakeup_pin_init();
    lcd_blank_off();
    rtc_comp_init();
 }

//上报完之后调用，关闭除液晶以外的 用电大户外设的电源，比如背光，LED，串口，高速定时器，tick
uint8_t shut_multifunction_pluse(void *ptr)
{
    opreate_second_pluse(3);
    return 0;
}

uint8_t multifunction_port_Init(void)
{
   struct tm_list_init_t tm = {
       .timeout = 8, .tickpara = 0, .tickfunc = shut_multifunction_pluse,
       .tm_id = MULTIFUNCTION_PORT, .stoped = true,
   };
   ndv_timer_create(&ndv_time_link_instance, &tm);
   return true;
}

void rs485_init(stategrid_context_t * instance, void * pipeline)
{
    struct mbase_control_block_t* mbase_cb = ((stategrid_context_t *)instance)->mbase;
    
    uart_chl_open(instance->board, UART_RS4851_CHL);

    mcu_uart_set_baud(baud_for(115200u, nd_mbase_Baut_rs485(mbase_cb)), 0);     //485波特率切换至EEPROM设置要求
    
}

//刷新所有通道   波特率配置
void reset_all_channel_baud(stategrid_context_t * instance)
{
    struct mbase_control_block_t* mbase_cb = ((stategrid_context_t *)instance)->mbase;

    nd_mbase_baud_chg(mbase_cb) = 0xFF; 
    baud_update((void *)instance);
}

//打开串口，高速定时器，tick，初始化IO上电配置
 void device_power_open(stategrid_context_t * instance, void * pipeline)
 {
    uint32_t baud = 115200;
    uint8_t i;
    struct mbase_control_block_t* mbase_cb = ((stategrid_context_t *)instance)->mbase;
    
    mcu_main_frequency_mode(1);
    gpio_configuration_AC();
    
    nd_board_relay_led_set(1);                   //拉闸灯
    lcd_init(AC_POWER_ON);
    AllDisplayLCD(instance, pipeline);
    
    dev_init(instance, AC_POWER_ON);
    
    rs485_init(instance, pipeline);

    static const uint8_t k_uart[] = { UART_IR_CHL, UART_MODULE_CHL };
    for (uint8_t i = 0; i < 2u; i++) uart_chl_open(instance->board, k_uart[i]);

    opreate_second_pluse(1);
    
    nd_mbase_MulPortMode(mbase_cb) = 0;  //上电默认为秒信号

    multifunction_port_Init();
 }

//初始化IO低功耗配置，初始化系统低功耗配置，准备进入sleep模式。
//此处放sleep函数，以及唤醒后的系统基本处理
void cpu_sleep_manage(stategrid_context_t * instance, void * pipeline)
{
    static const PMU_LowPWRTypeDef k_cfg[2] = {
        { PMU_COMP1PWR_ON, PMU_COMP2PWR_OFF, PMU_TADCPWR_OFF, PMU_BGPPWR_OFF,
          PMU_AVCCPWR_ON, PMU_LCDPWER_OFF, PMU_VDCINDET_ENABLE,
          PMU_VDDDET_DISABLE, PMU_AHB_ALL, PMU_APB_ALL },
        { PMU_COMP1PWR_ON, PMU_COMP2PWR_OFF, PMU_TADCPWR_OFF, PMU_BGPPWR_OFF,
          PMU_AVCCPWR_ON, PMU_LCDPWER_ON, PMU_VDCINDET_ENABLE,
          PMU_VDDDET_DISABLE,
          MISC2_HCLKEN_DMA | MISC2_HCLKEN_GPIO | MISC2_HCLKEN_CRYPT,
          PMU_APB_ALL },
    };
    static const gpio_reg_op_t k_mid_ops[] = {
        { &GPIOD->OEN, ~0u, GPIO_Pin_All }, { &GPIOD->IE, ~GPIO_Pin_All, 0 },
        { &GPIOE->OEN, ~0u, GPIO_Pin_All }, { &GPIOE->IE, ~GPIO_Pin_All, 0 },
        { &GPIOF->OEN, ~0u, GPIO_Pin_All & ~GPIO_Pin_2 },
        { &GPIOF->IE, ~(GPIO_Pin_All & ~GPIO_Pin_2), 0 },
        { &GPIOA->OEN, ~0u, 0xFFFF }, { &GPIOA->IE, ~0xFFFB, 0 },
    };
    static const gpio_reg_op_t k_tail_ops[] = {
        { &GPIOA->OEN, ~BIT13, 0 }, { &GPIOA->IE, ~BIT13, 0 }, { &GPIOA->DAT, ~BIT13, 0 },
        { &GPIOB->OEN, ~BIT3, 0 }, { &GPIOB->IE, ~BIT3, 0 }, { &GPIOB->DAT, ~BIT3, 0 },
        { &GPIOF->OEN, ~BIT0, 0 }, { &GPIOF->IE, ~BIT0, 0 }, { &GPIOF->DAT, ~BIT0, 0 },
        { &GPIOE->OEN, ~(BIT4 | BIT8), 0 }, { &GPIOE->IE, ~(BIT4 | BIT8), 0 },
        { &GPIOE->DAT, ~(BIT4 | BIT8), 0 },
    };
    stategrid_context_t *ctx = instance;
    struct mbase_control_block_t* mbase_cb = ctx->mbase;
    (void)pipeline;
    uint8_t awake = (nd_mbase_Key(mbase_cb) & F_KeyAwake) != 0;
    if (!awake)
    {
        board_tick_io_off();
        lcd_blank_off();
        gpio_apply_ops(k_forbid_bc_ops, 4);
        if (ctx->ac_power_off_sec_cnt <= 5)
        {
            gpio_apply_ops(k_eeprom_on_ops, 3);
        }
        gpio_apply_ops(k_mid_ops, 8);
        lcd_port_config(AC_POWER_OFF);
        gpio_apply_ops(k_tail_ops, 12);
        wakeup_pin_init();
    }
    rtc_comp_init();
    WDT_Disable();
    PMU_EnterSleep_LowPower((PMU_LowPWRTypeDef *)&k_cfg[awake ? 1 : 0]);
    gpio_clock_enable();
    gpio_apply_ops(k_eeprom_on_ops, 3);
}

void gpio_configuration_AC(void)
{
    static const gpio_reg_op_t ops[] = {
        { &GPIOC->OEN, ~BIT6, 0 }, { &GPIOC->IE, ~BIT6, 0 },
        { &GPIOC->ATT, ~BIT6, 0 }, { &GPIOC->DAT, ~0u, BIT6 },
        { &GPIOB->OEN, ~BIT8, 0 }, { &GPIOB->IE, ~BIT8, 0 },
        { &GPIOB->ATT, ~BIT8, 0 }, { &GPIOB->DAT, ~BIT8, 0 },
        { &GPIOA->OEN, ~0u, BIT15 | BIT14 }, { &GPIOA->IE, ~0u, BIT15 | BIT14 },
        { &GPIOC->OEN, ~BIT9, 0 }, { &GPIOC->IE, ~BIT9, 0 },
        { &GPIOC->ATT, ~0u, BIT9 | BIT10 }, { &GPIOC->DAT, ~0u, BIT9 },
        { &GPIOC->OEN, ~0u, BIT10 }, { &GPIOC->IE, ~0u, BIT10 },
        { &GPIOF->OEN, ~0u, BIT1 }, { &GPIOF->IE, ~0u, BIT1 },
        { &GPIOF->ATT, ~0u, BIT1 },
        { &GPIOB->ATT, ~0u, BIT0 | BIT6 | BIT9 | BIT10 | BIT11 | BIT12 },
        { &GPIOA->OEN, ~0u, BIT2 }, { &GPIOA->IE, ~0u, BIT2 },
    };
    gpio_apply_ops(ops, sizeof(ops) / sizeof(ops[0]));
    wakeup_pin2_enable();
}

static uint8_t IOState(void *ptr)
{
    stategrid_board_state_t *state = ptr;

    if (state == NULL) {
        return 1;
    }

    if(nd_board_cover_closed())
    {
        if(state->meter_cover_cnt < 50) state->meter_cover_cnt++;
    }
    else if(state->meter_cover_cnt > 0)
    {
        state->meter_cover_cnt--;
    }
/*
    if(POWER_ABNORMAL_GET_DIN() == POWER_ABNORMAL_LEVE)
    {
        if(power_abnormal_cnt < 50)
        {
            power_abnormal_cnt++;
        }
    }
    else
    {
        if(power_abnormal_cnt > 0)
        {
            power_abnormal_cnt--;
        }
    }
*/    
    return 1;
}


void IOStateCheckInit(stategrid_board_state_t *state)
{
   if (state == NULL) {
       return;
   }
   struct tm_list_init_t tm = {
       .timeout = 2, .tickpara = state, .tickfunc = IOState,
       .tm_id = METER_COVER_TM, .stoped = false,
   };
   ndv_timer_create(&ndv_time_link_instance, &tm);
   state->meter_cover_cnt = 0;
}

void IOStateCheck(stategrid_context_t * instance, void * pipeline)
{
    struct mbase_control_block_t* mbase_control_block;
    mbase_control_block = ((stategrid_context_t *)instance)->mbase;
    
    
    nd_board_cover_input_enable();
    uint8_t *cover = &nd_mbase_CoverOpenS_status(mbase_control_block);
    if( instance->ac_power_status == AC_POWER_OFF )
    {
        //开盖
        *cover = nd_board_cover_closed() ? EVENT_RESET : EVENT_SET;
        uint8_t tick = nd_mbase_power_abnormal_tick(mbase_control_block);
        if(tick <= 5)
        {
            static const gpio_reg_op_t ops[] = {
                { &GPIOC->OEN, ~(BIT4 | BIT5 | BIT6), 0 },
                { &GPIOC->IE, ~(BIT4 | BIT5 | BIT6), 0 },
                { &GPIOC->DAT, ~0u, BIT6 },
                { &GPIOC->OEN, ~0u, BIT8 }, { &GPIOC->IE, ~0u, BIT8 },
            };
            tick++;
            nd_mbase_power_abnormal_tick(mbase_control_block) = tick;
            gpio_clock_enable();
            gpio_apply_ops(ops, 5);
            
            //mcu_delay_us(TEST_tmpU32);
            
            if((GPIOC->STS & BIT8) == 0)    //检测到信号
            {
                if(nd_mbase_power_abnormal_tick1(mbase_control_block) < 3)   
                {            
                    nd_mbase_power_abnormal_tick1(mbase_control_block)++;
                    if(nd_mbase_power_abnormal_tick1(mbase_control_block) >= 3)
                    {                   
                        nd_mbase_PowerAbnormalS_status(mbase_control_block) = EVENT_SET;  //电源异常发生
                    }
                }
            }
            else
            {
                nd_mbase_power_abnormal_tick1(mbase_control_block) = 0;
                nd_mbase_PowerAbnormalS_status(mbase_control_block) = EVENT_RESET;
            }
            
            if(tick >= 5)
            {
//                GPIOC->DAT &= ~BIT6;
                gpio_apply_ops(k_forbid_bc_ops + 2, 2);
                CLK_AHBPeriphralCmd((CLK_AHBPERIPHRAL_GPIO), DISABLE);
            }
        }
    }
    else
    {
        uint8_t cover_cnt = instance->board->meter_cover_cnt;
        if (cover_cnt == 0 || cover_cnt == 50)
        {
            *cover = cover_cnt == 0 ? EVENT_SET : EVENT_RESET;
        }
    }
    
}



/*
void main(void)
{    
    mcu_init(__NULL);
    
    dev_init();
        
    
    while(1)
    {
        mcu_clear_watchdog();
        
        if(sec_flag == 0x55)
        {
             Electrical_measurement();
             
             sec_flag = 0;
        }
    }
}
*/
