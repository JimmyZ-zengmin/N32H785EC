/* ESC_IO 移植 · 阶段 1：板级初始化 + ESC 上电，不含 SSC 协议栈
 *
 * 目的：先用官方 bsp_esc 的流程把 ESC/PHY 带起来，验证：
 *   1) PLL1B/6 时钟 + 官方上电顺序下，BWR 仍能写进 0x1000；
 *   2) GCC 工程骨架可直接接入后续 SSC 生成的协议栈。
 *
 * 状态块 0x24010000（SWD 可读）：
 *   st[0] magic 0x45534331 ('ESC1')
 *   st[2] ESC_BSP_ModuleInit 返回值
 *   st[3] DLSTS
 *   st[4] 0x0300 16 位
 *   st[5] 0x030C 8 位
 *   st[6] AL Status
 *   st[15] 心跳
 */
#include "bsp_esc_port.h"

#define REG32(a)    (*(volatile uint32_t *)(a))
#define REG16(a)    (*(volatile uint16_t *)(a))
#define REG8(a)     (*(volatile uint8_t  *)(a))

#define ESC_BASE_ADDR   0x400B0000u
#define ST_ADDR         0x24010000u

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
}

int main(void)
{
    uint32_t i;

    for (i = 0; i < 32u; i++) st[i] = 0u;
    st[0] = 0x45534331u;                     /* "ESC1" */

    ESC_BSP_RCCConfiguration();
    ESC_BSP_PHYInterfaceInit();
    led_init();

    st[2] = ESC_BSP_ModuleInit() ? 1u : 0u;
    st[8] = ESC_EEPROMIsLoaded() ? 1u : 0u;      /* 诊断：EEPROM 是否加载 */
    st[9] = ESC_CONFIG_PHY() ? 1u : 0u;          /* 诊断：PHY 扩展寄存器写是否成功 */

    for (;;)
    {
        st[3] = REG16(ESC_BASE_ADDR + 0x0110u);        /* DLSTS */
        st[4] = REG16(ESC_BASE_ADDR + 0x0300u);        /* IFCV/RXFECV P0 */
        st[5] = REG8 (ESC_BASE_ADDR + 0x030Cu);        /* EPU error */
        st[6] = REG16(ESC_BASE_ADDR + 0x0130u);        /* AL Status */
        st[7] = REG32(ESC_BASE_ADDR + 0x0100u);        /* DLCTRL */
        st[15]++;

        REG32(GPIOB + 0x14u) ^= (1u << 2);             /* PB2 翻转 */
        for (volatile uint32_t d = 0; d < 2000000u; d++) { }
    }
}
