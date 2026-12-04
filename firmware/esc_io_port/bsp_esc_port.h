#ifndef __BSP_ESC_PORT_H__
#define __BSP_ESC_PORT_H__

#include "misc.h"
#include "n32h7xx.h"
#include "n32h7xx_rcc.h"
#include "n32h7xx_gpio.h"
#include "n32h7xx_pwr.h"
#include "n32h7x5ec_esc.h"

/* 本板：U5=P0/J1，U6=P1/J2，YT8512H，PHY 地址 2/3 */
#define ESC_PHY_OFFSET_ADDR     ((uint8_t)0x2U)
/* 官方 YT8512H 配置就是 P0=HIGH / P1=LOW；P1 反过来会把未接的 J2 读成 link up */
#define ESC_PHY0_LINK_POL       (ESC_SIGNAL_POL_HIGH)
#define ESC_PHY1_LINK_POL       (ESC_SIGNAL_POL_LOW)

/* YT8512H：官方只写 40C3=0x30（LED1 控制） */
#define ESC_CONFIG_PHY()    (ESC_WritePHYRegister(0U, 0x1EU, 0x40C3U) && \
                             ESC_WritePHYRegister(0U, 0x1FU, 0x30U)   && \
                             ESC_WritePHYRegister(1U, 0x1EU, 0x40C3U) && \
                             ESC_WritePHYRegister(1U, 0x1FU, 0x30U))

void ESC_BSP_PHYInterfaceInit(void);
void ESC_BSP_RCCConfiguration(void);
bool ESC_BSP_ModuleInit(void);

#endif
