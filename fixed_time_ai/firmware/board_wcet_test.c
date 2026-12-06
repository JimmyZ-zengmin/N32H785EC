/**
 * @file board_wcet_test.c
 * @brief fixed_time_ai 板上 WCET 测试固件（最小裸机）
 *
 * 跑固定拍推理 N 次，用 DWT 记周期，统计 min/max/spread/overrun，
 * 结果写状态块 0x24010000，调试器只读即可取回。
 *
 * 状态块布局：
 *   +0  magic    0x46543157 ("FT1W")
 *   +4  version  1
 *   +6  hb       心跳（每拍 +1）
 *   +8  cycles_last
 *   +12 cycles_min
 *   +16 cycles_max
 *   +20 cycles_spread
 *   +24 overrun
 *   +28 infer_fail
 *   +32 ticks
 *   +36 dwt_mhz（标定值）
 *   +40 budget_cycles
 *   +44 hb_before / +48 hb_after（外部看增长）
 */
#include <stdint.h>
#include "ft_model.h"
#include "ft_runtime.h"
#include "ft_layout.h"

#define REG32(a)      (*(volatile uint32_t *)(a))
#define STATUS_ADDR   0x24010000UL
#define N_TICKS       4096u

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t hb;
    uint32_t cycles_last;
    uint32_t cycles_min;
    uint32_t cycles_max;
    uint32_t cycles_spread;
    uint32_t overrun;
    uint32_t infer_fail;
    uint32_t ticks;
    uint32_t dwt_mhz;
    uint32_t budget;
    uint32_t hb_before;
    uint32_t hb_after;
} wcet_status_t;

static volatile wcet_status_t *const st = (volatile wcet_status_t *)STATUS_ADDR;

/* 示例输入：128 维，固定模式，保证每次一样 */
static FT_DTCM float s_in[FT_INPUT_DIM];
static FT_DTCM ft_output_t s_out;

/* 第三方模板模型（examples/my_first_model.c 的逻辑，内嵌以便单文件编译） */
static int demo_infer(const ft_input_t *in, ft_output_t *out)
{
    const int NC = 4;
    const int W = FT_INPUT_DIM / NC;
    for (int c = 0; c < NC; c++) {
        float acc = 0.0f;
        int lo = c * W;
        int hi = lo + W;
        for (int i = lo; i < hi; i++) {
            acc += in->v[i];
        }
        out->logit[c] = acc;
    }
    return 0;
}

static const ft_model_t FT_DEMO = {
    .name = "demo_binsum",
    .nclass = 4,
    .macs = FT_INPUT_DIM,
    .init = 0,
    .infer = demo_infer,
};

int main(void)
{
    ft_stats_t s;

    st->magic = 0x46543157u;
    st->version = 1u;
    st->hb = 0u;

    ft_tcm_ensure(FT_TCM_512K_512K);

    for (int i = 0; i < FT_INPUT_DIM; i++) {
        s_in[i] = (float)((i % 7) + 1) * 0.01f;
    }

    /* 默认 200 MHz；板测时用已知延时标定后可覆盖 */
    ft_runtime_set_dwt_mhz(200u);
    ft_runtime_init(&FT_DEMO, 1000u);

    st->hb_before = st->hb;
    for (uint32_t i = 0; i < N_TICKS; i++) {
        ft_input_t in;
        for (int k = 0; k < FT_INPUT_DIM; k++) in.v[k] = s_in[k];
        ft_runtime_step(&in, &s_out);
        st->hb++;
    }
    st->hb_after = st->hb;

    ft_runtime_stats(&s);
    st->cycles_last = s.cycles_last;
    st->cycles_min = s.cycles_min;
    st->cycles_max = s.cycles_max;
    st->cycles_spread = s.cycles_spread;
    st->overrun = s.overrun;
    st->infer_fail = s.infer_fail;
    st->ticks = s.ticks;
    st->dwt_mhz = ft_runtime_get_dwt_mhz();

    for (;;) { st->hb++; }
}
