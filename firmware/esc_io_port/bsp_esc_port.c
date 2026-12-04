/* 板级 ESC 初始化 —— 按官方 samples/ESC_IO/src/bsp_esc.c 移植，
 * 引脚表改成开发板001（N32H785XKB7EC + YT8512H x2）的实际网表。
 *
 * 与官方 YT 板的差异：
 *   P0 RXD0/RXD1 = PF8/PF9（官方 PC4/PC5）
 *   P0 RX_DV     = PA0     （官方 PA7）
 *   P0 TXD2      = PB7     （官方 PE3）
 *   MDC/MDIO     = PC7/PF6 （官方 PC1/PA2）
 *   EEPROM       = PE5/PE6 （官方 PE8/PE9）
 *   RESET_OUT    = PD13    （官方 PD1）
 *   P1 全部按本板网表
 */
#include "bsp_esc_port.h"

typedef struct
{
    GPIO_Module *GPIOx;
    uint16_t     Pin;
    uint16_t     Alternate;
    uint32_t     Mode;
    uint32_t     Current;
} ESC_PinType;

static const ESC_PinType escPins[] =
{
    /* ---- P0 / J1 ---- */
    {GPIOA, GPIO_PIN_1,  GPIO_AF10, GPIO_MODE_INPUT, GPIO_HS_IO_DC_2mA},  /* RX_CLK  */
    {GPIOA, GPIO_PIN_0,  GPIO_AF12, GPIO_MODE_INPUT, GPIO_HS_IO_DC_2mA},  /* RX_DV   */
    {GPIOB, GPIO_PIN_10, GPIO_AF12, GPIO_MODE_INPUT, GPIO_DC_2mA},       /* RX_ER   */
    {GPIOF, GPIO_PIN_8,  GPIO_AF11, GPIO_MODE_INPUT, GPIO_HS_IO_DC_2mA},  /* RXD0    */
    {GPIOF, GPIO_PIN_9,  GPIO_AF12, GPIO_MODE_INPUT, GPIO_HS_IO_DC_2mA},  /* RXD1    */
    {GPIOB, GPIO_PIN_0,  GPIO_AF10, GPIO_MODE_INPUT, GPIO_DC_2mA},       /* RXD2    */
    {GPIOB, GPIO_PIN_1,  GPIO_AF11, GPIO_MODE_INPUT, GPIO_DC_2mA},       /* RXD3    */
    {GPIOC, GPIO_PIN_3,  GPIO_AF9,  GPIO_MODE_INPUT, GPIO_HS_IO_DC_2mA},  /* TX_CLK  */
    {GPIOB, GPIO_PIN_11, GPIO_AF9,  GPIO_MODE_AF_PP, GPIO_DC_2mA},       /* TX_EN   */
    {GPIOG, GPIO_PIN_13, GPIO_AF11, GPIO_MODE_AF_PP, GPIO_DC_2mA},       /* TXD0    */
    {GPIOG, GPIO_PIN_14, GPIO_AF12, GPIO_MODE_AF_PP, GPIO_DC_2mA},       /* TXD1    */
    {GPIOB, GPIO_PIN_7,  GPIO_AF13, GPIO_MODE_AF_PP, GPIO_DC_2mA},       /* TXD2    */
    {GPIOE, GPIO_PIN_2,  GPIO_AF8,  GPIO_MODE_AF_PP, GPIO_DC_2mA},       /* TXD3    */

    /* ---- P1 / J2 ---- */
    {GPIOF, GPIO_PIN_4,  GPIO_AF13, GPIO_MODE_INPUT, GPIO_HS_IO_DC_2mA},  /* RX_CLK  */
    {GPIOH, GPIO_PIN_12, GPIO_AF12, GPIO_MODE_INPUT, GPIO_HS_IO_DC_2mA},  /* RX_DV   */
    {GPIOG, GPIO_PIN_6,  GPIO_AF9,  GPIO_MODE_INPUT, GPIO_DC_2mA},       /* RX_ER   */
    {GPIOG, GPIO_PIN_2,  GPIO_AF10, GPIO_MODE_INPUT, GPIO_DC_2mA},       /* RXD0    */
    {GPIOG, GPIO_PIN_3,  GPIO_AF8,  GPIO_MODE_INPUT, GPIO_DC_2mA},       /* RXD1    */
    {GPIOG, GPIO_PIN_4,  GPIO_AF11, GPIO_MODE_INPUT, GPIO_HS_IO_DC_2mA},  /* RXD2    */
    {GPIOG, GPIO_PIN_5,  GPIO_AF12, GPIO_MODE_INPUT, GPIO_HS_IO_DC_2mA},  /* RXD3    */
    {GPIOI, GPIO_PIN_8,  GPIO_AF6,  GPIO_MODE_INPUT, GPIO_HS_IO_DC_2mA},  /* TX_CLK  */
    {GPIOH, GPIO_PIN_13, GPIO_AF9,  GPIO_MODE_AF_PP, GPIO_HS_IO_DC_2mA},  /* TX_EN   */
    {GPIOH, GPIO_PIN_4,  GPIO_AF10, GPIO_MODE_AF_PP, GPIO_DC_2mA},       /* TXD0    */
    {GPIOH, GPIO_PIN_15, GPIO_AF10, GPIO_MODE_AF_PP, GPIO_DC_2mA},       /* TXD1    */
    {GPIOF, GPIO_PIN_14, GPIO_AF10, GPIO_MODE_AF_PP, GPIO_DC_2mA},       /* TXD2    */
    {GPIOF, GPIO_PIN_15, GPIO_AF10, GPIO_MODE_AF_PP, GPIO_DC_2mA},       /* TXD3    */

    /* ---- MDC / MDIO ---- */
    {GPIOC, GPIO_PIN_7,  GPIO_AF12, GPIO_MODE_AF_PP, GPIO_DC_2mA},
    {GPIOF, GPIO_PIN_6,  GPIO_AF12, GPIO_MODE_AF_PP, GPIO_DC_2mA},

    /* ---- EEPROM（ESC 自己的 I2C 主机）---- */
    {GPIOE, GPIO_PIN_5,  GPIO_AF8,  GPIO_MODE_AF_PP, GPIO_DC_2mA},
    {GPIOE, GPIO_PIN_6,  GPIO_AF6,  GPIO_MODE_AF_PP, GPIO_DC_2mA},

    /* ---- PHY 复位输出 ---- */
    {GPIOD, GPIO_PIN_13, GPIO_AF10, GPIO_MODE_AF_PP, GPIO_DC_2mA},
};

static void gpio_clocks_enable(void)
{
    RCC_EnableAHB5PeriphClk1(RCC_AHB5_PERIPHEN_M7_GPIOA | RCC_AHB5_PERIPHEN_M7_GPIOB |
                             RCC_AHB5_PERIPHEN_M7_GPIOC | RCC_AHB5_PERIPHEN_M7_GPIOD |
                             RCC_AHB5_PERIPHEN_M7_GPIOE | RCC_AHB5_PERIPHEN_M7_GPIOF |
                             RCC_AHB5_PERIPHEN_M7_GPIOG | RCC_AHB5_PERIPHEN_M7_GPIOH,
                             ENABLE);
    RCC_EnableAHB5PeriphClk2(RCC_AHB5_PERIPHEN_M7_GPIOI | RCC_AHB5_PERIPHEN_M7_AFIO, ENABLE);
}

void ESC_BSP_PHYInterfaceInit(void)
{
    GPIO_InitType gpio;
    uint32_t i;

    gpio_clocks_enable();
    GPIO_InitStruct(&gpio);
    for (i = 0; i < sizeof(escPins) / sizeof(escPins[0]); i++)
    {
        gpio.Pin            = escPins[i].Pin;
        gpio.GPIO_Mode      = escPins[i].Mode;
        gpio.GPIO_Current   = escPins[i].Current;
        gpio.GPIO_Alternate = escPins[i].Alternate;
        GPIO_InitPeripheral(escPins[i].GPIOx, &gpio);
    }

    /* ★ 本板 PD13 有 R56 10k 下拉。若把它交给 ESC_RESET_OUT 并在初始化后
       "DISABLE"，引脚变高阻，被下拉成低 —— 对 PHY 的 RESET_N 就是复位有效，
       帧根本进不来（0x0300=0，0x1000 不变）。这里改用 GPIO 推挽拉高，
       与 ecatslave 的做法一致。官方板是上拉，所以没有这个问题。 */
    gpio.Pin          = GPIO_PIN_13;
    gpio.GPIO_Mode    = GPIO_MODE_OUTPUT_PP;
    gpio.GPIO_Pull    = GPIO_NO_PULL;
    gpio.GPIO_Current = GPIO_DC_2mA;
    GPIO_InitPeripheral(GPIOD, &gpio);
    GPIO_SetBits(GPIOD, GPIO_PIN_13);
}

void ESC_BSP_RCCConfiguration(void)
{
    RCC_EnableAHB5PeriphClk2(RCC_AHB5_PERIPHEN_PWR, ENABLE);
    PWR_MoudlePowerEnable(ESC_PWRCTRL, ENABLE);
    RCC_EnableAHB9PeriphClk1(RCC_AHB9_PERIPHEN_M7_ESC, ENABLE);
    RCC_EnableAHB9PeriphReset1(RCC_AHB9_PERIPHRST_ESC);

    /* ESC 内核时钟 = PLL1B = PLL1/6 = 100 MHz（官方要求） */
    RCC_ConfigPLL1BDivider(RCC_PLLB_DIV6);
    RCC_ConfigETHERCATKerClk(RCC_ESCKERCLK_SRC_PLL1B, RCC_ESCKERCLK_SYSBUSDIV1);
}

bool ESC_BSP_ModuleInit(void)
{
    bool ret = false;

    ESC_SetResetOutSource(ESC_RESET_OUT_SRC_SET_REGISTER);
    ESC_SetPolarityResetOut(ESC_SIGNAL_POL_LOW);
    ESC_ResetOutSignalCmd(ENABLE);
    ESC_SetEEPROMSize(ESC_EEPROM_SIZE_32K_4M);
    ESC_SetPHYOffsetAddr(ESC_PHY_OFFSET_ADDR);
    ESC_SetPolarityPHYLink0(ESC_PHY0_LINK_POL);
    ESC_SetPolarityPHYLink1(ESC_PHY1_LINK_POL);
    ESC_SetTxClkShiftPort0(ESC_TX_CLK_SHIFT_DELAY_0NS);
    ESC_SetTxClkShiftPort1(ESC_TX_CLK_SHIFT_DELAY_0NS);
    ESC_ResetOutSignalCmd(DISABLE);
    ESC_ClearWrapperInterruptStatus();
    ESC_ReleaseReset();

    if (ESC_EEPROMIsLoaded())
    {
        /* PHY 复位释放后等 100 ms 再走 MDIO */
        for (volatile uint32_t i = 0; i < 2000000u; i++) { }
        ret = ESC_CONFIG_PHY();
    }
    return ret;
}
