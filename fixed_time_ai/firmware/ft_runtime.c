/**
 * @file ft_runtime.c
 * @brief 固定拍运行器实现（固定推理时间框架 v0.1）
 *
 * 设计要点（都来自本板实测约定）：
 *   1. 开 FPSCR.FZ，消掉非规格化数的周期抖动；
 *   2. 循环上界全部编译期常量，无数据相关分支；
 *   3. 计数用 DWT->CYCCNT，计时窗口两头 dsb sy；
 *   4. 不在中断里跑模型；主循环按拍调用。
 */
#include <stdint.h>
#include "ft_runtime.h"
#include "ft_layout.h"

#define DWT_CYCCNT  (*(volatile uint32_t *)0xE0001004UL)
#define DWT_CONTROL (*(volatile uint32_t *)0xE0001000UL)
#define SCB_DEMCR   (*(volatile uint32_t *)0xE000EDFCUL)

static const ft_model_t *s_model;
static uint32_t s_tick_us;
static uint32_t s_dwt_mhz = 200u;   /* 默认本板实测点，必须重新标定 */
static uint32_t s_budget_cycles;
static ft_stats_t s_stats;

void ft_runtime_set_dwt_mhz(uint32_t mhz)
{
    if (mhz > 0u) {
        s_dwt_mhz = mhz;
    }
}

uint32_t ft_runtime_get_dwt_mhz(void)
{
    return s_dwt_mhz;
}

void ft_runtime_init(const ft_model_t *model, uint32_t tick_us)
{
    uint32_t fpscr;

    s_model = model;
    s_tick_us = tick_us ? tick_us : 1000u;

    /* FPSCR.FZ = 1：非规格化结果直接归零，去掉 VFP 慢路径 */
    __asm__ volatile("vmrs %0, fpscr" : "=r"(fpscr));
    fpscr |= (1u << 24);
    __asm__ volatile("vmsr fpscr, %0" :: "r"(fpscr));
    __asm__ volatile("isb");

    /* DWT 周期计数器 */
    SCB_DEMCR |= (1u << 24);
    DWT_CONTROL |= 1u;

    /* 预算：60% 拍长。留 40% 给前处理/通信，不把预算吃满。
     *
     * ★ DWT(CYCCNT) 的时钟频率必须按当前时钟树实测填写，不能猜：
     *   本板不同测试里出现过 SYSBUS≈200 MHz、内核≈360.7 MHz 两组数字，
     *   取错会让预算放大/缩小，判据失真。
     *   第三方换板/换 PLL 配置后必须重新标定：
     *     - 用已知 us 延时读 CYCCNT 差值
     *     - 填 ft_runtime_set_dwt_mhz(实测值)
     * 默认 200 只是本板一个实测点，不是普适常数。 */
    s_budget_cycles = s_tick_us * s_dwt_mhz * 6u / 10u;

    if (model && model->init) {
        model->init();
    }

    ft_runtime_stats_reset();
}

int ft_runtime_step(const ft_input_t *in, ft_output_t *out)
{
    ft_output_t local;
    uint32_t t0, t1, cyc;
    int rc = -1;

    if (!s_model || !in) {
        return -1;
    }
    if (!out) {
        out = &local;
    }

    for (int i = 0; i < FT_NCLASS_DEFAULT; i++) {
        out->logit[i] = 0.0f;
    }
    out->label = -1;

    __asm__ volatile("dsb sy" ::: "memory");
    t0 = DWT_CYCCNT;
    rc = s_model->infer(in, out);
    t1 = DWT_CYCCNT;
    __asm__ volatile("dsb sy" ::: "memory");

    cyc = (uint32_t)(t1 - t0);   /* 无符号减法防溢出 */

    s_stats.cycles_last = cyc;
    if (s_stats.ticks == 0u || cyc > s_stats.cycles_max) {
        s_stats.cycles_max = cyc;
    }
    if (s_stats.ticks == 0u || cyc < s_stats.cycles_min) {
        s_stats.cycles_min = cyc;
    }
    s_stats.cycles_spread = s_stats.cycles_max - s_stats.cycles_min;
    if (cyc > s_budget_cycles) {
        s_stats.overrun++;
    }
    if (rc != 0) {
        s_stats.infer_fail++;
    }

    /* argmax：固定循环，无早退 */
    if (rc == 0) {
        int best = 0;
        float bv = out->logit[0];
        for (int i = 1; i < s_model->nclass && i < FT_NCLASS_DEFAULT; i++) {
            if (out->logit[i] > bv) {
                bv = out->logit[i];
                best = i;
            }
        }
        out->label = best;
    }

    s_stats.ticks++;
    return rc;
}

void ft_runtime_stats(ft_stats_t *s)
{
    if (s) {
        *s = s_stats;
    }
}

void ft_runtime_stats_reset(void)
{
    ft_stats_t zero = {0, 0, UINT32_MAX, 0, 0, 0, 0};
    s_stats = zero;
}
