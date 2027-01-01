#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "target.h"
#include "core_cm0.h"
#include "lib_cortex.h"
#include "lib_uart.h"
#include "cpu_surport.h"
#include <string.h>

_Static_assert(offsetof(GPIO_TypeDef, OEN) == offsetof(GPIOA_TypeDef, OEN)
               && offsetof(GPIO_TypeDef, IE) == offsetof(GPIOA_TypeDef, IE)
               && offsetof(GPIO_TypeDef, DAT) == offsetof(GPIOA_TypeDef, DAT),
               "GPIOA register offsets must match GPIO_TypeDef");

/* Local helpers for this SoC file. infra/ must not include components/core;
 * these are the only two utility entry points the register layer used. */
static __attribute__((noinline)) unsigned char soc_bcd_byte(unsigned char bcd)
{
    return (unsigned char)((((bcd >> 4) & 0x0Fu) * 10u) + (bcd & 0x0Fu));
}

static uint8_t soc_mem_compare(const void *first, const void *second,
                               uint16_t length)
{
    const unsigned char *a = first;
    const unsigned char *b = second;

    while (length > 0u) {
        if (*a != *b) {
            return 1u;
        }
        a++;
        b++;
        length--;
    }
    return 0u;
}

#define BCD_BYTE(value) soc_bcd_byte(value)
#define mem_compare(first, second, length) \
    soc_mem_compare((first), (second), (length))
#include "lib_conf.h"



#define WDTPASS_KEY 0xAA5555AA
#define WDTCLR_KEY  0x55AAAA55
#define V85XXP_RTC_BUSY_LOOPS 16384u
#define V85XXP_RTC_READ_LOOPS 255u

/* Products without a temperature ADC caller compile the channel out. */
#ifndef ND_ADC_TEMPERATURE_SUPPORT
#define ND_ADC_TEMPERATURE_SUPPORT 1
#endif


static __attribute__((noinline)) uint32_t get_system_clk(void)
{
    uint32_t temp;

    /* Get PLLL Frequency */
    temp = ANA->REG9 & ANA_REG9_PLLLSEL;

    if (temp < 8)
    {
        temp = 26214400u >> temp;
    }
    else
    {
        temp = 3686400;
    }


    if (!(ANA->REG3 & ANA_REG3_PLLLPDN))
    {
        temp = 32768;// 璋冩暣
    }

    return temp;
}

void cm0_systick_init(uint8_t cmd)
{
    uint32_t cpu_clk;
    
    if(cmd)
    {
        cpu_clk = get_system_clk();
        SysTick->LOAD = cpu_clk / 100 - 1UL;
        SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk;
        NVIC_EnableIRQ( SysTick_IRQn );
    }
    else
    {
        SysTick->CTRL = 0;
        NVIC_DisableIRQ( SysTick_IRQn );
    }
}


void v8500_clock_plll_config(uint32_t plll_freq, uint8_t with_rtc)
{
    uint32_t reg3 = (ana_reg3_tmp & ~(ANA_REG3_BGPPD | ANA_REG3_RCHPD)) | ANA_REG3_PLLLPDN;
    ANA->REG3 = reg3 & ~ANA_REG3_PLLLPDN;
    MISC2->CLKSEL = 0;
    ANA->REGA &= ~BIT6; ANA->REG2 &= ~BIT7;
    ana_reg3_tmp = reg3; ANA->REG3 = reg3;
    ANA->REG9 = (ANA->REG9 & ~ANA_REG9_PLLLSEL) | plll_freq;
    PMU->CONTROL = (PMU->CONTROL & ~PMU_CONTROL_PLLL_SEL) | CLK_PLLLSRC_XTALL;
    if (with_rtc) { PMU->CONTROL &= ~PMU_CONTROL_RTCLK_SEL; RTC_PrescalerConfig(0); }
    while (!(ANA->COMPOUT & ANA_COMPOUT_LOCKL)) {}
    MISC2->CLKSEL = CLK_AHBSEL_LSPLL; MISC2->CLKDIVH = 0; MISC2->CLKDIVP = 0;
}

static void sys_clock_config(uint32_t frequency)
{
    v8500_clock_plll_config(frequency, 1u);
}

static void sysclk_at_3m2768(uint16_t flag)
{
    if (0x5aa5 == flag)
    {
      sys_clock_config(CLK_PLLL_3_2768MHz);
    }
}

void  v85xxp_clear_watchdog(void)
{
  PMU->WDTCLR = WDTCLR_KEY;
}


void MComp1Init(void)
{
    /* Forbidden Comparator1 N input pin, IOE9 */
    /* Direct register config replaces GPIOBToF_Init */
    /* OEN=1, IE=0 (GPIO_Mode_FORBIDDEN) */
    GPIOE->OEN |= GPIO_Pin_9;
    GPIOE->IE &= ~GPIO_Pin_9;


    //    GPIOE->OEN |= 0xFFFF;       	                    
    //	GPIOE->IE &=~0xFFFF;
    ANA->CTRL = (2 << ANA_CTRL_CMP1DEB_Pos) | (3 << ANA_CTRL_COMP1_SEL_Pos);  //3涓猂TCCLK鏃堕挓鍛ㄦ湡娑堟姈  鍙岃竟娌�
    //ANA->REG2  = 1 << ANA_REG2_REFSEL_CMP1_Pos; //姣旇緝鐢靛帇  BGPREF=1.2V

    ANA->REG2 |= 1 << ANA_REG2_CMP1_SEL_Pos;    //comp1_n涓嶳EF

    //ANA->REG3 &= ~ANA_REG3_BGPPD;               //涓婄數BGP
    ANA->REG3 |= ANA_REG3_CMP1PDN;              //寮�鍚疌MP1
    ANA->INTEN |= ANA_INTEN_INTEN2;//寮�鍚痗omp1涓柇

    //    KHandlerTabCfg(ANA_IRQn,ANA_COMP1_Interrupt,2);
}


/*鍏ㄩ�熻繍琛�26M */
void sys_clock_normal(void) 
{
    uint32_t Periphral=0;

    sys_clock_config(CLK_PLLL_26_2144MHz);
    
    Periphral = CLK_APBPERIPHRAL_PMU | CLK_APBPERIPHRAL_RTC | CLK_APBPERIPHRAL_ANA \
                | CLK_APBPERIPHRAL_TIMER | CLK_APBPERIPHRAL_UART3 \
                | CLK_APBPERIPHRAL_UART4 | CLK_APBPERIPHRAL_UART5 \
                | CLK_APBPERIPHRAL_UART0;
    MISC2->HCLKEN |= (CLK_AHBPERIPHRAL_LCD | CLK_AHBPERIPHRAL_GPIO);
    CLK_APBPeriphralCmd(Periphral , ENABLE);
    
    // 鍒濆鍖栦笂鐢垫娴�?
    GPIOE->OEN |= (0x00000001 << 5);// powercheck
    GPIOE->IE  |= (0x00000001 << 5);
}



/* 瀹炴祴璇?0us鍒?0ms璇樊鍦?%浠ュ唴銆侤 147435*/
/* 澶嶄綅杩愯 3685875*/
/* 涓婄數鍏ㄩ�熻繍琛?14743500*/
/* 鍞ら啋杩愯7371750*/
/* 浼戠湢杩愯327687*/
/* 瀹炴祴璇?0us鍒?0ms璇樊鍦?%浠ュ唴銆侤 147435*/
/* Cold-path hardware delay used only by RTC and display initialization; the
 * timer poll below is bounded by `timeout` and always returns. */
uint8_t mcu_delay_us(uint16_t count)
{
    uint32_t timeout = 1u << 20;

    if (count == 0)
    {
        return true;
    }

    MISC2->PCLKEN |= (0x00000001 << 12);

    /* Disable timer */
    TMR1->CTRL = 0x00;
    /* clear interrupt status */
    TMR1->INT = TMR_INT_INT;
    TMR1->RELOAD = 0;
    TMR1->VALUE = count * 40; //寰呰皟鏁?  
    TMR1->CTRL |= TMR_CTRL_EN;

    while (0 == (TMR1->INT & 0x00000001))
    {
        timeout--;
        if (timeout < 1)
        {
            TMR1->CTRL = 0x00;
            return false;
        }
    }

    TMR1->CTRL = 0x00;
    return true;
}

//延时 掉电退出
int mcu_delay_ms_power_down_quit(uint16_t count)
{
    uint16_t i;
    
    for(i = 0; i < count; i++)
    {
        mcu_delay_us(1000);
        
        mcu_clear_watchdog();
        
        if (ANA_GetStatus(ANA_STATUS_VDCINDROP))    
        {
            return -1;
        }
    }
    return 1;
}

static __attribute__((noinline)) void rtc_wait_ready(void)
{
    for (uint32_t spins = 0u; spins < V85XXP_RTC_BUSY_LOOPS; spins++) {
        if ((RTC->CE & RTC_CE_BSY) == 0u) {
            return;
        }
    }
}

static __attribute__((noinline)) void rtc_write_key(uint32_t ce,
                                                   int wait_first)
{
    if (wait_first) {
        rtc_wait_ready();
    }
    RTC->PWD = RTCPWD_KEY;
    RTC->CE = ce;
    mcu_delay_us(500);
    rtc_wait_ready();
}

static void RTCWriteEnable(void)
{
    rtc_write_key(RTCCE_SETKEY, 1);
}

static void RTCWriteDisable(void)
{
    rtc_write_key(RTCCE_CLRKEY, 0);
}



uint8_t init_v85xxp_rtc( uint8_t power_mode )
{
    
    MISC2->PCLKEN |= MISC2_PCLKEN_RTC;
    
    RTCWriteEnable();
    
    mcu_delay_us(500);

    RTC->INTSTS = 0xFF; 
    
    mcu_delay_us(500);

    RTC->WKUSEC = 0;// 配置每秒中断
    RTC->INTEN = BIT0;    
    
    mcu_delay_us(500);

    NVIC_EnableIRQ ( RTC_IRQn );
    

    
    RTCWriteDisable();
    return true;
}


void opreate_second_pluse(uint8_t mode) // 1：秒脉冲，2：多功能口导通，3：多功能口高阻
{
    RTCWriteEnable();
    
    mcu_delay_us(500);
    if ((mode >= 1u) && (mode <= 3u))
    {
        if (mode == 1u)
        {
            RTC_PLLDIVConfig(1);
            RTC->CTL |= RTC_CTL_RTCPLLOE;
            PMU->IOASEL |= BIT3;
        }
        else
        {
            RTC->CTL &= ~RTC_CTL_RTCPLLOE;
            PMU->IOASEL &= ~BIT3;
        }
        GPIOA->OEN &= ~BIT3;
        GPIOA->IE &= ~BIT3;
        if (mode == 2u)
        {
            GPIOA->DAT &= ~BIT3;
        }
        else if (mode == 3u)
        {
            GPIOA->DAT |= BIT3;
        }
    }
    
    RTCWriteDisable();
}



static __attribute__((noinline)) void rtc_read_fields(uint8_t *out)
{
    out[0] = RTC->SEC;
    out[1] = RTC->MIN;
    out[2] = RTC->HOUR;
    out[3] = RTC->DAY;
    out[4] = RTC->MON;
    out[5] = RTC->YEAR;
    out[6] = RTC->WEEK;
}

uint8_t read_mcu_rtc(uint8_t addr, struct tm *time)
{
    uint8_t time_data[7];
    uint8_t time_check[7];
    uint32_t dummy_data = 0;

    /* Wait until the RTC registers be synchronized */
    while (RTC->CE & RTC_CE_BSY) {}
    
    /* Dummy read-operation to RTC->LOAD register */
    dummy_data = RTC->LOAD;
    dummy_data += 1;
    /* Wait until the RTC registers be synchronized */
    while (RTC->CE & RTC_CE_BSY) {}
    
    
    for (uint32_t attempt = 0u; attempt < V85XXP_RTC_READ_LOOPS; attempt++)
    {
        rtc_read_fields(time_data);
        mcu_delay_us(10);
        rtc_read_fields(time_check);

        if (0u == mem_compare(time_data, time_check, 7))
        {
            //memcpy(buf, time_data,7);

            int *fields = &time->tm_sec;
            for (uint32_t i = 0; i < 6; i++)
            {
                fields[i] = BCD_BYTE(time_data[i]);
            }
            time->tm_mon -= 1;
            time->tm_year += 100;
#ifdef __DEBUG_LOG__
            log_set_time(time);
#endif
            return true;
        }
    }
    return false;
}

static void rtc_write_seq(const uint8_t *offsets, const uint8_t *buf,
                          uint8_t count)
{
    RTCWriteEnable();
    for (uint8_t i = 0; i < count; i++)
    {
        *(volatile uint32_t *)((uintptr_t)RTC + offsets[i]) =
            buf[count - 1u - i];
        mcu_delay_us(1000);
    }
    RTCWriteDisable();
}

uint8_t write_mcu_rtc_date(uint8_t addr, uint8_t *buf, uint16_t len)
{
    static const uint8_t offsets[] = {
        (uint8_t)offsetof(RTC_TypeDef, WEEK),
        (uint8_t)offsetof(RTC_TypeDef, YEAR),
        (uint8_t)offsetof(RTC_TypeDef, MON),
        (uint8_t)offsetof(RTC_TypeDef, DAY),
    };

    rtc_write_seq(offsets, buf, 4);
    return true;
}

uint8_t write_mcu_rtc_time(uint8_t addr, uint8_t *buf, uint16_t len)
{
    static const uint8_t offsets[] = {
        (uint8_t)offsetof(RTC_TypeDef, HOUR),
        (uint8_t)offsetof(RTC_TypeDef, MIN),
        (uint8_t)offsetof(RTC_TypeDef, SEC),
    };

    rtc_write_seq(offsets, buf, 3);
    return true;
}

uint8_t write_mcu_rtc(uint8_t addr, uint8_t *buf, uint16_t len)
{
    static const uint8_t offsets[] = {
        (uint8_t)offsetof(RTC_TypeDef, WEEK),
        (uint8_t)offsetof(RTC_TypeDef, YEAR),
        (uint8_t)offsetof(RTC_TypeDef, MON),
        (uint8_t)offsetof(RTC_TypeDef, DAY),
        (uint8_t)offsetof(RTC_TypeDef, HOUR),
        (uint8_t)offsetof(RTC_TypeDef, MIN),
        (uint8_t)offsetof(RTC_TypeDef, SEC),
    };

    rtc_write_seq(offsets, buf, 7);
    return true;
}
/***********************************************************
 * @function_name: v85xxp_init
 * @function_file: cpu.c
 * @鎻忚堪:mcu鍒濆鍖栧嚱鏁�
 *
 * @鍙傛暟:
 * @杩斿洖:
 * @浣滆��:C
 **********************************************************/
void mcu_init(void *init_type)
{
    uint16_t flag = 0x5aa5;
    uint32_t val = 0;

    // 鐪嬮棬鐙楀垵濮嬪寲
    WDT_SetPeriod(WDT_2_SECS);
    WDT_Enable();

    v85xxp_clear_watchdog();
    __disable_irq();

    /**
    澶嶄綅涔嬪悗棣栧厛璁剧疆CMPLVD_EN 銆丷TC_SAR_EN 銆乄DT_EN 銆丩CD_EN銆� GPIO_EN
    */

    MISC2->HCLKEN |= (CLK_AHBPERIPHRAL_LCD | CLK_AHBPERIPHRAL_GPIO);
    CLK_APBPeriphralCmd((CLK_APBPERIPHRAL_PMU | CLK_APBPERIPHRAL_RTC | CLK_APBPERIPHRAL_ANA), ENABLE);

    // 鍒濆鍖栦笂鐢垫娴�?
    GPIOE->OEN |= (0x00000001 << 5);// powercheck
    GPIOE->IE |= (0x00000001 << 5);

    /**
    MCU绗竴娆′笂鐢垫椂锛岄渶瑕佺瓑寰呯害???鐨勮捣闇囨椂闂达紝鎵嶅彲浠ヤ娇鐢≒LL//寰呰皟鏁�
    */
    for (val = 0; val < 20000; val++)
    {
        v85xxp_clear_watchdog();
        __NOP();
    }
    sysclk_at_3m2768(flag);
    
    sys_clock_normal();
    
    v85xxp_clear_watchdog();
    
    //__enable_irq();
    
}



static UART_TypeDef *const UART_list[] =
{
    UART0,
    UART1,
    UART2,
    UART3,
    UART4,
    UART5,
};

const IRQn_Type CODE UART_IRQ[] =
{
    UART0_IRQn,
    UART1_IRQn,
    UART2_IRQn,
    UART3_IRQn,
    UART4_IRQn,
    UART5_IRQn,
};

const uint32_t CODE clock_en[] =
{
    MISC2_PCLKEN_UART0_Msk,
    MISC2_PCLKEN_UART1_Msk,
    MISC2_PCLKEN_UART2_Msk,
    MISC2_PCLKEN_UART3_Msk,
    MISC2_PCLKEN_UART4_Msk,
    MISC2_PCLKEN_UART5_Msk,
};

static __attribute__((noinline)) UART_TypeDef *uart_get(size_t uart_index)
{
    return uart_index < 6 ? UART_list[uart_index] : NULL;
}

uint8_t mcu_uart_init(void* init_config, uint8_t uart_index, uint8_t infrared_enable)
{
    UART_TypeDef* UARTx;
    UART_InitType* InitType = (UART_InitType*)init_config;
    UARTx = uart_get(uart_index);
    if (UARTx == NULL)
    {
        return false;
    }

    MISC2->PCLKEN |= clock_en[uart_index];

    __NOP();
    __NOP();

    UART_DeInit(UARTx);

    UART_Init(UARTx, InitType);

    if (infrared_enable)
    {
        MISC2->PCLKEN |= MISC2_PCLKEN_MISC;

        MISC_IRCmd(MISC_IREN_TX5, ENABLE);

        MISC_IRDutyConfig(344, 344);
    }

    UARTx->CTRL = 0;

    NVIC->ISER[0U] = 1UL << (((uint32_t)UART_IRQ[uart_index]) & 0x1FUL);
    return true;
}

uint8_t mcu_uart_close(uint8_t uart_index)
{
    UART_TypeDef* UARTx = uart_get(uart_index);

    if (UARTx == NULL)
    {
        return false;
    }

    UARTx->CTRL &= ~(UART_CTRL_TXEN | UART_CTRL_RXEN);
    MISC2->PCLKEN &= ~clock_en[uart_index];

    NVIC->ICER[0U] = 1UL << (((uint32_t)UART_IRQ[uart_index]) & 0x1FUL);
    return true;
}

static __attribute__((noinline)) UART_TypeDef *uart_enable_ctrl(
    size_t uart_index, uint8_t ops_enable, int rx)
{
    UART_TypeDef* UARTx = uart_get(uart_index);

    if (UARTx != NULL)
    {
        uint32_t base;
        uint32_t ie;

        if (rx)
        {
            UARTx->INTSTS = UART_INTSTS_RXIF | UART_INTSTS_RXOVIF | UART_INTSTS_RXPEIF;
            base = UART_CTRL_RXEN;
            ie = UART_CTRL_RXIE;
        }
        else
        {
            UARTx->INTSTS = UART_INTSTS_TXDONEIF;
            base = UART_CTRL_TXEN;
            ie = UART_CTRL_TXDONEIE;
        }
        if (ops_enable == 1)
        {
            UARTx->CTRL |= base + ie;
        }
        else if (ops_enable == 2)
        {
            UARTx->CTRL |= base;
        }
        else
        {
            UARTx->CTRL &= ~(base + ie);
        }
        UARTx->STATE = rx ? (BIT1 | BIT3 | BIT4) : (BIT2 | BIT5);
    }
    return UARTx;
}

void mcu_uart_recive_enable(uint8_t ops_enable, size_t uart_index)
{
    UART_TypeDef* UARTx = uart_enable_ctrl(uart_index, ops_enable, 1);
    if (UARTx != NULL)
    {
        (void)UARTx->DATA;  //初始化后取一次数据.
    }
}

int mcu_uart_send_byte(uint8_t send_data, size_t uart_index)
{
    UART_TypeDef* UARTx = uart_get(uart_index);

    if (UARTx != NULL)
    {
        UARTx->DATA = send_data;
        return true;
    }
    
    return false;
}

int mcu_uart_recive_byte(uint8_t* byte , size_t uart_index)
{
    UART_TypeDef* UARTx = uart_get(uart_index);

    if (UARTx != NULL)
    {
        *byte = UARTx->DATA;
        uint32_t state = UARTx->STATE;
        uint32_t flags = state & 0x0000001Au;
        if (flags != 0u)
        {
            UARTx->STATE = state | (flags & (0u - flags));
            return false;
        }
        return true;
    }
    return false;
}

void mcu_uart_send_enable(uint8_t ops_enable, size_t uart_index)
{
    (void)uart_enable_ctrl(uart_index, ops_enable, 0);
}

uint8_t mcu_uart_set_baud(uint32_t baud, uint8_t uart_index)
{
    uint32_t	ClkDiv, pclk;
    UART_TypeDef* UARTx = uart_get(uart_index);

    if (UARTx == NULL)
    {
        return false;
    }

    MISC2->PCLKEN &= ~clock_en[uart_index];

    pclk = get_system_clk();
    ClkDiv = pclk / baud;
    if ((pclk % baud) > (baud / 2))
    {
        ClkDiv++;
    }
    UARTx->BAUDDIV = ClkDiv;

    MISC2->PCLKEN |= clock_en[uart_index];
    return true;
}

static __attribute__((noinline)) int mcu_uart_status(size_t uart_index, uint32_t mask)
{
    if (uart_index >= sizeof(UART_list) / sizeof(UART_list[0])) {
        return false;
    }
    UART_TypeDef *UARTx = UART_list[uart_index];

    if (UARTx->STATE & mask)
    {
        UARTx->INTSTS = mask;
        return true;
    }
    return false;
}

int mcu_uart_get_tx_status(size_t uart_index)
{
    return mcu_uart_status(uart_index, 0x00000020);
}

int mcu_uart_get_rx_status(size_t uart_index)
{
    return mcu_uart_status(uart_index, 0x00000002);
}

uint8_t mcu_spi_bus_init(uint8_t spi_index, uint8_t mode)
{

    MISC2->PCLKEN |= MISC2_PCLKEN_SPI2;

    __NOP();
    __NOP();

    SPI2->CTRL = 0x00;

    mcu_delay_us(10);
    // CS杞欢鎺у埗 /  鍓嶈竟娌垮缓绔嬫暟鎹� / sck绌洪棽鐘舵�佷负楂� / MSB鍏堜紶杈�   / 涓绘満/ apbclk 4鍒嗛
    SPI2->CTRL = BIT10 | BIT5 | BIT4 | BIT0;

    SPI2->MISC_ |= BIT8;

    SPI2->CTRL |= (0x00000001 << 15);

    mcu_delay_us(10);

    return true;
}


static __attribute__((noinline)) uint8_t spi_transfer_byte(uint8_t tx,
                                                            uint8_t *rx,
                                                            uint16_t rx_timeout,
                                                            uint8_t read_always)
{
    uint16_t timeout = 50000;
    uint8_t rxd;

    while ((0 == (SPI2->MISC_ & SPI_MISC_TFE)) && (timeout > 0))
    {
        timeout--;
    }
    SPI2->TXDAT = tx;
    timeout = rx_timeout;
    while ((SPI2->MISC_ & SPI_MISC_BSY_Msk) && (timeout > 0))
    {
        timeout--;
    }
    if (timeout > 0)
    {
        rxd = SPI2->RXDAT;
        if (rx != NULL)
        {
            *rx = rxd;
        }
        return true;
    }
    if (read_always)
    {
        rxd = SPI2->RXDAT;
        rxd -= rxd;
    }
    return false;
}

uint8_t mcu_spi_send_byte(uint8_t byte, uint8_t spi_index)
{
    return spi_transfer_byte(byte, NULL, 60000, 1);
}

uint8_t mcu_spi_recive_byte(uint8_t* byte, uint8_t spi_index)
{
    return spi_transfer_byte(0x00, byte, 50000, 0);
}





static void tmr3_config_2ms(void)
{
    TMR_InitType    TMR_InitStruct;

    TMR_DeInit(TMR3);
    TMR_InitStruct.ClockSource = TMR_CLKSRC_INTERNAL;
    TMR_InitStruct.EXTGT = TMR_EXTGT_DISABLE;
    TMR_InitStruct.Period = 52429;
    TMR_Init(TMR3, &TMR_InitStruct);
}

void mcu_timer_ctrl(uint32_t period_ms, uint8_t index, uint8_t stop_or_start)
{
    if (index == 0)
    {
        MISC2->PCLKEN |= (0x00000001 << 12);

        /* Disable timer */
        TMR0->CTRL = 0x00;
        /* clear interrupt status */
        TMR0->INT = TMR_INT_INT;
        TMR0->RELOAD = 4680;
        TMR0->VALUE = 4680;

        if (stop_or_start)
        {
            TMR0->CTRL |= (TMR_CTRL_EN + TMR_CTRL_INTEN);
            NVIC_EnableIRQ(TMR0_IRQn);
        }
        else
        {
            TMR0->CTRL &= ~(TMR_CTRL_EN + TMR_CTRL_INTEN);

            NVIC_DisableIRQ(TMR0_IRQn);
        }


    }

    if (index == 3)
    {
        tmr3_config_2ms();

        TMR_INTConfig(TMR3, stop_or_start ? ENABLE : DISABLE);
        CORTEX_SetPriority_ClearPending_EnableIRQ(TMR3_IRQn, 2);
        TMR_Cmd(TMR3, stop_or_start ? ENABLE : DISABLE);

    }

}

__attribute__((noinline)) void  mcu_clear_watchdog(void)
{
    PMU->WDTCLR = WDTCLR_KEY;
}





uint8_t poweroff_test = 1;//鏀瑰洖鏉�
uint8_t ac_power_off_monitor(void)
{
    uint8_t i;
#if (PWD_TEST_ON == 1) 
    if (poweroff_test) // 鏀瑰洖鏉�
    {
        return true;
    }
    else
    {
        return false;
    }

    static uint8_t test;
    if (test == 0x5a)
    {
        return false;
    }

    else
    {
        return true;
    }
#endif    
    for(i=0;i<20;i++)
    {
        if (ANA_GetStatus(ANA_STATUS_VDCINDROP) == 0)     //鎺夌數
        {
            return false;
        }
    }
    return true;
}

uint8_t ac_power_on_monitor(void)
{
    uint8_t i;
#if (PWD_TEST_ON == 1) 
    if (poweroff_test) // 鏀瑰洖鏉�
    {
        return false;
    }
    else
    {
        return true;
    }

    static uint8_t test;

    if (test == 0x5a)
    {
        return false;
    }

    else
    {
        return true;
    }
#endif
    for(i=0;i<20;i++)
    {
        if (ANA_GetStatus(ANA_STATUS_VDCINDROP) != 0)
        {
            return false;
        }
    }    
    return true;
}

void fnINTTC3_Init(uint8_t cmd)//2ms
{
        tmr3_config_2ms();
        
        TMR_INTConfig(TMR3, ENABLE);  //Enable Timer0 interrupt
        CORTEX_SetPriority_ClearPending_EnableIRQ(TMR3_IRQn, 2);

        TMR_Cmd(TMR3, ENABLE);  //Enable Timer0
}

void start_emu_signal_pro(void)
{
    PMU_ClearIOAINTStatus(GPIO_Pin_8);
    v8500_ioa_wakeup_cfg(8u, IOA_RISING);
    GPIOA->OEN |=BIT8;
    GPIOA->IE |=BIT8;
//    fnINTTC3_Init(1);
}

static __attribute__((noinline)) void uart_irq_disable_list(
    UART_TypeDef *const *uarts, volatile uint32_t count)
{
    for (uint32_t i = 0; i < count; i++)
    {
        UART_INTConfig(uarts[i], UART_INT_RX | UART_INT_TXDONE, DISABLE);
    }
}

static const GPIO_InitType gpio_forbidden_cfg = {
    .GPIO_Pin = GPIO_Pin_All,
    .GPIO_Mode = GPIO_Mode_FORBIDDEN,
};

static __attribute__((noinline)) void gpio_forbid_list(
    GPIO_TypeDef *const *ports, volatile uint32_t count)
{
    for (uint32_t i = 0; i < count; i++)
    {
        GPIOBToF_Init(ports[i], (GPIO_InitType *)&gpio_forbidden_cfg);
    }
}

static const PMU_LowPWRTypeDef lowpower_sleep_config = {
    .COMP1Power = PMU_COMP1PWR_ON,
    .COMP2Power = PMU_COMP2PWR_OFF,
    .TADCPower = PMU_TADCPWR_OFF,
    .BGPPower = PMU_BGPPWR_OFF,
    .AVCCPower = PMU_AVCCPWR_OFF,
    .LCDPower = PMU_LCDPWER_OFF,
    .VDCINDetector = PMU_VDCINDET_ENABLE,
    .VDDDetector = PMU_VDDDET_DISABLE,
    .AHBPeriphralDisable = PMU_AHB_ALL,
    .APBPeriphralDisable = PMU_APB_ALL,
};

void v8500_enter_sleep_lowpower(uint8_t lcd_on, uint8_t avcc_on)
{
    uint32_t reg3;
    uint32_t sel = MISC2->CLKSEL & MISC2_CLKSEL_CLKSEL;
    uint32_t div = (MISC2->CLKDIVH & MISC2_CLKDIVH_CLKDIVH) + 1u;
    uint32_t khz = 6553u;
    if (sel == MISC2_CLKSEL_CLKSEL_PLLL) {
        khz = 13107u;
    } else if (sel == MISC2_CLKSEL_CLKSEL_RTCCLK) {
        khz = 32u;
    }
    ANA->REGF &= ~ANA_REGF_AVCCO_EN;
    reg3 = ana_reg3_tmp;
    reg3 &= ~(ANA_REG3_ADCPDN | ANA_REG3_CMP1PDN | ANA_REG3_CMP2PDN | ANA_REG3_BGPPD);
    reg3 |= PMU_COMP1PWR_ON | PMU_COMP2PWR_OFF | PMU_BGPPWR_OFF;
    ana_reg3_tmp = reg3;
    ANA->REG3 = reg3;
    while (ANA->ADCCTRL & ANA_ADCCTRL_MTRIG) {}
    ANA->ADCCTRL &= ~(ANA_ADCCTRL_MCH | ANA_ADCCTRL_ACH);
    ANA->REG1 &= ~(ANA_REG1_RESDIV | ANA_REG1_GDE4);
    ANA->REGF = (ANA->REGF & ~ANA_REGF_PDNADT) | PMU_TADCPWR_OFF;
    ANA->REG8 = (ANA->REG8 & ~ANA_REG8_PD_AVCCLDO) | (avcc_on ? PMU_AVCCPWR_ON : PMU_AVCCPWR_OFF);
    LCD->CTRL = (LCD->CTRL & ~LCD_CTRL_EN) | (lcd_on ? PMU_LCDPWER_ON : PMU_LCDPWER_OFF);
    if (!lcd_on) {
        LCD->SEGCTRL0 = 0;
        LCD->SEGCTRL1 = 0;
        LCD->SEGCTRL2 = 0;
    }
    ANA->REGA = (ANA->REGA & ~ANA_REGA_PD_VDCINDET) | PMU_VDCINDET_ENABLE;
    ANA->REG9 = (ANA->REG9 & ~ANA_REG9_PDDET) | PMU_VDDDET_DISABLE;
    MISC2->HCLKEN &= ~((lcd_on ? (MISC2_HCLKEN_DMA | MISC2_HCLKEN_GPIO | MISC2_HCLKEN_CRYPT)
                               : PMU_AHB_ALL) & PMU_AHB_ALL);
    MISC2->PCLKEN &= ~PMU_APB_ALL;
    if (!(ANA->COMPOUT & ANA_COMPOUT_VDCINDROP)) {
        return;
    }
    {
        uint32_t mhz = (khz / div) / 1000u;
        MISC2->FLASHWC = (mhz > 0u) ? (mhz << 8) : 0u;
    }
    ANA->REG7 &= ~BIT5;
    ANA->REGA |= BIT3 | BIT1;
    SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk;
    __WFI();
}

void mcu_enter_lowpower_then_sleep(void)
{
    static UART_TypeDef *const uarts[4] = {UART0, UART3, UART4, UART5};
    static GPIO_TypeDef *const gpios[4] = {GPIOB, GPIOD, GPIOE, GPIOF};

    MISC_IRCmd(MISC_IREN_TX5, DISABLE);
    TMR_INTConfig(TMR0, DISABLE);
    TMR_INTConfig(TMR3, DISABLE);
    TMR_Cmd(TMR0, DISABLE);
    TMR_Cmd(TMR3, DISABLE);
    uart_irq_disable_list(uarts, 4);

    LCD->CTRL |= LCD_CTRL_EN;
    MISC2->HCLKEN |= (uint32_t)BIT6;
    memset((uint8_t*)(&LCD->FB[0]), 0, 20 * sizeof(uint32_t));
    //lcd_init(__NULL, 0);

    /*------------------ Forbidden all GPIOs ------------------*/
    gpio_forbid_list(gpios, 4);


    /*       GPIOA->DAT &= ~(BIT0|BIT1|BIT3|BIT4|BIT5|BIT6|BIT7|
                       BIT8|BIT9|BIT10|BIT11|BIT12|BIT13|BIT14|BIT15);*/
    GPIOA->OEN |= (BIT0 | BIT1 | BIT2 | BIT3 | BIT4 | BIT5 | BIT6 | BIT7 |
        BIT8 | BIT9 | BIT10 | BIT11 | BIT12 | BIT13 | BIT14 | BIT15);
    GPIOA->IE &= ~(BIT0 | BIT1 | BIT3 | BIT4 | BIT5 | BIT6 | BIT7 |
        BIT8 | BIT9 | BIT10 | BIT11 | BIT12 | BIT13 | BIT14 | BIT15);


    GPIOA->OEN |= BIT14;
    GPIOA->IE |= BIT14;
    GPIOA->DAT |= BIT2;
    v8500_ioa_wakeup_cfg(2u, IOA_EDGEBOTH);   //浣胯兘澶栭儴IO鍙ｅ敜閱�
    PMU_ClearIOAINTStatus(GPIO_Pin_2);
    PMU_INTConfig(PMU_INT_IOAEN, ENABLE);
    v8500_ioa_wakeup_cfg(8u, IOA_DISABLE);
    CORTEX_SetPriority_ClearPending_EnableIRQ(PMU_IRQn, 0); //浼樺厛绾ч珮

    /*------------------ Low power configuration ------------------*/
/*        if((Flag.Disp & F_DispOff) == 0)
        {
                LowPower_InitStruct.AHBPeriphralDisable = (MISC2_HCLKEN_DMA     \
                                                        |MISC2_HCLKEN_GPIO    \
                                                        |MISC2_HCLKEN_CRYPT);
                LowPower_InitStruct.LCDPower            = PMU_LCDPWER_ON;
        }
        else*/
    RTC_PLLDIVOutputCmd(DISABLE);
    MComp1Init();//鐢垫睜鐘舵�佺洃娴嬪垵濮嬪寲
    WDT_Disable();
    v8500_enter_sleep_lowpower(0u, 0u);
}


void v85xxp_spi_ctrl(uint8_t ctrl , size_t index)
{
    switch(ctrl)
    {
        case START:
             SPI2->CTRL |= SPI_CTRL_SPIEN;
             GPIOC->OEN &= ~(BIT0 + BIT1 + BIT3);
             GPIOC->IE &= ~(BIT0 + BIT1 + BIT3);
             GPIOC->OEN |= BIT2;
             GPIOC->IE |= BIT2;
              break;
        case STOP:
            SPI2->CTRL &= ~SPI_CTRL_SPIEN;
            GPIOC->OEN &= ~(BIT0 + BIT1 + BIT2 + BIT3);
            GPIOC->IE &= ~(BIT0 + BIT1 + BIT2 + BIT3 );
            GPIOC->DAT &= ~(BIT0 + BIT1 + BIT2 + BIT3);
              break;
        default:
          break;
    }
}


/* lcd io口输出模式配置 */
static __attribute__((noinline)) void lcd_port_oen(GPIO_TypeDef *const *ports,
                                                   const uint32_t *oe_mask,
                                                   int set)
{
    for (uint32_t i = 0; i < 4; i++)
    {
        if (set)
        {
            ports[i]->OEN |= oe_mask[i];
        }
        else
        {
            ports[i]->OEN &= ~oe_mask[i];
        }
    }
}

uint8_t lcd_port_config(uint8_t mode)
{
    static GPIO_TypeDef *const ports[4] = {
        (GPIO_TypeDef *)GPIOD, (GPIO_TypeDef *)GPIOE,
        (GPIO_TypeDef *)GPIOA, (GPIO_TypeDef *)GPIOB,
    };
    static const uint32_t oe_mask[4] = {
        BIT0| BIT1| BIT2| BIT3| BIT4| BIT5| BIT6| BIT7| BIT12| BIT13| BIT14| BIT15,
        BIT0| BIT1| BIT6| BIT7| BIT13| BIT14| BIT15,
        BIT0| BIT1| BIT4| BIT5| BIT6| BIT9| BIT10| BIT11,
        BIT13| BIT14| BIT15,
    };
    static const uint32_t dat_mask[4] = {
        BIT0| BIT1| BIT2| BIT3| BIT4| BIT5| BIT6| BIT7| BIT12| BIT13| BIT14| BIT15,
        BIT0| BIT1| BIT6| BIT13| BIT14| BIT15,
        BIT0| BIT1| BIT4| BIT5| BIT6| BIT9| BIT10| BIT11,
        BIT13| BIT14| BIT15,
    };
    uint32_t i;

    if(mode == AC_POWER_ON)
    {
        lcd_port_oen(ports, oe_mask, 1);
    }
    else if(mode == AC_POWER_OFF)//输出低电平
    {
        lcd_port_oen(ports, oe_mask, 0);
    }
    
    for (i = 0; i < 4; i++)
    {
        ports[i]->IE  &= ~oe_mask[i];//禁止输入
        ports[i]->DAT &= ~dat_mask[i];
    }
    return 0;
}


static const LCD_InitType lcd_init_on = {
    .Type = LCD_TYPE_6COM,
    .Drv = LCD_DRV_150,
    .FRQ = LCD_FRQ_512H,
    .SWPR = 0x00,
    .FBMODE = LCD_FBMODE_BUFA,
    .BKFILL = LCD_BKFILL_0,
};

uint8_t lcd_init(uint8_t power_mode)
{
    LCD_TypeDef *lcd = LCD;
    uint32_t ctrl;

    if (power_mode == AC_POWER_ON) {
        MISC2->HCLKEN |= BIT6;
        lcd_port_config(AC_POWER_ON);
        LCD_Init((LCD_InitType *)&lcd_init_on);
        LCD_BiasModeConfig(LCD_BMODE_DIV4);
        LCD_VoltageConfig(LCD_VOL_INC60MV);
        ctrl = (lcd->CTRL & ~(LCD_CTRL_TYPE | LCD_CTRL_EN)) | LCD_TYPE_6COM;
        lcd->CTRL = ctrl;
        lcd->SEGCTRL0 = (BIT2| BIT3| BIT8| BIT9| BIT10| BIT11 | BIT0 | BIT1);
        lcd->SEGCTRL1 = (BIT29| BIT28| BIT25| BIT24| BIT23| BIT22| BIT21| BIT17| BIT16| BIT15| BIT10| BIT9| BIT8);
        lcd->SEGCTRL2 = (BIT2| BIT3| BIT4| BIT10| BIT11);
        GPIOD->OEN |= 0x3Fu;
        GPIOD->IE  &= ~0x3Fu;
        lcd->CTRL = ctrl | LCD_CTRL_EN;
    } else {
        lcd_port_config(AC_POWER_OFF);
        lcd->CTRL &= ~LCD_CTRL_EN;
        MISC2->HCLKEN &= ~(uint32_t)BIT6;
        ctrl = (lcd->CTRL & ~LCD_CTRL_TYPE) | LCD_TYPE_6COM;
        lcd->CTRL = ctrl | LCD_CTRL_EN;
        lcd->CTRL = ctrl & ~LCD_CTRL_EN;
        lcd->SEGCTRL0 = 0;
        lcd->SEGCTRL1 = 0;
        lcd->SEGCTRL2 = 0;
        GPIOD->DAT &= ~0x3Fu;
        GPIOD->OEN &= ~0x3Fu;
    }
    return true;
}


#define MAX_LCD_BUF  24
#define MCU_BUF_MAX  20
const uint8_t CODE mcu_seg_map [] =
{
   2, 3, 8, 9, 10, 11, 75, 74, 68, 67, 66, 61, 60, 57, 56, 55, 54, 53, 49, 48, 47, 42, 41, 40,
};
uint8_t lcd_mapping(uint32_t addr, uint8_t *buf, uint16_t len)
{
    uint32_t lcd_tmp[MCU_BUF_MAX] = {0x00};
    uint32_t last_word = 0u;

    if (buf == NULL || len == 0u || len > MAX_LCD_BUF
        || addr >= MCU_BUF_MAX || len > MAX_LCD_BUF - addr)
    {
        return false;
    }

    for (uint32_t i = 0; i < len; i++)
    {
        uint32_t pos = mcu_seg_map[i];
        uint32_t word = pos >> 2;
        lcd_tmp[word] |= ((uint32_t)buf[i] << ((pos & 3u) * 8u));
        if (word > last_word) last_word = word;
    }
    if (addr + last_word + 1u > MCU_BUF_MAX)
    {
        return false;
    }

    memcpy((uint8_t*)(&LCD->FB[addr]), (uint8_t *)&lcd_tmp[0],
           (last_word + 1u) * sizeof(uint32_t));

    return true;
}

void mcu_exit_sleep_then_enter_normal(void)
{

}


void mcu_main_power_on_config(uint8_t power_mode)
{
    
    init_v85xxp_rtc(1);
    
    lcd_init(power_mode);
    
    SPI1->CTRL = 0x00;
    
/*    if(power_mode == AC_POWER_ON)
    {
        start_emu_signal_pro();
    }*/
    
    GPIOA->OEN |=BIT2; 
    GPIOA->IE |=BIT2;
    v8500_ioa_wakeup_cfg(2u, IOA_FALLING);   //使能外部IO口唤醒
    PMU_ClearIOAINTStatus(GPIO_Pin_2);
    
    PMU->CONTROL |= PMU_CONTROL_INT_IOA_EN;
    
    NVIC_EnableIRQ(PMU_IRQn);
	
    cm0_systick_init(1);
}

void mcu_main_power_off_config(void)
{
    cm0_systick_init(0);
    
    
}



static void v8500_adc_deinit(void);
uint8_t mcu_adc_start_once(uint8_t chl_type)
{ 

    ADCInitType ADC_InitStruct;

    /* ADC initialization */
    v8500_adc_deinit();
    ADC_InitStruct.TrigMode = ADC_TRIGMODE_MANUAL;
    ADC_InitStruct.ConvMode = ADC_CONVMODE_SINGLECHANNEL;
    ADC_InitStruct.Channel = chl_type;
    ADC_InitStruct.ClockDivider = ADC_CLKDIV_4;
    ADC_InitStruct.ClockSource = ADC_CLKSRC_RCH;
    ADC_Init(&ADC_InitStruct);

    if (chl_type == 2)
    {
        /* Enable division */
        ANA->REG1 |= ADC_BAT_CAPDIV;
    }
#if ND_ADC_TEMPERATURE_SUPPORT
    else if (chl_type == 10)
    {
        /* Configure 1/512 down-sampling rate */
        ADC_CICDownSamRateConfig(ADC_SDRSEL_DIV512);
    }
#endif
    
    /* Enable ADC */
    ADC_Cmd(ENABLE);

    /* Start a manual ADC conversion */
    ADC_StartManual();
    /* Waiting last operation done */
    ADC_WaitForManual();
    
    return true;

}

uint32_t read_mcu_adc_measure_value(uint8_t chl_type , int32_t *adc_measure)
{
    int32_t value = 0;
    int32_t ad = 0;
#if ND_ADC_TEMPERATURE_SUPPORT
    int32_t P0,P1,P2;
    uint32_t retval;
    NVR_RTCINFO RTC_DataStruct;
#endif
    NVR_BATMEARES BAT_OffsetInfo;
    
    ad =  ADC_GetADCConversionValue(chl_type);

    if (chl_type == 2)
    {

        /* Get NVR BAT offset information */
        {
            uint32_t bat_r = 0, bat_c = 0;
            if (NVR_GetBATOffsetRaw(&bat_r, &bat_c))
            {
                return false;
            }
            if (ADC_BAT_CAPDIV & ADC_BAT_CAPDIV)
            {
                int32_t d1 = (int32_t)(((int64_t)ad * 1000 - 49588) >> 10);
                value = (int32_t)(((int64_t)d1 * 5917) >> 12)
                        + (int32_t)bat_c * 10;
            }
        }
        *adc_measure = value;

    }
#if ND_ADC_TEMPERATURE_SUPPORT
    else if(chl_type == 10)
    {

        /* Get RTC Px parameters */
        retval = NVR_GetInfo_LoadRTCData(&RTC_DataStruct);
        if (retval & 0x1U)
        {
            return false;
        }
        else
        {
            P0 = RTC_DataStruct.RTCTempP0;
            P1 = RTC_DataStruct.RTCTempP1;
            P2 = RTC_DataStruct.RTCTempP2;
        }  

        {
            int32_t n = (((P0 * ((ad*ad)>>16)) + P1*ad + P2) >> 8);
            value = (int32_t)(((int64_t)n * 125) / 32);
        }
        *adc_measure = value;
    }
#endif

//    *adc_measure = (uint32_t)value;
    
    /* ADC resource release */
    v8500_adc_deinit();
    
    return true;  
}

#ifndef ASSERT_NDEBUG
void assert_errhandler(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;
    while (1) {
    }
}
#endif

uint32_t v8500_get_pclk_freq(void)
{
    uint32_t hdiv = (MISC2->CLKDIVH & MISC2_CLKDIVH_CLKDIVH) + 1u;
    uint32_t pdiv = (MISC2->CLKDIVP & MISC2_CLKDIVP_CLKDIVP) + 1u;
    return get_system_clk() / (hdiv * pdiv);
}

void v8500_ioa_wakeup_cfg(uint8_t bit, uint8_t event)
{
    uint32_t mask = 1u << bit;
    GPIOA->OEN |= mask;
    GPIOA->IE |= mask;
    if (event == IOA_RISING) {
        GPIOA->DAT &= ~mask;
    } else if (event == IOA_FALLING) {
        GPIOA->DAT |= mask;
    }
    uint32_t wku = (event == IOA_DISABLE) ? 0u
                 : ((event == IOA_EDGEBOTH) ? 3u : 1u);
    uint32_t shift = (uint32_t)bit * 2u;
    PMU->IOAWKUEN = (PMU->IOAWKUEN & ~(3u << shift)) | (wku << shift);
}

static void v8500_adc_deinit(void)
{
    ana_reg3_tmp &= ~ANA_REG3_ADCPDN;
    ANA->REG1 = 0u;
    ANA->INTEN &= ~(ANA_INTEN_INTEN0 | ANA_INTEN_INTEN1);
    ANA->INTSTS = (ANA_INTSTS_INTSTS0 | ANA_INTSTS_INTSTS1);
    while (ANA->ADCCTRL & ANA_ADCCTRL_MTRIG) {}
    ANA->ADCCTRL = 0u;
    ANA->REG3 = ana_reg3_tmp;
}
