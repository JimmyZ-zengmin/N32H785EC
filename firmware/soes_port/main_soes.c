/* SOES 从站应用 —— 本板（N32H785EC 片内 ESC + YT8512H x2）
 *
 * 对象字典沿用 SOES rtl_slavedemo：
 *   0x6000 输入：button(BOOL) + encoder(UINT32)
 *   0x7000 输出：LED(BOOL)
 * 状态块 0x24010000：magic / AL status / DLSTS / 计数器 / 心跳
 */
#include "bsp_esc_port.h"
#include "ecat_slv.h"
#include "utypes.h"

#define REG32(a)    (*(volatile uint32_t *)(a))
#define REG16(a)    (*(volatile uint16_t *)(a))
#define REG8(a)     (*(volatile uint8_t  *)(a))

#define ESC_MEM     0x400B0000u
#define ST_ADDR     0x24010000u

/* 对象字典引用的应用变量 */
_Rbuffer Rb;
_Wbuffer Wb;
_Cbuffer Cb;
uint32_t encoder_scale;
uint32_t encoder_scale_mirror;

static volatile uint32_t *const st = (volatile uint32_t *)ST_ADDR;

static void led_init(void)
{
    GPIO_InitType gpio;
    RCC_EnableAHB5PeriphClk1(RCC_AHB5_PERIPHEN_M7_GPIOB, ENABLE);
    GPIO_InitStruct(&gpio);
    gpio.Pin          = GPIO_PIN_2;          /* LED2 绿，低有效 */
    gpio.GPIO_Mode    = GPIO_MODE_OUTPUT_PP;
    gpio.GPIO_Pull    = GPIO_NO_PULL;
    gpio.GPIO_Current = GPIO_DC_2mA;
    GPIO_InitPeripheral(GPIOB, &gpio);
    GPIO_SetBits(GPIOB, GPIO_PIN_2);         /* 灭 */
}

/* 标准远程 IO 语义（SOES demo 原义）：
 *   0x6000 sub1 = button (BOOL)，sub2 = encoder (UINT32)
 *   0x7000 sub1 = LED (BOOL)
 * 不定义私有协议——这样任何标准主站/TwinCAT 都能直接接。
 */
void cb_get_inputs(void)
{
    Rb.button = 0;
    Cb.reset_counter++;
    Rb.encoder = Cb.reset_counter;
}

void cb_set_outputs(void)
{
    if (Wb.LED & 0x01u) GPIO_ResetBits(GPIOB, GPIO_PIN_2);   /* 低有效：亮 */
    else                GPIO_SetBits(GPIOB, GPIO_PIN_2);
}

/* 链路层安全：OP 掉线 / 看门狗超时 → 输出回安全态 */
static void app_safeoutput(void)
{
    GPIO_SetBits(GPIOB, GPIO_PIN_2);          /* LED 灭 */
}

static esc_cfg_t config =
{
    .user_arg = 0,
    .use_interrupt = 0,
    .watchdog_cnt = 1000,
    .skip_default_initialization = false,
    .set_defaults_hook = 0,
    .pre_state_change_hook = 0,
    .post_state_change_hook = 0,
    .application_hook = 0,
    .safeoutput_override = app_safeoutput,
    .pre_object_download_hook = 0,
    .post_object_download_hook = 0,
    .pre_object_upload_hook = 0,
    .post_object_upload_hook = 0,
    .rxpdo_override = 0,
    .txpdo_override = 0,
    .esc_hw_interrupt_enable = 0,
    .esc_hw_interrupt_disable = 0,
    .esc_hw_eep_handler = 0,
    .esc_check_dc_handler = 0,
    .get_device_id = 0,
};

int main(void)
{
    uint32_t i;

    for (i = 0; i < 32u; i++) st[i] = 0u;
    st[0] = 0x534F4553u;                      /* "SOES" */

    /* 板级：PLL1B 时钟 + MII 引脚 + PD13 拉高 + ESC 上电 */
    ESC_BSP_RCCConfiguration();
    ESC_BSP_PHYInterfaceInit();
    (void)ESC_BSP_ModuleInit();
    led_init();

    /* 单从站台架：上电就把 P1 内部环回闭合，保证主站 BRD 检测就有回帧。
       多从站菊花链版本要删掉这一行。 */
    REG32(ESC_MEM + 0x0100u) = 0x0007CC01u;

    ecat_slv_init(&config);

    for (;;)
    {
        ecat_slv();
        /* ★ 必须按周期调用：SOES 的 watchdog_cnt 是按"调用次数"递减的。
           原来裸奔循环几微秒就跑完 1000 次，进 OP 立刻报 0x1B 看门狗。
           这里约 1ms 一次。 */
        for (volatile uint32_t d = 0; d < 200000u; d++) { }
        st[1] = REG16(ESC_MEM + 0x0130u);     /* AL Status */
        st[2] = REG16(ESC_MEM + 0x0110u);     /* DLSTS */
        st[3] = REG16(ESC_MEM + 0x0300u);     /* IFCV */
        st[4] = REG8 (ESC_MEM + 0x030Cu);     /* EPU */
        st[5] = ESCvar.ALstatus;
        st[6] = ESCvar.ALerror;
        st[15]++;
    }
}
