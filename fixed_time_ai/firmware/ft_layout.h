/**
 * @file ft_layout.h
 * @brief TCM 配置 + 内存段属性（固定推理时间框架 v0.1）
 *
 * 依据：本板 2026-11-27 实测 TCM 访问周期报告。
 *   DTCM  周期固定   -> 权重 / 激活 / 输入输出
 *   ITCM  数据访问会抖 -> 只放代码
 *   AXI SRAM 固定但慢 4.6x -> DMA 缓冲（TCM 不能被通用 DMA 访问）
 *
 * 复位后 TCM 配置寄存器默认是 0x3F，ITCM/DTCM 实际为 0KB，
 * 访问 0x00000000 / 0x20000000 会 HardFault。必须先配置再复位。
 */
#ifndef FT_LAYOUT_H
#define FT_LAYOUT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* TCM 配置寄存器（写后需复位生效） */
#define FT_TCM_CFG_REG_ADDR   (0x51105280UL)
#define FT_TCM_CFG_RESET_VAL  (0x3FUL)

/** 512K ITCM / 512K DTCM —— 平台推荐值 */
#define FT_TCM_512K_512K      (0x04UL)
/** 256K ITCM / 256K DTCM */
#define FT_TCM_256K_256K      (0x07UL)

/** 段属性：权重 / 激活 / 输入输出缓冲 */
#define FT_DTCM __attribute__((section(".dtcm_buf"), aligned(4)))
/** 段属性：推理代码（只放代码，不放数据） */
#define FT_ITCM __attribute__((section(".itcm_func")))

/**
 * 确保 TCM 配置到位。若当前编码 != target，写寄存器并复位。
 * 必须在 main() 第一行调用。
 *
 * @return 0 配置已就绪；1 已写寄存器，即将复位（不会返回）
 */
static inline int ft_tcm_ensure(uint32_t target)
{
    volatile uint32_t *reg = (volatile uint32_t *)FT_TCM_CFG_REG_ADDR;
    if (*reg == target) {
        return 0;
    }
    *reg = target;
    /* 复位：AIRCR KEY=0x05FA + SYSRESETREQ */
    *(volatile uint32_t *)0xE000ED0CUL = 0x05FA0004UL;
    for (;;) { }
}

#ifdef __cplusplus
}
#endif

#endif /* FT_LAYOUT_H */
