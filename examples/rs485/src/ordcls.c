/**
 * 阶次谱分类器（板上推理）—— conv1d(1->8,k9) -> ReLU -> pool2
 *                              -> conv1d(8->16,k9) -> ReLU -> pool2
 *                              -> globalmax -> FC(16->4)
 *
 * 83,008 MAC。没有数据相关的分支、没有早退、没有可变循环次数 ——
 * 周期数只由循环次数决定，这就是"固定思考时间"的硬件依据。
 *
 * 三处性能决定（都是实测改出来的，不是猜的）：
 *   1) 中间缓冲必须钉 DTCM。放默认 .bss 会落到 AHB SRAM：25.3 周期/MAC。
 *   2) 必须 -mfloat-abi=hard。默认 soft 会把每个 MAC 变成 __aeabi_fmul
 *      + __aeabi_fadd 两次函数调用：105 周期/MAC。
 *   3) 每个输出位置用 4 个独立累加器。单条链时 72 个 FMA 串行等延迟，
 *      拆成 4 条链后 FMA 吞吐才出得来。
 *   4) FPSCR.FZ = 1（flush-to-zero）。非规格化数会让 VFP 走慢路径，
 *      造成随输入变化的周期抖动。
 */
#include <stdint.h>
#include "ordcls.h"

#define NB    OCLS_NBINS      /* 128 */
#define C1    OCLS_C1         /* 8   */
#define C2    OCLS_C2         /* 16  */
#define K     OCLS_K          /* 9   */
#define PAD   (K / 2)         /* 4   */
#define L1    NB              /* conv1 输出长度 128 */
#define L2    (NB / 2)        /* conv2 输入/输出长度 64 */
#define L3    (NB / 4)        /* 全局池化前长度 32 */

#define DTCM __attribute__((section(".dtcm_buf")))

static float s_xp[NB + 2 * PAD]        DTCM;
static float s_h1[C1][L1]              DTCM;
static float s_h2[C2][L2 + 2 * PAD]    DTCM;
static float s_h3[C2][L2]              DTCM;
static float s_g[C2]                   DTCM;

void ocls_init(void)
{
    uint32_t fpscr;
    __asm__ volatile("vmrs %0, fpscr" : "=r"(fpscr));
    fpscr |= (1u << 24);            /* FZ：非规格化结果直接归零 */
    __asm__ volatile("vmsr fpscr, %0" :: "r"(fpscr));
    __asm__ volatile("isb");
}

/* 4 路并行累加：一条权重装载喂 4 个相邻位置，4 条独立依赖链 */
#define STEP4(wv, p, a0, a1, a2, a3) do { \
    const float _w = (wv);                \
    (a0) += _w * (p)[0];                  \
    (a1) += _w * (p)[1];                  \
    (a2) += _w * (p)[2];                  \
    (a3) += _w * (p)[3];                  \
} while (0)

int ocls_run(const float *x, float *logit)
{
    /* ---- 0. 输入 same padding（之后内层再无边界判断） ---- */
    for (int i = 0; i < PAD; i++) {
        s_xp[i] = 0.0f;
        s_xp[NB + PAD + i] = 0.0f;
    }
    for (int i = 0; i < NB; i++) s_xp[PAD + i] = x[i];

    /* ---- 1. conv1d 1->8, k=9   +  ReLU + pool2      9,216 MAC ---- */
    for (int o = 0; o < C1; o++) {
        const float *w = &ocls_w1[o * K];
        const float b = ocls_b1[o];
        for (int l = 0; l < L1; l += 4) {
            const float *p = &s_xp[l];
            float a0 = b, a1 = b, a2 = b, a3 = b;
            STEP4(w[0], p + 0, a0, a1, a2, a3);
            STEP4(w[1], p + 1, a0, a1, a2, a3);
            STEP4(w[2], p + 2, a0, a1, a2, a3);
            STEP4(w[3], p + 3, a0, a1, a2, a3);
            STEP4(w[4], p + 4, a0, a1, a2, a3);
            STEP4(w[5], p + 5, a0, a1, a2, a3);
            STEP4(w[6], p + 6, a0, a1, a2, a3);
            STEP4(w[7], p + 7, a0, a1, a2, a3);
            STEP4(w[8], p + 8, a0, a1, a2, a3);
            s_h1[o][l]     = a0 > 0.0f ? a0 : 0.0f;
            s_h1[o][l + 1] = a1 > 0.0f ? a1 : 0.0f;
            s_h1[o][l + 2] = a2 > 0.0f ? a2 : 0.0f;
            s_h1[o][l + 3] = a3 > 0.0f ? a3 : 0.0f;
        }
        /* pool2 -> 64，并补零供 conv2 使用 */
        for (int i = 0; i < PAD; i++) {
            s_h2[o][i] = 0.0f;
            s_h2[o][L2 + PAD + i] = 0.0f;
        }
        for (int l = 0; l < L2; l++) {
            float u = s_h1[o][2 * l], v = s_h1[o][2 * l + 1];
            s_h2[o][PAD + l] = u > v ? u : v;
        }
    }

    /* ---- 2. conv1d 8->16, k=9  +  ReLU + pool2 + gmax   73,728 MAC ---- */
    for (int o = 0; o < C2; o++) {
        const float *w = &ocls_w2[o * C1 * K];
        const float b = ocls_b2[o];
        for (int l = 0; l < L2; l += 4) {
            float a0 = b, a1 = b, a2 = b, a3 = b;
            for (int c = 0; c < C1; c++) {
                const float *h = &s_h2[c][l];
                const float *wc = &w[c * K];
                STEP4(wc[0], h + 0, a0, a1, a2, a3);
                STEP4(wc[1], h + 1, a0, a1, a2, a3);
                STEP4(wc[2], h + 2, a0, a1, a2, a3);
                STEP4(wc[3], h + 3, a0, a1, a2, a3);
                STEP4(wc[4], h + 4, a0, a1, a2, a3);
                STEP4(wc[5], h + 5, a0, a1, a2, a3);
                STEP4(wc[6], h + 6, a0, a1, a2, a3);
                STEP4(wc[7], h + 7, a0, a1, a2, a3);
                STEP4(wc[8], h + 8, a0, a1, a2, a3);
            }
            s_h3[o][l]     = a0 > 0.0f ? a0 : 0.0f;
            s_h3[o][l + 1] = a1 > 0.0f ? a1 : 0.0f;
            s_h3[o][l + 2] = a2 > 0.0f ? a2 : 0.0f;
            s_h3[o][l + 3] = a3 > 0.0f ? a3 : 0.0f;
        }
        /* 全局 max：先 pool2 再 max，与直接对 64 个值取 max 等价（max 的 max） */
        float g = s_h3[o][0];
        for (int i = 1; i < L2; i++) {
            if (s_h3[o][i] > g) g = s_h3[o][i];
        }
        s_g[o] = g;
    }

    /* ---- 3. FC 16->4                                     64 MAC ---- */
    for (int o = 0; o < OCLS_NCLS; o++) {
        const float *w = &ocls_wf[o * C2];
        float a = ocls_bf[o];
        for (int c = 0; c < C2; c++) a += w[c] * s_g[c];
        logit[o] = a;
    }
    return OCLS_MACS;
}

/** 自检：与 Python 落盘 logits 逐元素比对，返回最大绝对误差（ppm） */
int ocls_selftest(int *pred)
{
    float logit[OCLS_NCLS];
    float worst = 0.0f;
    for (int t = 0; t < OCLS_NCLS; t++) {
        ocls_run(&ocls_test_in[t * NB], logit);
        int best = 0;
        for (int c = 0; c < OCLS_NCLS; c++) {
            float e = logit[c] - ocls_test_out[t * OCLS_NCLS + c];
            if (e < 0.0f) e = -e;
            if (e > worst) worst = e;
            if (logit[c] > logit[best]) best = c;
        }
        if (pred) pred[t] = best;
    }
    return (int)(worst * 1e6f + 0.5f);
}

int ocls_run_label(const float *x)
{
    float logit[OCLS_NCLS];
    ocls_run(x, logit);
    int best = 0;
    for (int c = 1; c < OCLS_NCLS; c++) {
        if (logit[c] > logit[best]) best = c;
    }
    return best;
}
