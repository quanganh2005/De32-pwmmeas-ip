#include <stdio.h>
#include "xparameters.h"
#include "xil_io.h"
#include "xil_printf.h"
#include "xil_exception.h"
#include "xintc.h"
#include "xtmrctr.h"
#include "xgpio.h"
#include "xuartlite_l.h"
#include "sleep.h"

/* =========================================================================
 * 1. DINH NGHIA DIA CHI NGOAI VI & BAN DO 8 THANH GHI PWMMEAS_IP (DE 32)
 * ========================================================================= */
#define PWMMEAS_BASE        XPAR_PWMMEAS_IP_0_S_AXI_BASEADDR
#define INTC_DEVICE_ID      XPAR_INTC_0_DEVICE_ID
#define TMR_DEVICE_ID       XPAR_AXI_TIMER_0_DEVICE_ID

#ifdef XPAR_AXI_GPIO_0_DEVICE_ID
    #define GPIO_DEVICE_ID  XPAR_AXI_GPIO_0_DEVICE_ID
#else
    #define GPIO_DEVICE_ID  XPAR_GPIO_0_DEVICE_ID
#endif

#ifdef XPAR_AXI_UARTLITE_0_BASEADDR
    #define UART_BASEADDR   XPAR_AXI_UARTLITE_0_BASEADDR
#else
    #define UART_BASEADDR   STDOUT_BASEADDRESS
#endif

#ifdef XPAR_MICROBLAZE_0_AXI_INTC_PWMMEAS_IP_0_IRQ_INTR
    #define PWMMEAS_INTR_ID XPAR_MICROBLAZE_0_AXI_INTC_PWMMEAS_IP_0_IRQ_INTR
#elif defined(XPAR_AXI_INTC_0_PWMMEAS_IP_0_IRQ_INTR)
    #define PWMMEAS_INTR_ID XPAR_AXI_INTC_0_PWMMEAS_IP_0_IRQ_INTR
#else
    #define PWMMEAS_INTR_ID 0
#endif

/* Kenh cua axi_gpio_0: Ch1 = led_4bits, Ch2 = push_buttons_4bits */
#define LED_CHANNEL         1
#define BTN_CHANNEL         2

/* Offset 8 thanh ghi AXI4-Lite */
#define REG_CTRL            0x00
#define REG_STATUS          0x04
#define REG_HIGH_CNT        0x08
#define REG_LOW_CNT         0x0C
#define REG_PERIOD_CNT      0x10
#define REG_MEAS_CNT        0x14
#define REG_IP_ID           0x18
#define REG_IRQ_CLR         0x1C

#define CTRL_EN             (1U << 0)
#define CTRL_SOFT_RST       (1U << 1)
#define CTRL_IRQ_EN         (1U << 2)
#define SYS_CLK_HZ          100000000U  /* 100 MHz -> 1 tick = 10 ns */

/* =========================================================================
 * 2. BIEN TOAN CUC & TRANG THAI
 * ========================================================================= */
static XIntc   Intc;
static XTmrCtr TmrPwm;
static XGpio   Gpio;

volatile u32 g_high_cnt   = 0;
volatile u32 g_low_cnt    = 0;
volatile u32 g_period_cnt = 0;
volatile u32 g_meas_cnt   = 0;
volatile u32 g_irq_hits   = 0;
volatile u8  g_new_data   = 0;

static const u32 g_freq_list[4] = { 500U, 1000U, 2000U, 5000U };
static int g_freq_idx  = 1;     /* Mac dinh 1000 Hz */
static int g_duty_pct  = 25;    /* Mac dinh 25% */
static u8  g_auto_mode = 1;     /* Mac dinh bat AUTO xoay vong 3 preset */
static int g_auto_step = 0;

/* =========================================================================
 * 3. TRINH PHUC VU NGAT (ISR) CUA PWMMEAS_IP
 * ========================================================================= */
void PwmMeas_ISR(void *CallbackRef)
{
    g_high_cnt   = Xil_In32(PWMMEAS_BASE + REG_HIGH_CNT);
    g_low_cnt    = Xil_In32(PWMMEAS_BASE + REG_LOW_CNT);
    g_period_cnt = Xil_In32(PWMMEAS_BASE + REG_PERIOD_CNT);
    g_meas_cnt   = Xil_In32(PWMMEAS_BASE + REG_MEAS_CNT);
    g_irq_hits++;
    g_new_data   = 1;

    Xil_Out32(PWMMEAS_BASE + REG_IRQ_CLR, 0x1);
    XIntc_Acknowledge(&Intc, PWMMEAS_INTR_ID);
}

/* =========================================================================
 * 4. HAM KHOI TAO & DIEU KHIEN PHAN CUNG
 * ========================================================================= */
int Init_Interrupt_System(void)
{
    if (XIntc_Initialize(&Intc, INTC_DEVICE_ID) != XST_SUCCESS) return XST_FAILURE;
    if (XIntc_Connect(&Intc, PWMMEAS_INTR_ID, (XInterruptHandler)PwmMeas_ISR, 0) != XST_SUCCESS) return XST_FAILURE;
    if (XIntc_Start(&Intc, XIN_REAL_MODE) != XST_SUCCESS) return XST_FAILURE;
    XIntc_Enable(&Intc, PWMMEAS_INTR_ID);

    Xil_ExceptionInit();
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT,
                                 (Xil_ExceptionHandler)XIntc_InterruptHandler,
                                 &Intc);
    Xil_ExceptionEnable();
    return XST_SUCCESS;
}

int Init_Gpio(void)
{
    if (XGpio_Initialize(&Gpio, GPIO_DEVICE_ID) != XST_SUCCESS) return XST_FAILURE;
    XGpio_SetDataDirection(&Gpio, LED_CHANNEL, 0x0); /* 4 LED Output */
    XGpio_SetDataDirection(&Gpio, BTN_CHANNEL, 0xF); /* 4 BTN Input  */
    XGpio_DiscreteWrite(&Gpio, LED_CHANNEL, 0x0);
    return XST_SUCCESS;
}

void Update_Led_By_Duty(u32 duty_x10, u8 has_signal)
{
    u32 led_val = 0x0;
    if (has_signal) {
        if      (duty_x10 <= 255U) led_val = 0x1; /* 1 LED: <= 25% */
        else if (duty_x10 <= 505U) led_val = 0x3; /* 2 LED: <= 50% */
        else if (duty_x10 <= 755U) led_val = 0x7; /* 3 LED: <= 75% */
        else                       led_val = 0xF; /* 4 LED: >  75% */
    }
    XGpio_DiscreteWrite(&Gpio, LED_CHANNEL, led_val);
}

void Apply_PWM(u32 freq_hz, int duty_pct)
{
    u32 period_ns = 1000000000U / freq_hz;
    u32 high_ns   = (u32)(((u64)period_ns * (u64)duty_pct) / 100ULL);

    XTmrCtr_PwmDisable(&TmrPwm);
    XTmrCtr_PwmConfigure(&TmrPwm, period_ns, high_ns);
    XTmrCtr_PwmEnable(&TmrPwm);

    usleep(10000);
    g_new_data = 0;

    xil_printf("\r\n>>> [PHAT PWM] Freq=%u Hz | Period=%u us | High=%u us (~%d%%) [%s]\r\n",
               freq_hz, period_ns / 1000U, high_ns / 1000U, duty_pct,
               g_auto_mode ? "AUTO" : "MANUAL");
}

void Apply_Preset(int preset_id)
{
    if (preset_id == 0) {
        g_freq_idx = 1; g_duty_pct = 25; /* 1000 Hz, 25% */
    } else if (preset_id == 1) {
        g_freq_idx = 1; g_duty_pct = 50; /* 1000 Hz, 50% */
    } else {
        g_freq_idx = 2; g_duty_pct = 75; /* 2000 Hz, 75% */
    }
    Apply_PWM(g_freq_list[g_freq_idx], g_duty_pct);
}

void Soft_Reset_IP(void)
{
    XIntc_Disable(&Intc, PWMMEAS_INTR_ID);
    Xil_Out32(PWMMEAS_BASE + REG_CTRL, CTRL_SOFT_RST);
    usleep(10);
    g_high_cnt   = 0;
    g_low_cnt    = 0;
    g_period_cnt = 0;
    g_meas_cnt   = 0;
    g_irq_hits   = 0;
    g_new_data   = 0;
    Xil_Out32(PWMMEAS_BASE + REG_CTRL, CTRL_EN | CTRL_IRQ_EN);
    XIntc_Enable(&Intc, PWMMEAS_INTR_ID);
    xil_printf("\r\n>>> [SOFT RESET] Da reset bo dem IP va IRQ ve 0!\r\n");
}

void Dump_All_Registers(void)
{
    u32 r_ctrl   = Xil_In32(PWMMEAS_BASE + REG_CTRL);
    u32 r_stat   = Xil_In32(PWMMEAS_BASE + REG_STATUS);
    u32 r_high   = Xil_In32(PWMMEAS_BASE + REG_HIGH_CNT);
    u32 r_low    = Xil_In32(PWMMEAS_BASE + REG_LOW_CNT);
    u32 r_period = Xil_In32(PWMMEAS_BASE + REG_PERIOD_CNT);
    u32 r_meas   = Xil_In32(PWMMEAS_BASE + REG_MEAS_CNT);
    u32 r_id     = Xil_In32(PWMMEAS_BASE + REG_IP_ID);

    xil_printf("\r\n---------- REGISTER DUMP (Base: 0x%08X) ----------\r\n", PWMMEAS_BASE);
    xil_printf("  0x00 CTRL       = 0x%08X (EN=%u, RST=%u, IRQ_EN=%u)\r\n",
               r_ctrl, r_ctrl & 1U, (r_ctrl >> 1) & 1U, (r_ctrl >> 2) & 1U);
    xil_printf("  0x04 STATUS     = 0x%08X (VALID=%u, IRQ=%u, OVF=%u, LVL=%u)\r\n",
               r_stat, r_stat & 1U, (r_stat >> 1) & 1U, (r_stat >> 2) & 1U, (r_stat >> 3) & 1U);
    xil_printf("  0x08 HIGH_CNT   = 0x%08X (%u ticks)\r\n", r_high, r_high);
    xil_printf("  0x0C LOW_CNT    = 0x%08X (%u ticks)\r\n", r_low, r_low);
    xil_printf("  0x10 PERIOD_CNT = 0x%08X (%u ticks)\r\n", r_period, r_period);
    xil_printf("  0x14 MEAS_CNT   = 0x%08X (%u cycles)\r\n", r_meas, r_meas);
    xil_printf("  0x18 IP_ID      = 0x%08X (\"PW32\")\r\n", r_id);
    xil_printf("  0x1C IRQ_CLR    = [Write-Only]\r\n");
    xil_printf("------------------------------------------------------\r\n");
}

void Print_Measurement(void)
{
    XIntc_Disable(&Intc, PWMMEAS_INTR_ID);
    u8  has_data = g_new_data;
    u32 h_t      = g_high_cnt;
    u32 l_t      = g_low_cnt;
    u32 p_t      = g_period_cnt;
    u32 m_cnt    = g_meas_cnt;
    u32 irqs     = g_irq_hits;
    g_new_data   = 0;
    XIntc_Enable(&Intc, PWMMEAS_INTR_ID);

    if (has_data && p_t > 0) {
        u32 freq     = SYS_CLK_HZ / p_t;
        u32 duty_x10 = (u32)(((u64)h_t * 1000ULL) / p_t);

        Update_Led_By_Duty(duty_x10, 1);

        xil_printf("  Ticks : HIGH=%u | LOW=%u | PERIOD=%u\r\n", h_t, l_t, p_t);
        xil_printf("  Do    : High=%u us | Low=%u us | Period=%u us\r\n",
                   h_t / 100U, l_t / 100U, p_t / 100U);
        xil_printf("  Tinh  : Freq=%u Hz | Duty=%u.%u%% | MEAS=%u | IRQ=%u\r\n",
                   freq, duty_x10 / 10U, duty_x10 % 10U, m_cnt, irqs);
    } else {
        u32 st = Xil_In32(PWMMEAS_BASE + REG_STATUS);
        Update_Led_By_Duty(0, 0);
        xil_printf("  [CANH BAO] Mat xung PWM! STATUS=0x%08X (Kiem tra day JA1<->JA2)\r\n", st);
    }
}

/* =========================================================================
 * 5. CHUONG TRINH CHINH
 * ========================================================================= */
int main(void)
{
    u32 btn_prev   = 0;
    u32 print_tick = 40;
    u32 auto_tick  = 0;

    xil_printf("\r\n=====================================================\r\n");
    xil_printf("   DE 32: PWMMEAS_IP (VHDL AXI4-Lite + BTN/LED/UART) \r\n");
    xil_printf("=====================================================\r\n");
    xil_printf("Base Address : 0x%08X\r\n", PWMMEAS_BASE);
    xil_printf("IP_ID        : 0x%08X (Expected: 0x50573332)\r\n",
               Xil_In32(PWMMEAS_BASE + REG_IP_ID));
    xil_printf("BTN  : BTN0=25%% | BTN1=50%% | BTN2=75%% | BTN3=AUTO\r\n");
    xil_printf("UART : d=Dump 8 thanh ghi | r=Reset IP | f=Doi tan so\r\n");

    if (Init_Gpio() != XST_SUCCESS) {
        xil_printf("ERROR: AXI GPIO init FAILED!\r\n");
        return -1;
    }
    if (XTmrCtr_Initialize(&TmrPwm, TMR_DEVICE_ID) != XST_SUCCESS) {
        xil_printf("ERROR: AXI Timer init FAILED!\r\n");
        return -1;
    }
    if (Init_Interrupt_System() != XST_SUCCESS) {
        xil_printf("ERROR: AXI INTC init FAILED!\r\n");
        return -1;
    }

    /* Reset mem IP roi bat EN + IRQ_EN */
    Xil_Out32(PWMMEAS_BASE + REG_CTRL, CTRL_SOFT_RST);
    usleep(10);
    Xil_Out32(PWMMEAS_BASE + REG_CTRL, CTRL_EN | CTRL_IRQ_EN);

    Apply_Preset(0);

    while (1) {
        /* 1. Quet 4 nut bam tren kit */
        u32 btn_now  = XGpio_DiscreteRead(&Gpio, BTN_CHANNEL) & 0xFU;
        u32 btn_rise = btn_now & (~btn_prev);
        btn_prev     = btn_now;

        if (btn_rise & 0x1U) {
            g_auto_mode = 0; Apply_Preset(0); print_tick = 40;
        } else if (btn_rise & 0x2U) {
            g_auto_mode = 0; Apply_Preset(1); print_tick = 40;
        } else if (btn_rise & 0x4U) {
            g_auto_mode = 0; Apply_Preset(2); print_tick = 40;
        } else if (btn_rise & 0x8U) {
            g_auto_mode = !g_auto_mode;
            auto_tick   = 0;
            xil_printf("\r\n>>> [CHE DO] %s\r\n",
                       g_auto_mode ? "AUTO (tu xoay vong 3s)" : "MANUAL (bam nut)");
        }

        /* 2. Chi giu 3 lenh gon tren Terminal: d, r, f */
        if (!XUartLite_IsReceiveEmpty(UART_BASEADDR)) {
            u8 cmd = XUartLite_RecvByte(UART_BASEADDR);
            if (cmd == 'd' || cmd == 'D') {
                Dump_All_Registers();
            } else if (cmd == 'r' || cmd == 'R') {
                Soft_Reset_IP();
                print_tick = 40;
            } else if (cmd == 'f' || cmd == 'F') {
                g_auto_mode = 0;
                g_freq_idx  = (g_freq_idx + 1) % 4;
                Apply_PWM(g_freq_list[g_freq_idx], g_duty_pct);
                print_tick  = 40;
            }
        }

        /* 3. Quet moi 20ms */
        usleep(20000);
        print_tick++;

        /* In ket qua do & cap nhat LED moi 1 giay */
        if (print_tick >= 50U) {
            print_tick = 0;
            Print_Measurement();
        }

        /* Che do AUTO: moi 3 giay tu doi preset */
        if (g_auto_mode) {
            auto_tick++;
            if (auto_tick >= 150U) {
                auto_tick   = 0;
                g_auto_step = (g_auto_step + 1) % 3;
                Apply_Preset(g_auto_step);
                print_tick  = 40;
            }
        }
    }

    return 0;
}
