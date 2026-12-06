/**
 * @file ft_runtime.h
 * @brief 固定拍运行器 API（固定推理时间框架 v0.1）
 */
#ifndef FT_RUNTIME_H
#define FT_RUNTIME_H

#include <stdint.h>
#include "ft_model.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t cycles_last;    /* 上一拍周期 */
    uint32_t cycles_max;     /* 最大周期 = WCET 实测 */
    uint32_t cycles_min;     /* 最小周期 */
    uint32_t cycles_spread;  /* max - min，必须为 0 或在声明上界内 */
    uint32_t overrun;        /* 超预算次数 */
    uint32_t infer_fail;     /* infer 非 0 次数 */
    uint32_t ticks;          /* 总拍数 */
} ft_stats_t;

/** 一次性初始化：开 FZ、装模型、清零统计 */
void ft_runtime_init(const ft_model_t *model, uint32_t tick_us);

/**
 * 标定 DWT 时钟频率（MHz）。必须按当前时钟树实测填，不能猜。
 * 默认 200 是本板一个实测点；换 PLL/换板后必须重标。
 */
void  ft_runtime_set_dwt_mhz(uint32_t mhz);
uint32_t ft_runtime_get_dwt_mhz(void);

/** 按拍调用一次；不在中断里跑 */
int ft_runtime_step(const ft_input_t *in, ft_output_t *out);

/** 读统计（可随时调用） */
void ft_runtime_stats(ft_stats_t *s);

/** 清统计（换数据集前调用） */
void ft_runtime_stats_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* FT_RUNTIME_H */
