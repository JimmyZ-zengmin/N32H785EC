/**
 * @file ft_model.h
 * @brief 第三方模型插件接口（固定推理时间框架 v0.1）
 *
 * 第三方只实现这个结构体，不改运行器、不改内存布局、不改计数器。
 * 契约详见 ../SPEC.md §2/§3。
 */
#ifndef FT_MODEL_H
#define FT_MODEL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 输入维度锁定 128（阶次谱 bin 0..127） */
#define FT_INPUT_DIM 128

/** 默认类别数；第三方可改 ft_model_t.nclass */
#define FT_NCLASS_DEFAULT 4

typedef struct {
    float v[FT_INPUT_DIM];
} ft_input_t;

typedef struct {
    float logit[FT_NCLASS_DEFAULT];
    int   label;              /* 由运行器填 argmax，第三方不用写 */
} ft_output_t;

/**
 * 模型插件。第三方提供这个全局常量，运行器按名字找。
 *
 * infer 规则（违反即失去固定时间保证）：
 *   - 无 malloc / 无递归 / 无可变循环上界
 *   - 权重和激活必须在 DTCM（见 ft_layout.h）
 *   - 不做浮点除法（除数为编译期常量除外）
 *   - 返回 0 成功，非 0 计入 infer_fail
 */
typedef struct {
    const char *name;
    int         nclass;       /* <= FT_NCLASS_DEFAULT */
    int         macs;         /* 理论 MAC，用于交叉核对周期数 */
    void      (*init)(void);  /* 可 NULL */
    int       (*infer)(const ft_input_t *in, ft_output_t *out);
} ft_model_t;

#ifdef __cplusplus
}
#endif

#endif /* FT_MODEL_H */
