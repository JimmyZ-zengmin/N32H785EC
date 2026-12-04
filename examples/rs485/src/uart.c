/* ============================================================================
 * uart.c — RS485 通信固件（引脚按 99_原始导出/netlist.json 核对）
 *
 * 硬件连接（权威：原理图网表）：
 *
 *   U11 = SP3485EN                            U12 = SP3485EN
 *     pin1 RO  -> PD9  (USART3_RX, AF5)         pin1 RO  -> PB15 (USART1_RX, AF9)
 *     pin4 DI  -> PD8  (USART3_TX, AF6)         pin4 DI  -> PB14 (USART1_TX, AF9)
 *     pin2/3   -> PD12 (RE#与DE并联，高=发)      pin2/3   -> PD11 (RE#与DE并联，高=发)
 *     pin6/7   -> RS485_A/B  -> 端子 P4          pin6/7   -> RS485_2_A/B -> 端子 P3
 *
 *   USART3 = 0x4000CC00  APB1EN3 bit23 (M7USART3EN)
 *   USART1 = 0x4000C400  APB1EN3 bit31 (M7USART1EN)   ← 也是 APB1，同一个时钟
 *
 *   GPIO 时钟位（AHB5EN1）：A=31 B=27 C=23 D=19 E=15 F=11 G=7 H=3
 *     即 bit(31 - 4*(port-'A'))，注意不是 bit(3+4*port)。
 *
 * ★ 波特率自标定：APB1 分频寄存器回读不可靠，不能假设 APB1 = 600MHz。
 *   先设试探分频 BRCF_PROBE，发 PROBE_N 个字节，用 DWT_CYCCNT 数核心周期，
 *   反解实际 APB1： apb1 = BRCF_PROBE × (PROBE_N × 10) × 600MHz / cyc
 *   实测 APB1 = 299.7 MHz（= PLL1/2）。结果写状态块，SWD 可读。
 *
 * ★ 双路回环（CHANNEL=3）：U11 与 U12 的 A/B 已短接，U12 发、U11 收，
 *   整条链路不出板，所以能测到 SP3485 与 USART 的真实上限（不受 CH340 3Mbps 限制）。
 *
 * 命令（行结束 \r 或 \n）：
 *   PING / INFO / HELP
 *   PINS            回读四个引脚的 PMODE/AF/DE，验证配置真的写进去了
 *   LOOP [n] [baud] 板内回环一次
 *   SWEEP           板内回环扫描（115200 ~ 12Mbps）
 *   JT [n] / NN [n] / MEM <hex> [k] / HB <0|1> / RATE <baud>
 *   其他            原样回显
 * ==========================================================================*/
#include <stdint.h>
#include "ordcls.h"

#define REG32(a)        (*(volatile uint32_t *)(a))

/* ---- RCC ---- */
#define RCC_BASE        0x58030000u
#define AHB5EN1         (RCC_BASE + 0xE4u)
#define APB1EN3         (RCC_BASE + 0x88u)

/* ---- GPIO ---- */
#define GPIO(p)         (0x58032800u + ((p) - 'A') * 0x400u)
#define PMODE           0x00u
#define POTYPE          0x04u
#define PUPD            0x0Cu
#define PID             0x10u
#define POD             0x14u
#define AFL             0x20u
#define AFH             0x24u

/* ---- 串口寄存器 ---- */
#define U_CTRL1         0x00u
#define U_CTRL2         0x04u
#define U_CTRL3         0x08u
#define U_STS           0x0Cu
#define U_DAT           0x10u
#define U_BRCF          0x14u

#define CTRL1_UEN       0x00000001u
#define CTRL1_RXEN      0x00000002u
#define CTRL1_TXEN      0x00000004u
#define STS_TXDE        0x00000080u
#define STS_TXC         0x00000100u
#define STS_RXDNE       0x00000200u
#define STS_ERR_MASK    0x0000F000u     /* PEF|OREF|NEF|FEF */

/* ---- 串口实例 ---- */
#define USART1_BASE     0x4000C400u
#define USART3_BASE     0x4000CC00u
#define USART1_EN_BIT   31u
#define USART3_EN_BIT   23u

/* ---- DWT ---- */
#define DEMCR           0xE000EDFCu
#define DWT_CTRL        0xE0001000u
#define DWT_CYCCNT      0xE0001004u

/* ---- 标定参数 ---- */
#define BRCF_PROBE      5208u
#define PROBE_N         100u
#define CORE_HZ         600000000ull
#define BAUD_TARGET     115200u

/* ---- 状态块（SWD 可读） ---- */
#define ST_ADDR         0x24010000u
#define ST_MAGIC        0xB0A70001u
volatile uint32_t *const st = (volatile uint32_t *)ST_ADDR;

/* ============================================================================
 * 通道选择
 *   1 = 只用 U11（USART3, PD8/PD9, DE=PD12）—— 接 PC 那一端
 *   2 = 只用 U12（USART1, PB14/PB15, DE=PD11）
 *   3 = 双路：控制台走 U11，对端 U12 通过板内 A/B 短接做回环
 * ==========================================================================*/
#ifndef CHANNEL
#define CHANNEL         3
#endif

/* 控制台（U11） */
#define CON             USART3_BASE
#define CON_EN_BIT      USART3_EN_BIT
#define CON_DE_PORT     'D'
#define CON_DE_BIT      12u
#define CON_TX_PORT     'D'
#define CON_TX_BIT      8u
#define CON_TX_AF       6u
#define CON_RX_PORT     'D'
#define CON_RX_BIT      9u
#define CON_RX_AF       5u

#if CHANNEL == 2 || CHANNEL == 3
/* 对端（U12） */
#define PEER            USART1_BASE
#define PEER_EN_BIT     USART1_EN_BIT
#define PEER_DE_PORT    'D'
#define PEER_DE_BIT     11u
#define PEER_TX_PORT    'B'
#define PEER_TX_BIT     14u
#define PEER_TX_AF      9u
#define PEER_RX_PORT    'B'
#define PEER_RX_BIT     15u
#define PEER_RX_AF      9u
#endif

/* ---- 推理缓冲（钉 DTCM） ---- */
#define JT_DTCM __attribute__((section(".dtcm_buf")))
static float s_xin[OCLS_NBINS]  JT_DTCM;
static float s_logit[OCLS_NCLS] JT_DTCM;

/* 抖动缓冲：DTCM 0x20010000，8192 点 = 32 KB */
#define JTMAX   8192u
static volatile uint32_t *const mbuf = (volatile uint32_t *)0x20010000u;
static volatile uint32_t mb_n, mb_last, mb_on;

void SysTick_Handler(void)
{
    uint32_t t = REG32(DWT_CYCCNT);
    if (mb_on && mb_n < JTMAX) { mbuf[mb_n++] = t - mb_last; }
    mb_last = t;
}
/* ★ 启动文件把 SysTick 向量指向 N32SysTick_Handler，不是 CMSIS 的 */
void N32SysTick_Handler(void) __attribute__((alias("SysTick_Handler")));

static uint32_t g_apb1;
static uint32_t g_brcf;
static uint32_t g_cyc;
static uint32_t g_baud;
static int      g_hb_en = 1;
static volatile uint32_t g_last_rx;

/* ============================================================================
 * 底层
 * ==========================================================================*/
static void wait_cyc(uint32_t n)
{
    uint32_t t0 = REG32(DWT_CYCCNT);
    while ((uint32_t)(REG32(DWT_CYCCNT) - t0) < n) { }
}

static void gpio_clk(char p)
{
    uint32_t s = (uint32_t)p - (uint32_t)'A';
    if (s > 7u) return;
    REG32(AHB5EN1) |= (1u << (31u - 4u * s));
    (void)REG32(AHB5EN1);
}

static void pin_af(char port, uint8_t bit, uint8_t af)
{
    uint32_t b = GPIO(port), v;
    gpio_clk(port);
    REG32(b + POTYPE) &= ~(1u << bit);
    REG32(b + PUPD) &= ~(0x3u << (bit * 2u));
    v = REG32(b + PMODE);
    REG32(b + PMODE) = (v & ~(0x3u << (bit * 2u))) | (0x2u << (bit * 2u));
    if (bit < 8u) {
        v = REG32(b + AFL);
        REG32(b + AFL) = (v & ~(0xFu << (bit * 4u))) | ((uint32_t)af << (bit * 4u));
    } else {
        v = REG32(b + AFH);
        REG32(b + AFH) = (v & ~(0xFu << ((bit - 8u) * 4u)))
                       | ((uint32_t)af << ((bit - 8u) * 4u));
    }
}

static void pin_out(char port, uint8_t bit, int level)
{
    uint32_t b = GPIO(port), v;
    gpio_clk(port);
    REG32(b + POTYPE) &= ~(1u << bit);
    REG32(b + PUPD) &= ~(0x3u << (bit * 2u));
    v = REG32(b + POD);
    if (level) v |= (1u << bit); else v &= ~(1u << bit);
    REG32(b + POD) = v;                              /* 先定电平，避免毛刺 */
    v = REG32(b + PMODE);
    REG32(b + PMODE) = (v & ~(0x3u << (bit * 2u))) | (0x1u << (bit * 2u));
}

/* ---- 发送/接收（按串口实例） ---- */
static void u_putc(uint32_t u, uint8_t c)
{
    while (!(REG32(u + U_STS) & STS_TXDE)) { }
    REG32(u + U_DAT) = c;
}
static void u_flush(uint32_t u)
{
    while (!(REG32(u + U_STS) & STS_TXC)) { }
}
/* 带上界的等待：★ u_flush 是本文件唯一无界循环，一旦 TXC 不来就整机卡死 */
static void u_flush_g(uint32_t u, uint32_t max_spin)
{
    uint32_t g = 0;
    while (!(REG32(u + U_STS) & STS_TXC)) { if (++g > max_spin) break; }
}
static void u_puts(uint32_t u, const char *s)
{
    while (*s) u_putc(u, (uint8_t)*s++);
}
static void u_putu(uint32_t u, uint32_t v)
{
    char b[11];
    int i = 10;
    b[10] = 0;
    if (!v) { u_putc(u, '0'); return; }
    while (v && i) { b[--i] = (char)('0' + (v % 10u)); v /= 10u; }
    u_puts(u, &b[i]);
}
static void put_hex(uint32_t u, uint32_t v)
{
    const char *h = "0123456789ABCDEF";
    char b[11]; b[0]='0'; b[1]='x';
    for (int i = 0; i < 8; i++) b[2+i] = h[(v >> (28 - i*4)) & 0xF];
    b[10] = 0;
    u_puts(u, b);
}

/* ---- 控制台 DE ---- */
static void de(int tx)
{
    uint32_t b = GPIO(CON_DE_PORT);
    uint32_t v = REG32(b + POD);
    if (tx) v |= (1u << CON_DE_BIT);
    else    v &= ~(1u << CON_DE_BIT);
    REG32(b + POD) = v;
}
#if CHANNEL == 2 || CHANNEL == 3
static void de2(int tx)
{
    uint32_t b = GPIO(PEER_DE_PORT);
    uint32_t v = REG32(b + POD);
    if (tx) v |= (1u << PEER_DE_BIT);
    else    v &= ~(1u << PEER_DE_BIT);
    REG32(b + POD) = v;
}
#endif

/* 控制台输出：一次 DE 建立，写完整段再释放
   ★ 拉高 DE 后必须等总线稳定：USB-485 适配器是自动方向的，刚发完还没切回接收，
     立刻回话会把前几个字节吞掉（实测 ECHO 变成乱码）。 */
static void out_begin(void) { de(1); wait_cyc(6000u); }
static void out_end(void)   { u_flush(CON); de(0); }

#define CON_PUTS(s)  u_puts(CON, (s))
#define CON_PUTU(v)  u_putu(CON, (uint32_t)(v))

/* ============================================================================
 * 初始化
 * ==========================================================================*/
static void uart_init_con(void)
{
    gpio_clk(CON_DE_PORT);
    REG32(APB1EN3) |= (1u << CON_EN_BIT);
    (void)REG32(APB1EN3);

    pin_out(CON_DE_PORT, CON_DE_BIT, 0);      /* 默认接收 */
    pin_af(CON_TX_PORT, CON_TX_BIT, CON_TX_AF);
    pin_af(CON_RX_PORT, CON_RX_BIT, CON_RX_AF);

    REG32(CON + U_CTRL1) = 0u;
    REG32(CON + U_BRCF) = BRCF_PROBE;
    REG32(CON + U_CTRL1) = CTRL1_TXEN | CTRL1_RXEN | CTRL1_UEN;
}

#if CHANNEL == 2 || CHANNEL == 3
static void uart_init_peer(uint32_t brcf)
{
    gpio_clk(PEER_DE_PORT);
    gpio_clk(PEER_TX_PORT);
    REG32(APB1EN3) |= (1u << PEER_EN_BIT);
    (void)REG32(APB1EN3);

    pin_out(PEER_DE_PORT, PEER_DE_BIT, 0);
    pin_af(PEER_TX_PORT, PEER_TX_BIT, PEER_TX_AF);
    pin_af(PEER_RX_PORT, PEER_RX_BIT, PEER_RX_AF);

    REG32(PEER + U_CTRL1) = 0u;
    REG32(PEER + U_BRCF) = brcf;
    REG32(PEER + U_CTRL1) = CTRL1_TXEN | CTRL1_RXEN | CTRL1_UEN;
}
#endif

/* ============================================================================
 * 自检：回读引脚配置
 * ==========================================================================*/
static void show_pin(const char *tag, char port, uint8_t bit)
{
    uint32_t b = GPIO(port);
    uint32_t m = (REG32(b + PMODE) >> (bit * 2u)) & 0x3u;
    uint32_t a = (bit < 8u) ? ((REG32(b + AFL) >> (bit * 4u)) & 0xFu)
                            : ((REG32(b + AFH) >> ((bit - 8u) * 4u)) & 0xFu);
    uint32_t o = (REG32(b + POD) >> bit) & 1u;
    CON_PUTS(tag); CON_PUTS(" P"); u_putc(CON, (uint8_t)port); CON_PUTU(bit);
    CON_PUTS(" mode=");   CON_PUTU(m);       /* 0=输入 1=输出 2=复用 3=模拟 */
    CON_PUTS(" af=");     CON_PUTU(a);
    CON_PUTS(" out=");    CON_PUTU(o);
    CON_PUTS("\r\n");
}

static void cmd_pins(void)
{
    out_begin();
    show_pin("CON_TX ", CON_TX_PORT, CON_TX_BIT);
    show_pin("CON_RX ", CON_RX_PORT, CON_RX_BIT);
    show_pin("CON_DE ", CON_DE_PORT, CON_DE_BIT);
#if CHANNEL == 2 || CHANNEL == 3
    show_pin("PER_TX ", PEER_TX_PORT, PEER_TX_BIT);
    show_pin("PER_RX ", PEER_RX_PORT, PEER_RX_BIT);
    show_pin("PER_DE ", PEER_DE_PORT, PEER_DE_BIT);
#endif
    CON_PUTS("  AHB5EN1="); put_hex(CON, REG32(AHB5EN1));
    CON_PUTS(" APB1EN3=");  put_hex(CON, REG32(APB1EN3));
    CON_PUTS("\r\n");
    CON_PUTS("  USART3 ctrl1="); put_hex(CON, REG32(USART3_BASE + U_CTRL1));
    CON_PUTS(" brcf=");          put_hex(CON, REG32(USART3_BASE + U_BRCF));
    CON_PUTS(" sts=");           put_hex(CON, REG32(USART3_BASE + U_STS));
    CON_PUTS("\r\n");
#if CHANNEL == 2 || CHANNEL == 3
    CON_PUTS("  USART1 ctrl1="); put_hex(CON, REG32(USART1_BASE + U_CTRL1));
    CON_PUTS(" brcf=");          put_hex(CON, REG32(USART1_BASE + U_BRCF));
    CON_PUTS(" sts=");           put_hex(CON, REG32(USART1_BASE + U_STS));
    CON_PUTS("\r\n");
#endif
    out_end();
}

/* ============================================================================
 * 板内回环：U12 发 -> U11 收
 * ==========================================================================*/
#if CHANNEL == 2 || CHANNEL == 3
typedef struct {
    uint32_t baud, real, sent, got, bad, cyc, stuck, reps, pass, err;
} loop_res_t;

#define LOOP_MAX 8192u

/* 一个字节在线上占 10 bit，换算成核心周期 */
static uint32_t byte_cycles(uint32_t baud)
{
    uint64_t c = (10ull * CORE_HZ + baud / 2u) / baud;
    if (c < 8ull) c = 8ull;
    return (uint32_t)c;
}

static void rx_flush(uint32_t u)
{
    (void)REG32(u + U_STS);
    for (uint32_t i = 0; i < 4096u; i++) {
        if (!(REG32(u + U_STS) & STS_RXDNE)) break;
        (void)REG32(u + U_DAT);
    }
}

/* 跑一次回环，返回 1 = 完全正确 */
static int loop_once(uint32_t n, uint32_t baud, loop_res_t *r)
{
    uint32_t brcf = (g_apb1 + baud / 2u) / baud;
    if (brcf < 16u) brcf = 16u;                 /* 16 倍过采样下限 */
    if (brcf > 0xFFFFu) brcf = 0xFFFFu;

    r->baud = baud;
    r->real = g_apb1 / brcf;
    r->sent = r->got = r->bad = r->cyc = r->stuck = r->err = 0u;

    uint32_t bt = byte_cycles(r->real);

    de2(0);                                     /* 改波特率前先放开总线 */
    REG32(PEER + U_BRCF) = brcf;
    REG32(CON  + U_BRCF) = brcf;
    wait_cyc(bt * 2u);
    rx_flush(PEER);
    rx_flush(CON);
    u_flush(PEER);

    de(0);                                      /* U11 收 */
    de2(1);                                     /* U12 发 */
    wait_cyc(bt * 2u);

    uint32_t i, sent = 0, got = 0, bad = 0, err = 0;
    uint32_t t0 = REG32(DWT_CYCCNT);
    for (i = 0; i < n; i++) {
        uint8_t v = (uint8_t)(i * 37u + 11u);
        uint32_t guard = 0;
        /* ★ 等发送空档的同时持续轮询接收（见 cmd_diag 里的说明） */
        while (!(REG32(PEER + U_STS) & STS_TXDE)) {
            uint32_t s = REG32(CON + U_STS);
            if (s & STS_ERR_MASK) err++;
            if (s & STS_RXDNE) {
                uint8_t g = (uint8_t)(REG32(CON + U_DAT) & 0xFFu);
                if (g != (uint8_t)(got * 37u + 11u)) bad++;
                got++;
            }
            if (++guard > 400000u) { r->stuck = 1u; break; }
        }
        if (r->stuck) break;
        REG32(PEER + U_DAT) = v;
        sent++;
    }
    /* ★ 收尾：从最后一个字节写下去，一直收到"发完 + 连续 4 个字节时间空闲"。
       中间不能有盲区 —— 只要停止轮询超过 1 个字节时间，接收寄存器就会溢出。 */
    {
        uint32_t idle0 = 0, txc = 0;
        for (i = 0; i < 4000000u; i++) {
            uint32_t now = REG32(DWT_CYCCNT);
            uint32_t s = REG32(CON + U_STS);
            if (s & STS_ERR_MASK) err++;
            if (s & STS_RXDNE) {
                uint8_t g = (uint8_t)(REG32(CON + U_DAT) & 0xFFu);
                if (g != (uint8_t)(got * 37u + 11u)) bad++;
                got++;
                idle0 = now;
                continue;
            }
            if (!txc && (REG32(PEER + U_STS) & STS_TXC)) { txc = 1u; idle0 = now; }
            if (txc && (uint32_t)(now - idle0) > bt * 4u) break;
        }
    }
    r->cyc = REG32(DWT_CYCCNT) - t0;
    de2(0);
    r->sent = sent; r->got = got; r->bad = bad; r->err = err;

    REG32(CON + U_BRCF) = g_brcf;               /* 控制台切回来才能打印 */
    return (got == sent && sent == n && bad == 0u) ? 1 : 0;
}

/* 同一档位重复 reps 次：稳定才算过 */
static void loop_run(uint32_t n, uint32_t baud, uint32_t reps, loop_res_t *r)
{
    loop_res_t one, worst;
    uint32_t pass = 0;

    for (uint32_t k = 0; k < reps; k++) {
        int ok = loop_once(n, baud, &one);
        if (ok) pass++;
        if (k == 0 || one.got < worst.got || one.bad > worst.bad) worst = one;
    }
    worst.pass = pass;
    worst.reps = reps;
    *r = worst;
}

static void loop_show(const loop_res_t *r)
{
    CON_PUTS("  baud=");   CON_PUTU(r->baud);
    CON_PUTS(" real=");    CON_PUTU(r->real);
    CON_PUTS(" sent=");    CON_PUTU(r->sent);
    CON_PUTS(" got=");     CON_PUTU(r->got);
    CON_PUTS(" bad=");     CON_PUTU(r->bad);
    CON_PUTS(" err=");     CON_PUTU(r->err);
    if (r->cyc) {
        CON_PUTS(" wire=");
        CON_PUTU((uint32_t)((uint64_t)r->got * 10ull * CORE_HZ / r->cyc / 1000u));
        CON_PUTS("kbps");
    }
    CON_PUTS(" pass=");
    CON_PUTU(r->pass); CON_PUTS("/"); CON_PUTU(r->reps);
    if (r->stuck) CON_PUTS(" STUCK");
    else if (r->pass == r->reps) CON_PUTS(" OK");
    else if (r->got == 0u) CON_PUTS(" DEAD");
    else CON_PUTS(" FAIL");
    CON_PUTS("\r\n");
}

/* ---- DIAG：只发固定 0x55，测接收端字节周期与错误标志 ----
   用来判定"丢字节"是波特率不匹配（周期不对 + FE 多），
   还是软件没及时取数（周期对 + OE 多）。 */
typedef struct {
    uint32_t baud, real, brcf, bt, cyc;
    uint32_t sent, got, bad, pe, oe, ne, fe;
    uint32_t per[8], pn;
} diag_res_t;

static void diag_run(uint32_t baud, uint32_t n, diag_res_t *r)
{
    if (n == 0) n = 64;
    if (n > 2048u) n = 2048u;
    if (baud < 9600u) baud = 115200u;

    uint32_t brcf = (g_apb1 + baud / 2u) / baud;
    if (brcf < 16u) brcf = 16u;
    uint32_t real = g_apb1 / brcf;
    uint32_t bt = byte_cycles(real);

    r->baud = baud; r->real = real; r->brcf = brcf; r->bt = bt;
    r->sent = r->got = r->bad = 0u;
    r->pe = r->oe = r->ne = r->fe = 0u;
    r->pn = 0u;

    de2(0);
    REG32(PEER + U_BRCF) = brcf;
    REG32(CON  + U_BRCF) = brcf;
    wait_cyc(bt * 2u);
    rx_flush(PEER);
    rx_flush(CON);
    u_flush_g(PEER, 2000000u);
    de(0); de2(1);
    wait_cyc(bt * 2u);

    uint32_t last = REG32(DWT_CYCCNT);
    uint32_t t0 = last;

    for (uint32_t i = 0; i < n; i++) {
        uint32_t guard = 0;
        /* ★ 等发送空档的时候必须持续轮询接收。
           否则轮询节奏 = 字节到达节奏，相位一错就隔一个溢出一次
           （实测 115200 时 per 正好是 2 倍、OE 等于丢失数、FE=0）。 */
        while (!(REG32(PEER + U_STS) & STS_TXDE)) {
            uint32_t s = REG32(CON + U_STS);
            if (s & 0x1000u) r->pe++;
            if (s & 0x2000u) r->oe++;
            if (s & 0x4000u) r->ne++;
            if (s & 0x8000u) r->fe++;
            if (s & STS_RXDNE) {
                uint32_t now = REG32(DWT_CYCCNT);
                uint8_t g = (uint8_t)(REG32(CON + U_DAT) & 0xFFu);
                if (r->pn < 8u) r->per[r->pn++] = now - last;
                last = now;
                if (g != 0x55u) r->bad++;
                r->got++;
            }
            if (++guard > 400000u) break;
        }
        REG32(PEER + U_DAT) = 0x55u;
        r->sent++;
    }
    /* 收尾：边等发完边收，不留盲区（同 loop_once） */
    {
        uint32_t idle0 = 0, txc = 0;
        for (uint32_t i = 0; i < 4000000u; i++) {
            uint32_t now = REG32(DWT_CYCCNT);
            uint32_t s = REG32(CON + U_STS);
            if (s & 0x1000u) r->pe++;
            if (s & 0x2000u) r->oe++;
            if (s & 0x4000u) r->ne++;
            if (s & 0x8000u) r->fe++;
            if (s & STS_RXDNE) {
                uint8_t g = (uint8_t)(REG32(CON + U_DAT) & 0xFFu);
                if (r->pn < 8u) r->per[r->pn++] = now - last;
                last = now;
                if (g != 0x55u) r->bad++;
                r->got++;
                idle0 = now;
                continue;
            }
            if (!txc && (REG32(PEER + U_STS) & STS_TXC)) { txc = 1u; idle0 = now; }
            if (txc && (uint32_t)(now - idle0) > bt * 4u) break;
        }
    }
    r->cyc = REG32(DWT_CYCCNT) - t0;
    de2(0);
    REG32(CON + U_BRCF) = g_brcf;
}

static void diag_show(const diag_res_t *r)
{
    CON_PUTS("DIAG baud=");   CON_PUTU(r->baud);
    CON_PUTS(" real=");       CON_PUTU(r->real);
    CON_PUTS(" brcf=");       CON_PUTU(r->brcf);
    CON_PUTS(" bt_exp=");     CON_PUTU(r->bt);
    CON_PUTS(" cyc=");        CON_PUTU(r->cyc);
    CON_PUTS("\r\n  sent=");  CON_PUTU(r->sent);
    CON_PUTS(" got=");        CON_PUTU(r->got);
    CON_PUTS(" bad=");        CON_PUTU(r->bad);
    CON_PUTS(" PE=");         CON_PUTU(r->pe);
    CON_PUTS(" OE=");         CON_PUTU(r->oe);
    CON_PUTS(" NE=");         CON_PUTU(r->ne);
    CON_PUTS(" FE=");         CON_PUTU(r->fe);
    CON_PUTS("\r\n  per:");
    for (uint32_t i = 0; i < r->pn; i++) { CON_PUTS(" "); CON_PUTU(r->per[i]); }
    CON_PUTS("\r\n");
}

static void cmd_diag(uint32_t baud, uint32_t n)
{
    diag_res_t r;
    diag_run(baud, n, &r);
    out_begin();
    diag_show(&r);
    out_end();
}

/* 上电自跑：结果写状态块 st[80..]，SWD 直接读 */
static const uint32_t DIAG_BAUDS[] = {
    115200u, 921600u, 3000000u, 12000000u
};
static void diag_sweep(void)
{
    diag_res_t d;
    st[80] = 4u;
    for (uint32_t k = 0; k < 4u; k++) {
        diag_run(DIAG_BAUDS[k], 128u, &d);
        volatile uint32_t *o = &st[81 + 10u * k];
        o[0] = d.baud;
        o[1] = d.real;
        o[2] = d.bt;
        o[3] = d.sent;
        o[4] = d.got;
        o[5] = d.bad;
        o[6] = (d.oe & 0xFFu) | ((d.fe & 0xFFu) << 8)
             | ((d.ne & 0xFFu) << 16) | ((d.pe & 0xFFu) << 24);
        o[7] = d.pn > 2u ? d.per[2] : 0u;
        o[8] = d.pn > 3u ? d.per[3] : 0u;
        o[9] = d.pn > 4u ? d.per[4] : 0u;
    }
}

/* 长跑压力：每档 n×reps 字节，统计误码/丢失/溢出。结果写 st[130..] */
static const uint32_t SOAK_BAUDS[] = {
    3000000u, 6000000u, 12000000u, 16000000u, 18000000u, 18730000u
};
#define NSOAK (sizeof(SOAK_BAUDS) / sizeof(SOAK_BAUDS[0]))

static void soak_sweep(uint32_t n, uint32_t reps)
{
    st[130] = NSOAK;
    for (uint32_t k = 0; k < NSOAK; k++) {
        loop_res_t r;
        uint32_t bytes = 0, bad = 0, lost = 0, err = 0, pass = 0;
        for (uint32_t k2 = 0; k2 < reps; k2++) {
            st[198] = k;
            st[199] = k2;
            if (loop_once(n, SOAK_BAUDS[k], &r)) pass++;
            bytes += r.got;
            bad   += r.bad;
            lost  += (r.sent > r.got) ? (r.sent - r.got) : 0u;
            err   += r.err;
        }
        volatile uint32_t *o = &st[131 + 6u * k];
        o[0] = SOAK_BAUDS[k];
        o[1] = bytes;
        o[2] = bad;
        o[3] = lost;
        o[4] = err;
        o[5] = pass;
    }
}

/* ---- LAT [baud] [n]：单字节往返延迟 ----
   从"写 DAT"到"收端 RXDNE 置位"的周期数，减去 10 个位时间，
   剩下的就是收发器换向 + 线延迟 —— 决定 DE 最小保持时间。
   结果同时写 st[170..176]。 */
static void lat_run(uint32_t baud, uint32_t n, volatile uint32_t *out)
{
    if (baud < 9600u) baud = 3000000u;
    if (n == 0) n = 200u;
    if (n > 4096u) n = 4096u;

    uint32_t brcf = (g_apb1 + baud / 2u) / baud;
    if (brcf < 16u) brcf = 16u;
    uint32_t real = g_apb1 / brcf;
    uint32_t bt = byte_cycles(real);

    de2(0);
    REG32(PEER + U_BRCF) = brcf;
    REG32(CON  + U_BRCF) = brcf;
    wait_cyc(bt * 2u);
    rx_flush(PEER);
    rx_flush(CON);
    u_flush_g(PEER, 2000000u);
    de(0); de2(1);

    uint32_t mn = 0xFFFFFFFFu, mx = 0, sum = 0, cnt = 0, miss = 0;
    for (uint32_t i = 0; i < n; i++) {
        wait_cyc(bt * 3u);                       /* 让线路静下来 */
        rx_flush(CON);
        uint32_t t0 = REG32(DWT_CYCCNT);
        REG32(PEER + U_DAT) = 0x5Au;
        uint32_t guard = 0;
        while (!(REG32(CON + U_STS) & STS_RXDNE)) {
            if ((uint32_t)(REG32(DWT_CYCCNT) - t0) > bt * 20u) break;
            if (++guard > 4000000u) break;
        }
        uint32_t d = REG32(DWT_CYCCNT) - t0;
        (void)REG32(CON + U_DAT);
        if (!(guard > 4000000u) && d < bt * 20u) {
            if (d < mn) mn = d;
            if (d > mx) mx = d;
            sum += d; cnt++;
        } else {
            miss++;
        }
    }
    de2(0);
    REG32(CON + U_BRCF) = g_brcf;

    out[0] = baud; out[1] = real; out[2] = bt;
    out[3] = cnt ? mn : 0u;
    out[4] = cnt ? (sum / cnt) : 0u;
    out[5] = mx;
    out[6] = miss;
}

static void cmd_lat(uint32_t baud, uint32_t n)
{
    uint32_t ob[7];
    volatile uint32_t *o = ob;
    lat_run(baud, n, o);
    uint32_t bt = o[2];
    out_begin();
    CON_PUTS("LAT baud=");  CON_PUTU(o[0]);
    CON_PUTS(" real=");     CON_PUTU(o[1]);
    CON_PUTS(" n=");        CON_PUTU(n ? n : 200u);
    CON_PUTS(" miss=");     CON_PUTU(o[6]);
    CON_PUTS("\r\n  t(min/mean/max) 周期=");
    CON_PUTU(o[3]); CON_PUTS("/"); CON_PUTU(o[4]); CON_PUTS("/"); CON_PUTU(o[5]);
    CON_PUTS("\r\n  扣除 10 位时间(=");  CON_PUTU(bt);  CON_PUTS(" 周期) 后的净延迟 ns=");
    CON_PUTU(o[3] > bt ? (uint32_t)((uint64_t)(o[3] - bt) * 1000000000ull / CORE_HZ) : 0u);
    CON_PUTS("/");
    CON_PUTU(o[4] > bt ? (uint32_t)((uint64_t)(o[4] - bt) * 1000000000ull / CORE_HZ) : 0u);
    CON_PUTS("/");
    CON_PUTU(o[5] > bt ? (uint32_t)((uint64_t)(o[5] - bt) * 1000000000ull / CORE_HZ) : 0u);
    CON_PUTS("\r\n");
    out_end();
}

static const uint32_t LOOP_BAUDS[] = {
    115200u, 921600u, 2000000u, 3000000u, 4000000u, 5000000u,
    6000000u, 8000000u, 10000000u, 12000000u, 14000000u, 16000000u,
    18000000u, 18730000u        /* brcf=16，16 倍过采样的硬下限（APB1/16） */
};
#define NLOOP (sizeof(LOOP_BAUDS) / sizeof(LOOP_BAUDS[0]))

/* 扫描：先跑完（此时控制台波特率被占用，不能打印），再一次性汇报 */
static void loop_sweep(uint32_t nbytes, uint32_t reps)
{
    static loop_res_t res[NLOOP];
    for (uint32_t k = 0; k < NLOOP; k++)
        loop_run(nbytes, LOOP_BAUDS[k], reps, &res[k]);

    /* 状态块留给 SWD：st[8]=条数，之后每条 5 字 */
    st[8] = NLOOP;
    for (uint32_t k = 0; k < NLOOP; k++) {
        st[9 + 5*k + 0] = res[k].baud;
        st[9 + 5*k + 1] = res[k].sent;
        st[9 + 5*k + 2] = res[k].got;
        st[9 + 5*k + 3] = res[k].bad;
        st[9 + 5*k + 4] = res[k].cyc;
    }

    out_begin();
    CON_PUTS("SWEEP n="); CON_PUTU(nbytes);
    CON_PUTS(" reps=");   CON_PUTU(reps);
    CON_PUTS("\r\n");
    for (uint32_t k = 0; k < NLOOP; k++) loop_show(&res[k]);
    out_end();
}
#endif

/* ============================================================================
 * 波特率自标定
 * ==========================================================================*/
static void calibrate(void)
{
    uint32_t t0, t1, i;
    uint32_t cyc;

    REG32(CON + U_BRCF) = BRCF_PROBE;
    de(1);
    u_putc(CON, 0x55);                   /* 预热 */
    u_flush(CON);

    __asm__ volatile("dsb sy" ::: "memory");
    t0 = REG32(DWT_CYCCNT);
    for (i = 0; i < PROBE_N; i++) u_putc(CON, 0x55);
    u_flush(CON);
    __asm__ volatile("dsb sy" ::: "memory");
    t1 = REG32(DWT_CYCCNT);
    de(0);

    cyc = (uint32_t)(t1 - t0);           /* 无符号减法，防回绕 */
    g_cyc = cyc;

    /* apb1 = BRCF_PROBE × PROBE_N × 10 × CORE_HZ / cyc */
    g_apb1 = (uint32_t)(((uint64_t)BRCF_PROBE * PROBE_N * 10ull * CORE_HZ) / cyc);
    g_brcf = (g_apb1 + BAUD_TARGET / 2u) / BAUD_TARGET;
    if (g_brcf == 0u) g_brcf = 1u;
    REG32(CON + U_BRCF) = g_brcf;
    g_baud = BAUD_TARGET;

    st[0] = ST_MAGIC;
    st[1] = g_apb1;
    st[2] = g_brcf;
    st[3] = g_cyc;
    st[4] = REG32(CON + U_BRCF);
}

static void set_baud(uint32_t baud)
{
    /* ★ 四舍五入：整除截断在高速时误差翻倍（2Mbps 时 149 比 150 偏 0.57%） */
    uint32_t b = (g_apb1 + baud / 2u) / baud;
    if (b == 0u) b = 1u;
    REG32(CON + U_BRCF) = b;
    g_brcf = b;
    g_baud = baud;
    st[2] = b;
}

/* ============================================================================
 * 命令
 * ==========================================================================*/
static char line[128];
static int  lp;

static uint32_t parse_u32(const char *p, int hex)
{
    uint32_t v = 0;
    while (*p == ' ') p++;
    while (*p) {
        char c = *p; uint32_t d;
        if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
        else if (hex && c >= 'a' && c <= 'f') d = (uint32_t)(c - 'a' + 10);
        else if (hex && c >= 'A' && c <= 'F') d = (uint32_t)(c - 'A' + 10);
        else break;
        v = v * (hex ? 16u : 10u) + d;
        p++;
    }
    return v;
}

/* ---- JT [n]：10 µs 周期抖动 ---- */
static void cmd_jt(uint32_t n)
{
    if (n == 0) n = 4000;
    if (n > JTMAX) n = JTMAX;

    __asm__ volatile("cpsid i" ::: "memory");
    mb_n = 0; mb_on = 0;
    mb_last = REG32(DWT_CYCCNT);
    __asm__ volatile("cpsie i" ::: "memory");

    mb_on = 1;
    REG32(0xE000E014) = 5999u;          /* SYST_RVR = 6000-1 */
    REG32(0xE000E018) = 0u;
    REG32(0xE000E010) = 7u;
    while (mb_n < n) { }
    REG32(0xE000E010) = 0u;
    mb_on = 0;

    uint32_t mn = 0xFFFFFFFFu, mx = 0, off = 0, cnt = 0;
    uint64_t sum = 0;
    for (uint32_t i = 1; i < n; i++) {       /* 第 0 个样本基准任取，丢掉 */
        uint32_t d = mbuf[i];
        if (d < mn) mn = d;
        if (d > mx) mx = d;
        if (d != 6000u) off++;
        sum += d; cnt++;
    }
    out_begin();
    CON_PUTS("JT n=");   CON_PUTU(cnt);
    CON_PUTS(" min=");   CON_PUTU(mn);
    CON_PUTS(" max=");   CON_PUTU(mx);
    CON_PUTS(" mean=");  CON_PUTU(cnt ? (uint32_t)(sum / cnt) : 0u);
    CON_PUTS(" off=");   CON_PUTU(off);
    CON_PUTS("\r\n");
    out_end();
}

/* ---- NN [n]：推理耗时 ---- */
static void cmd_nn(uint32_t n)
{
    if (n == 0) n = 200;
    if (n > JTMAX) n = JTMAX;
    uint32_t mn = 0xFFFFFFFFu, mx = 0, k;
    uint64_t sum = 0;
    for (k = 0; k < n; k++) {
        for (int i = 0; i < OCLS_NBINS; i++)
            s_xin[i] = (float)((i * 37 + (int)k * 13) % 101) * 0.05f - 2.0f;
        uint32_t t0, t1;
        __asm__ volatile("dsb sy" ::: "memory");
        t0 = REG32(DWT_CYCCNT);
        (void)ocls_run(s_xin, s_logit);
        __asm__ volatile("dsb sy" ::: "memory");
        t1 = REG32(DWT_CYCCNT);
        uint32_t d = t1 - t0;
        if (d < mn) mn = d;
        if (d > mx) mx = d;
        sum += d;
    }
    out_begin();
    CON_PUTS("NN n=");      CON_PUTU(n);
    CON_PUTS(" min=");      CON_PUTU(mn);
    CON_PUTS(" max=");      CON_PUTU(mx);
    CON_PUTS(" mean=");     CON_PUTU((uint32_t)(sum / n));
    CON_PUTS(" spread=");   CON_PUTU(mx - mn);
    CON_PUTS("\r\n");
    out_end();
}

/* ---- MEM <hex addr> [count] ---- */
static void cmd_mem(const char *arg)
{
    uint32_t addr = parse_u32(arg, 1);
    const char *p = arg;
    while (*p == ' ') p++;
    while (*p && ((*p>='0'&&*p<='9')||(*p>='a'&&*p<='f')||(*p>='A'&&*p<='F'))) p++;
    uint32_t cnt = parse_u32(p, 0);
    if (cnt == 0) cnt = 1;
    if (cnt > 16) cnt = 16;

    out_begin();
    for (uint32_t i = 0; i < cnt; i++) {
        uint32_t a = addr + i * 4u;
        CON_PUTS("  "); put_hex(CON, a); CON_PUTS(" = ");
        put_hex(CON, REG32(a)); CON_PUTS("\r\n");
    }
    out_end();
}

static void cmd_help(void)
{
    out_begin();
    CON_PUTS("HELP\r\n");
    CON_PUTS("  PING            -> PONG\r\n");
    CON_PUTS("  INFO            时钟/波特率/内核\r\n");
    CON_PUTS("  PINS            回读引脚配置（验证真的写进去了）\r\n");
#if CHANNEL == 2 || CHANNEL == 3
    CON_PUTS("  LOOP [n] [baud] 板内回环一次（U12发->U11收）\r\n");
    CON_PUTS("  SWEEP [n]       板内回环扫描 115200~12Mbps\r\n");
#else
    CON_PUTS("  （本通道为单路，无 LOOP/SWEEP）\r\n");
#endif
    CON_PUTS("  JT [n]          10us 周期抖动，默认 4000 点\r\n");
    CON_PUTS("  NN [n]          推理耗时，默认 200 次\r\n");
    CON_PUTS("  MEM <hex> [k]   读寄存器，最多 16 个\r\n");
    CON_PUTS("  HB <0|1>        心跳开关\r\n");
    CON_PUTS("  RATE <baud>     改控制台波特率\r\n");
    CON_PUTS("  其他            原样回显\r\n");
    out_end();
}

static void handle(char *s)
{
    int n = 0;
    while (s[n]) n++;
    while (n > 0 && (s[n-1] == '\r' || s[n-1] == '\n' || s[n-1] == ' ')) s[--n] = 0;
    if (!n) return;

    /* 让主站驱动器彻底释放（自动方向适配器的回转时间） */
    wait_cyc(600000u);

    if (s[0]=='P' && s[1]=='I' && s[2]=='N' && s[3]=='G' && !s[4]) {
        out_begin(); CON_PUTS("PONG\r\n"); out_end(); return;
    }
    if (s[0]=='H' && s[1]=='E' && s[2]=='L' && s[3]=='P' && !s[4]) { cmd_help(); return; }

    if (s[0]=='I' && s[1]=='N' && s[2]=='F' && s[3]=='O' && !s[4]) {
        out_begin();
        CON_PUTS("INFO ch=");     CON_PUTU(CHANNEL);
        CON_PUTS(" apb1=");       CON_PUTU(g_apb1);
        CON_PUTS(" brcf=");       CON_PUTU(g_brcf);
        CON_PUTS(" baud=");       CON_PUTU(g_baud);
        CON_PUTS(" cal_cyc=");    CON_PUTU(g_cyc);
        CON_PUTS("\r\n      ccr="); put_hex(CON, REG32(0xE000ED14u));
        CON_PUTS(" rx=");         CON_PUTU(st[6]);
        CON_PUTS(" hb=");         CON_PUTU(st[7]);
        CON_PUTS("\r\n");
        out_end();
        return;
    }
    if (s[0]=='P' && s[1]=='I' && s[2]=='N' && s[3]=='S' && !s[4]) { cmd_pins(); return; }
    if (s[0]=='J' && s[1]=='T' && (!s[2] || s[2]==' ')) { cmd_jt(parse_u32(s+2, 0)); return; }
    if (s[0]=='N' && s[1]=='N' && (!s[2] || s[2]==' ')) { cmd_nn(parse_u32(s+2, 0)); return; }
    if (s[0]=='M' && s[1]=='E' && s[2]=='M' && s[3]==' ') { cmd_mem(s+4); return; }

#if CHANNEL == 2 || CHANNEL == 3
    if (s[0]=='L' && s[1]=='O' && s[2]=='O' && s[3]=='P' && (!s[4] || s[4]==' ')) {
        uint32_t n = 0, b = 0, i = 4;
        while (s[i] == ' ') i++;
        while (s[i] >= '0' && s[i] <= '9') { n = n*10u + (uint32_t)(s[i]-'0'); i++; }
        while (s[i] == ' ') i++;
        while (s[i] >= '0' && s[i] <= '9') { b = b*10u + (uint32_t)(s[i]-'0'); i++; }
        if (n == 0) n = 1000u;
        if (n > LOOP_MAX) n = LOOP_MAX;
        if (b < 9600u || b > 18000000u) b = 3000000u;
        loop_res_t r;
        loop_run(n, b, 1u, &r);
        out_begin(); loop_show(&r); out_end();
        return;
    }
    if (s[0]=='S' && s[1]=='O' && s[2]=='A' && s[3]=='K') {
        uint32_t n = 0, rp = 0, i = 4;
        while (s[i] == ' ') i++;
        while (s[i] >= '0' && s[i] <= '9') { n = n*10u + (uint32_t)(s[i]-'0'); i++; }
        while (s[i] == ' ') i++;
        while (s[i] >= '0' && s[i] <= '9') { rp = rp*10u + (uint32_t)(s[i]-'0'); i++; }
        if (n == 0) n = LOOP_MAX;
        if (n > LOOP_MAX) n = LOOP_MAX;
        if (rp == 0) rp = 20u;
        if (rp > 200u) rp = 200u;
        soak_sweep(n, rp);
        out_begin();
        CON_PUTS("SOAK n="); CON_PUTU(n); CON_PUTS(" reps="); CON_PUTU(rp);
        CON_PUTS("\r\n");
        for (uint32_t k = 0; k < NSOAK; k++) {
            volatile uint32_t *o = &st[131 + 6u * k];
            CON_PUTS("  baud=");  CON_PUTU(o[0]);
            CON_PUTS(" bytes=");  CON_PUTU(o[1]);
            CON_PUTS(" bad=");    CON_PUTU(o[2]);
            CON_PUTS(" lost=");   CON_PUTU(o[3]);
            CON_PUTS(" err=");    CON_PUTU(o[4]);
            CON_PUTS(" pass=");   CON_PUTU(o[5]); CON_PUTS("/"); CON_PUTU(rp);
            CON_PUTS("\r\n");
        }
        out_end();
        return;
    }
    if (s[0]=='L' && s[1]=='A' && s[2]=='T' && (!s[3] || s[3]==' ')) {
        uint32_t b = 0, n = 0, i = 3;
        while (s[i] == ' ') i++;
        while (s[i] >= '0' && s[i] <= '9') { b = b*10u + (uint32_t)(s[i]-'0'); i++; }
        while (s[i] == ' ') i++;
        while (s[i] >= '0' && s[i] <= '9') { n = n*10u + (uint32_t)(s[i]-'0'); i++; }
        cmd_lat(b, n);
        return;
    }
    if (s[0]=='D' && s[1]=='I' && s[2]=='A' && s[3]=='G') {
        uint32_t b = 0, n = 0, i = 4;
        while (s[i] == ' ') i++;
        while (s[i] >= '0' && s[i] <= '9') { b = b*10u + (uint32_t)(s[i]-'0'); i++; }
        while (s[i] == ' ') i++;
        while (s[i] >= '0' && s[i] <= '9') { n = n*10u + (uint32_t)(s[i]-'0'); i++; }
        cmd_diag(b, n);
        return;
    }
    if (s[0]=='S' && s[1]=='W' && s[2]=='E' && s[3]=='E' && s[4]=='P' && (!s[5] || s[5]==' ')) {
        uint32_t n = parse_u32(s+5, 0);
        if (n == 0) n = 2000u;
        if (n > LOOP_MAX) n = LOOP_MAX;
        loop_sweep(n, 3u);
        return;
    }
#endif
    if (s[0]=='H' && s[1]=='B' && s[2]==' ') {
        g_hb_en = (parse_u32(s+3, 0) != 0);
        out_begin();
        CON_PUTS(g_hb_en ? "HB ON\r\n" : "HB OFF\r\n");
        out_end();
        return;
    }
    if (s[0]=='R' && s[1]=='A' && s[2]=='T' && s[3]=='E' && s[4]==' ') {
        uint32_t v = parse_u32(s+5, 0);
        if (v >= 1200u && v <= 3000000u) {
            set_baud(v);
            out_begin(); CON_PUTS("OK\r\n"); out_end();
        } else {
            out_begin(); CON_PUTS("ERR\r\n"); out_end();
        }
        return;
    }

    out_begin(); CON_PUTS("ECHO "); CON_PUTS(s); CON_PUTS("\r\n"); out_end();
}

/* ============================================================================
 * main
 * ==========================================================================*/
int main(void)
{
    uint32_t i;

    for (i = 0; i < 200u; i++) st[i] = 0u;

    REG32(DEMCR) |= (1u << 24);
    REG32(DWT_CYCCNT) = 0u;
    REG32(DWT_CTRL) |= 1u;

    uart_init_con();
#if CHANNEL == 2 || CHANNEL == 3
    uart_init_peer(BRCF_PROBE);
#endif
    ocls_init();
    calibrate();

    st[5] = 1u;
    st[7] = CHANNEL;

    out_begin();
    CON_PUTS("\r\n=== N32H785 RS485 ready, ch="); CON_PUTU(CHANNEL);
    CON_PUTS(" ===\r\n");
    CON_PUTS("apb1="); CON_PUTU(g_apb1);
    CON_PUTS(" brcf="); CON_PUTU(g_brcf);
    CON_PUTS(" baud="); CON_PUTU(g_baud);
    CON_PUTS("\r\ncmd: HELP / PINS / INFO / LOOP / SWEEP\r\n");
    out_end();

#if CHANNEL == 2 || CHANNEL == 3
    diag_sweep();                        /* 先做字节级诊断，结果在 st[80..] */
    loop_sweep(2000u, 3u);               /* 上电自跑一次，PC 只看结果 */
    soak_sweep(8192u, 20u);              /* 长跑：每档 163840 字节 */
    lat_run(3000000u, 200u, &st[170]);   /* 往返延迟：3Mbps */
    lat_run(18000000u, 200u, &st[178]);  /* 往返延迟：18Mbaud */
    st[5] = 2u;                          /* 2 = 扫描完成 */
#endif

    /* ★ 心跳：每秒一次，用来区分"发不出去"和"收不进来"。
       必须避让接收：RS485 半双工，发的时候收不到。
       判据：距上次收字节静默 >200ms，且心跳到期。 */
    uint32_t hb_last = REG32(DWT_CYCCNT);
    uint32_t hb_n = 0;

    lp = 0;
    g_last_rx = REG32(DWT_CYCCNT);
    for (;;) {
        uint32_t now = REG32(DWT_CYCCNT);
        int rx_busy = (REG32(CON + U_STS) & STS_RXDNE) != 0;
        if (!rx_busy && g_hb_en && (uint32_t)(now - hb_last) >= 600000000u
            && (uint32_t)(now - g_last_rx) > 120000000u) {
            hb_last = now;
            hb_n++;
            de(1);
            u_puts(CON, "HB ");
            u_putu(CON, hb_n);
            u_puts(CON, " brcf=");
            u_putu(CON, g_brcf);
            u_puts(CON, "\r\n");
            u_flush(CON);
            de(0);
            st[7] = hb_n;
        }
        if (rx_busy) {
            uint8_t c = (uint8_t)(REG32(CON + U_DAT) & 0xFFu);
            g_last_rx = now;
            st[6]++;
            if (c == '\r' || c == '\n') {
                line[lp] = 0;
                handle(line);
                lp = 0;
            } else if (lp < 126) {
                line[lp++] = (char)c;
            }
        }
    }
}
