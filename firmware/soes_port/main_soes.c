/* SOES 从站应用 —— 本板（N32H785EC 片内 ESC + YT8512H x2）
 *
 * 对象字典沿用 SOES rtl_slavedemo：
 *   0x6000 输入：button(BOOL) + encoder(UINT32)
 *   0x7000 输出：LED(BOOL)
 * 状态块 0x24010000：magic / AL status / DLSTS / 计数器 / 心跳
 */
#include "bsp_esc_port.h"
#include "ecat_slv.h"
#include "utypes.h"

#define REG32(a)    (*(volatile uint32_t *)(a))
#define REG16(a)    (*(volatile uint16_t *)(a))
#define REG8(a)     (*(volatile uint8_t  *)(a))

#define ESC_MEM     0x400B0000u
#define ST_ADDR     0x24010000u

/* 对象字典引用的应用变量 */
_Rbuffer Rb;
_Wbuffer Wb;
_Cbuffer Cb;
uint32_t encoder_scale;
uint32_t encoder_scale_mirror;

static volatile uint32_t *const st = (volatile uint32_t *)ST_ADDR;

/* ---- 帧到达间隔测量（主站抖动）----
 * 思路：ecat_slv() 保持 1ms 一次（watchdog_cnt 语义不变），
 * 两次调用之间全速轮询 SM2 的 buffer-full 位，检测到 0->1 边沿说明主站刚写来一帧，
 * 立刻读 ESC 的 System Time(0x0910) 作为到达时刻。间隔由 ESC 自己的 ns 时钟给出，
 * 完全不依赖 PC 的时间基准。
 */
#define JIT_HIST     12u
static uint32_t jit_frames;      /* 累计检测到的边沿数（含伪影） */
static uint32_t jit_valid;       /* 有效帧间隔样本数（>200us） */
static uint32_t jit_min;         /* 最小间隔 ns */
static uint32_t jit_max;         /* 最大间隔 ns */
static uint64_t jit_sum;         /* 间隔累加 ns */
static uint32_t jit_last;        /* 上一帧到达时刻 */
static uint32_t jit_hist[JIT_HIST];
static uint32_t jit_hist_idx;

static void led_init(void)
{
    GPIO_InitType gpio;
    RCC_EnableAHB5PeriphClk1(RCC_AHB5_PERIPHEN_M7_GPIOB, ENABLE);
    GPIO_InitStruct(&gpio);
    gpio.Pin          = GPIO_PIN_2;          /* LED2 绿，低有效 */
    gpio.GPIO_Mode    = GPIO_MODE_OUTPUT_PP;
    gpio.GPIO_Pull    = GPIO_NO_PULL;
    gpio.GPIO_Current = GPIO_DC_2mA;
    GPIO_InitPeripheral(GPIOB, &gpio);
    GPIO_SetBits(GPIOB, GPIO_PIN_2);         /* 灭 */
}

/* 标准远程 IO 语义（SOES demo 原义）：
 *   0x6000 sub1 = button (BOOL)，sub2 = encoder (UINT32)
 *   0x7000 sub1 = LED (BOOL)
 * 不定义私有协议——这样任何标准主站/TwinCAT 都能直接接。
 */
void cb_get_inputs(void)
{
    Rb.button = 0;
    Cb.reset_counter++;
    Rb.encoder = Cb.reset_counter;   /* 标准语义：每帧递增的计数器 */
}

void cb_set_outputs(void)
{
    if (Wb.LED & 0x01u) GPIO_ResetBits(GPIOB, GPIO_PIN_2);   /* 低有效：亮 */
    else                GPIO_SetBits(GPIOB, GPIO_PIN_2);
}

/* 链路层安全：OP 掉线 / 看门狗超时 → 输出回安全态 */
static void app_safeoutput(void)
{
    GPIO_SetBits(GPIOB, GPIO_PIN_2);          /* LED 灭 */
}

static esc_cfg_t config =
{
    .user_arg = 0,
    .use_interrupt = 0,
    /* SOES 的看门狗按"调用次数"递减。主循环 50us 一次，
       故 20000 次 = 1 秒，保持原来的超时语义。 */
    .watchdog_cnt = 20000,
    .skip_default_initialization = false,
    .set_defaults_hook = 0,
    .pre_state_change_hook = 0,
    .post_state_change_hook = 0,
    .application_hook = 0,
    .safeoutput_override = app_safeoutput,
    .pre_object_download_hook = 0,
    .post_object_download_hook = 0,
    .pre_object_upload_hook = 0,
    .post_object_upload_hook = 0,
    .rxpdo_override = 0,
    .txpdo_override = 0,
    .esc_hw_interrupt_enable = 0,
    .esc_hw_interrupt_disable = 0,
    .esc_hw_eep_handler = 0,
    .esc_check_dc_handler = 0,
    .get_device_id = 0,
};

int main(void)
{
    uint32_t i;

    for (i = 0; i < 32u; i++) st[i] = 0u;
    st[0] = 0x534F4553u;                      /* "SOES" */

    jit_min = 0xFFFFFFFFu;                    /* 间隔统计初值 */

    /* 板级：PLL1B 时钟 + MII 引脚 + PD13 拉高 + ESC 上电 */
    ESC_BSP_RCCConfiguration();
    ESC_BSP_PHYInterfaceInit();
    (void)ESC_BSP_ModuleInit();
    led_init();

    /* 单从站台架：上电就把 P1 内部环回闭合，保证主站 BRD 检测就有回帧。
       多从站菊花链版本要删掉这一行。 */
    REG32(ESC_MEM + 0x0100u) = 0x0007CC01u;

    ecat_slv_init(&config);

    /* ---- 20 kHz 主循环：每 50us 调一次 ecat_slv，其间全速采样 ----
     * 从站调用率必须明显高于主站帧率，否则同频竞争会让绝大多数帧
     * 落在 ecat_slv 执行期间被覆盖（实测 100us 主站 + 100us 调用 = 8 帧/秒）。 */
    uint32_t t_next   = REG32(ESC_MEM + 0x0910u);
    uint32_t last_buf = 0u;
    uint32_t loops    = 0u;

    for (;;)
    {
        uint32_t now = REG32(ESC_MEM + 0x0910u);

        /* 全速采样 SM2 buffer 状态：变化 = 新帧到达 */
        {
            uint32_t buf = REG32(ESC_MEM + 0x0814u) & 0x3000u;   /* bit12|bit13 */

            if (buf != last_buf)
            {
                uint32_t ts = now;

                if (jit_frames > 0u)
                {
                    uint32_t d = ts - jit_last;

                    /* 同一帧会引起 bit12/bit13 多次变化，200us 下限滤伪影 */
                    if (d >= 200000u)
                    {
                        if (d < jit_min) jit_min = d;
                        if (d > jit_max) jit_max = d;
                        jit_sum += d;
                        jit_valid++;

                        jit_hist[jit_hist_idx] = d;
                        jit_hist_idx = (jit_hist_idx + 1u) % JIT_HIST;
                    }
                }
                jit_last = ts;
                jit_frames++;
            }
            last_buf = buf;
        }

        /* 每 100us 调一次 SOES（watchdog_cnt 按调用次数递减） */
        if ((int32_t)(now - t_next) >= 0)
        {
            ecat_slv();

            t_next += 50000u;                                   /* +50 us */
            if ((int32_t)(now - t_next) > 100000)               /* 落后太多就重对齐 */
                t_next = now + 50000u;

            loops++;

            /* 状态导出降频到每 100 次（=10 ms），避免拖慢循环 */
            if ((loops % 100u) == 0u)
            {
                st[1] = REG16(ESC_MEM + 0x0130u);     /* AL Status */
                st[2] = REG16(ESC_MEM + 0x0110u);     /* DLSTS */
                st[3] = REG16(ESC_MEM + 0x0300u);     /* IFCV */
                st[4] = REG8 (ESC_MEM + 0x030Cu);     /* EPU */
                st[5] = ESCvar.ALstatus;
                st[6] = ESCvar.ALerror;

                st[16] = jit_frames;
                st[17] = (jit_valid > 0u) ? jit_min : 0u;
                st[18] = jit_max;
                st[19] = (jit_valid > 0u) ? (uint32_t)(jit_sum / jit_valid) : 0u;
                for (i = 0; i < JIT_HIST; i++) st[20 + i] = jit_hist[i];
                st[30] = jit_valid;
                st[31] = 0x4A495435u;                 /* "JIT5" 版本标记 */
            }

            st[15]++;      /* 每次调用都加，用于测实际调用率 */
        }
    }
}
