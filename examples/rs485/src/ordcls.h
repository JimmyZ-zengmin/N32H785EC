#ifndef N32H785_ORDCLS_H
#define N32H785_ORDCLS_H

#include "nn_order_cls_weights.h"

/* 理论 MAC 数：128*8*9 + 64*16*8*9 + 16*4 = 9216 + 73728 + 64 */
#define OCLS_MACS  83008

/** 单次推理。x = 128 维 log 幅度谱，logit = 4 类打分 */
int ocls_run(const float *x, float *logit);

/** 一次性初始化：开 FPSCR.FZ（flush-to-zero），消掉非规格化数的周期抖动 */
void ocls_init(void);

/** 返回 argmax 类别 */
int ocls_run_label(const float *x);

/** 自检：与 Python 落盘 logits 比对，返回最大绝对误差（ppm 整数） */
int ocls_selftest(int *pred);

#endif
