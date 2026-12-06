/**
 * @file my_first_model.c
 * @brief 第三方模型模板 —— 复制这个文件，只改三处
 *
 * 这是"人家要开发自己的内容"的入口：
 *   1. #include 你自己的权重头
 *   2. 改 my_infer() 里的内容
 *   3. 改 FT_MODEL 的三个数字（name/nclass/macs）
 *
 * 运行器、TCM 布局、计数器都不用碰。
 */
#include <stdint.h>
#include "ft_model.h"
#include "ft_layout.h"

/* ---- 改 1：换成你的权重头（由 host/ft_export.py 生成） ---- */
/* #include "my_weights.h" */

#define NB   FT_INPUT_DIM
#define NC   4

/*
 * ---- 改 2：你的推理内容 ----
 * 必须遵守 SPEC.md §3：
 *   - 固定循环上界
 *   - 无 malloc / 无递归
 *   - 权重/激活在 DTCM（用 FT_DTCM）
 *   - 无浮点除法
 *
 * 这个模板故意做成"最小可编译"：直接把输入 128 bin 折成 4 段求和。
 * 它不是有用的分类器，只是让你看到接口长什么样。
 */
static int my_infer(const ft_input_t *in, ft_output_t *out)
{
    for (int c = 0; c < NC; c++) {
        float acc = 0.0f;
        int lo = c * (NB / NC);
        int hi = lo + (NB / NC);
        for (int i = lo; i < hi; i++) {
            acc += in->v[i];
        }
        out->logit[c] = acc;
    }
    return 0;
}

/*
 * ---- 改 3：你的模型元数据 ----
 * macs 填理论值，运行器会拿它和实测周期交叉核对。
 */
const ft_model_t FT_MODEL = {
    .name   = "my_first_model",
    .nclass = NC,
    .macs   = NB,
    .init   = NULL,
    .infer  = my_infer,
};
