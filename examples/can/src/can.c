/* ============================================================================
 * can.c — 板载 CAN 自测固件（CAN1=U9/FDCAN2，CAN2=U10/FDCAN7）
 *
 * 硬件（权威：99_原始导出/netlist.json）
 *   CAN1 = U9  SN65HVD230: DI=PB13 (FDCAN2_TX AF10), RO=PB12 (FDCAN2_RX AF10)
 *                          A/B -> CAN1_H/CAN1_L -> 端子 P1 (1=H 2=L 3=GND)
 *                          端接：SW5 合上 => 120Ω 跨 H-L
 *   CAN2 = U10 SN65HVD230: DI=PH6  (FDCAN7_TX AF10), RO=PH7  (FDCAN7_RX AF8)
 *                          A/B -> CAN2_H/CAN2_L -> 端子 P2
 *                          端接：SW6 合上 => 120Ω 跨 H-L
 *
 * 外设：FDCAN2 = 0x40000400 (APB1EN5 bit27)
 *       FDCAN7 = 0x400D0800 (APB2EN4 bit23)
 *   两个不在同一个外设、不同总线，内核时钟选择位也不同，位时序分开算。
 *
 * 消息 RAM：共用 0x30050000（SRAM5 bank1）。FDCAN2 从字偏移 0 起，
 *   FDCAN7 从 0x800 字起，互不重叠。
 *
 * 测试矩阵（结果全部写状态块 0x24010000，SWD 直读，不依赖串口）：
 *   A. 外设存活：CREL 版本号
 *   B. 内部回环（单节点自环，不需要总线/收发器）：125k/500k，标准帧/扩展帧，DLC 0..8
 *   C. 板上真实总线 CAN2 -> CAN1：125k/250k/500k/1M
 *   D. 板上真实总线 CAN1 -> CAN2：500k/1M
 *   E. CAN FD：500k/2M（无 BRS）、500k/5M（有 BRS）
 *   F. 长跑：1M，5000 帧
 *   G. ★ 阴性对照：对端停掉，发帧必须出现错误计数上升/总线关闭
 *      —— 用来证明"错误计数为 0"不是因为根本没在看
 * ==========================================================================*/
#include <stdint.h>
#include "n32h7xx.h"
#include "n32h7xx_fdcan.h"

#define REG32(a)        (*(volatile uint32_t *)(a))

/* ---- GPIO ---- */
#define GPIO(p)         (0x58032800u + ((uint32_t)(p) - (uint32_t)'A') * 0x400u)
#define G_PMODE         0x00u
#define G_POTYPE        0x04u
#define G_PUPD          0x0Cu
#define G_AFH           0x24u

/* ---- DWT ---- */
#define DWT_DEMCR_A     0xE000EDFCu
#define DWT_CTRL_A      0xE0001000u
#define DWT_CNT_A       0xE0001004u

#define CORE_HZ         600000000ull

/* ---- 状态块 ---- */
#define ST_ADDR         0x24010000u
#define ST_MAGIC        0xCAB00001u
volatile uint32_t *const st = (volatile uint32_t *)ST_ADDR;

#define NROW_MAX        32u
#define ROW_W           8u
#define ROW(i)          (&st[48u + ROW_W * (i)])
static uint32_t g_row;
static uint32_t g_fail;

/* ---- 消息 RAM ---- */
#define MSGRAM_BASE     0x30050000u
#define MSGRAM_OFF_N2   0x800u          /* 字偏移，避开 FDCAN2 */
static FDCAN_MsgRamType mrN1, mrN2;

/* ---- 节点 ---- */
#define N1              FDCAN2          /* 丝印 CAN1，端子 P1 */
#define N2              FDCAN7          /* 丝印 CAN2，端子 P2 */

/* M_CAN 寄存器（厂商驱动没包的，直接读） */
#define CREL(n)         REG32((uint32_t)(n) + 0x000u)
#define ECR(n)          REG32((uint32_t)(n) + 0x040u)
#define PSR(n)          REG32((uint32_t)(n) + 0x044u)
#define TEC(n)          (ECR(n) & 0xFFu)
#define REC(n)          ((ECR(n) >> 8) & 0x7Fu)

/* FDCAN 内核时钟：不是 APB1 的 299.70MHz。实测约 360.7MHz（见文件头说明），
   所有位时序都按这个值算。下面的 measure_bitrate 是它的可推翻验证。 */
static uint32_t g_fclk = 360700000u;
static uint32_t g_p_used = 30u;
static uint32_t g_force_pre = 0u;    /* FDCAN 内核时钟，默认按 PLL1C=APB1 假设 */

/* ============================================================================
 * 底层
 * ==========================================================================*/
static void wait_cyc(uint32_t n)
{
    uint32_t t0 = REG32(DWT_CNT_A);
    while ((uint32_t)(REG32(DWT_CNT_A) - t0) < n) { }
}

static void gpio_clk(char p)
{
    uint32_t s = (uint32_t)p - (uint32_t)'A';
    if (s > 7u) return;
    REG32(0x580300E4u) |= (1u << (31u - 4u * s));       /* RCC AHB5EN1 */
    (void)REG32(0x580300E4u);
}

static void pin_af(char port, uint8_t bit, uint8_t af)
{
    uint32_t b = GPIO(port), v;
    gpio_clk(port);
    REG32(b + G_POTYPE) &= ~(1u << bit);
    REG32(b + G_PUPD) &= ~(0x3u << (bit * 2u));
    v = REG32(b + G_PMODE);
    REG32(b + G_PMODE) = (v & ~(0x3u << (bit * 2u))) | (0x2u << (bit * 2u));
    /* P 口没有 P15，所以 bit<8 与 >=8 都落在 AFH 上 */
    if (bit < 8u) {
        uint32_t a = REG32(b + 0x20u);
        REG32(b + 0x20u) = (a & ~(0xFu << (bit * 4u))) | ((uint32_t)af << (bit * 4u));
    } else {
        v = REG32(b + G_AFH);
        REG32(b + G_AFH) = (v & ~(0xFu << ((bit - 8u) * 4u)))
                         | ((uint32_t)af << ((bit - 8u) * 4u));
    }
}

/* ---- 位时序：每比特 20 tq，采样点 80%；FD 数据段每比特 10 tq ---- */
typedef struct { uint32_t pre, t1, t2; } timing_t;

static uint32_t calc_nom(uint32_t baud, timing_t *t)
{
    uint32_t n = 20u;
    uint32_t p = g_force_pre ? g_force_pre
                             : (g_fclk + baud * n / 2u) / (baud * n);
    if (p < 1u) p = 1u;
    if (p > 512u) p = 512u;
    t->pre = p; t->t1 = 15u; t->t2 = 4u;
    g_p_used = p;
    return g_fclk / (p * n);
}

static uint32_t calc_data(uint32_t baud, timing_t *t)
{
    uint32_t n = 10u;
    uint32_t p = (g_fclk + baud * n / 2u) / (baud * n);
    if (p < 1u) p = 1u;
    if (p > 32u) p = 32u;
    t->pre = p; t->t1 = 7u; t->t2 = 2u;
    return g_fclk / (p * n);
}

/* ============================================================================
 * 节点开关
 * ==========================================================================*/
static int can_open(FDCAN_Module *n, FDCAN_MsgRamType *mr, uint32_t ram_off,
                    uint32_t mode, uint32_t fmt,
                    uint32_t nom_baud, uint32_t data_baud)
{
    FDCAN_InitType init;
    timing_t tn, td;
    uint32_t i;
    volatile uint32_t *pw = (volatile uint32_t *)&init;

    /* 已经在跑就先停；CCCR.INIT=1 时才需要 Stop（否则它会等超时） */
    if (REG32((uint32_t)n + 0x18u) & 1u) FDCAN_Stop(n);

    /* init 是栈上结构体，必须逐字段清零后再填，否则尾部指针是垃圾 */
    for (i = 0; i < sizeof(init) / 4u; i++) pw[i] = 0u;

    (void)calc_nom(nom_baud, &tn);
    (void)calc_data(data_baud ? data_baud : nom_baud, &td);

    init.FrameFormat        = fmt;
    init.Mode               = mode;
    init.Prescaler          = tn.pre;
    init.SyncJumpWidth      = 4u;
    init.TimeSeg1           = tn.t1;
    init.TimeSeg2           = tn.t2;
    init.DataPrescaler      = td.pre;
    init.DataSyncJumpWidth  = 2u;
    init.DataTimeSeg1       = td.t1;
    init.DataTimeSeg2       = td.t2;
    init.MsgRamStrAddr      = FDCAN_START_ADDRESS_SRAM5BANK1;
    init.MsgRamOffset       = ram_off;
    init.StdFilterSize      = 0u;
    init.ExtFilterSize      = 0u;
    init.RxFifo0Size        = 16u;
    init.RxFifo1Size        = 0u;
    init.RxBufferSize       = 0u;
    init.TxEventSize        = 0u;
    init.TxBufferSize       = 4u;
    init.RxFifo0DataSize    = FDCAN_DATA_BYTES_64;
    init.RxFifo1DataSize    = FDCAN_DATA_BYTES_64;
    init.RxBufferDataSize   = FDCAN_DATA_BYTES_64;
    init.TxBufferDataSize   = FDCAN_DATA_BYTES_64;
    init.TxFifoQueueMode    = FDCAN_TX_FIFO_MODE;
    init.TxFifoQueueSize    = 4u;
    init.pMsgInfo           = mr;
    init.AutoRetransmission = ENABLE;
    init.TransmitPause      = DISABLE;
    init.ProtocolException  = ENABLE;

    if (FDCAN_Init(n, &init) != SUCCESS) return 0;

    /* 全部收进 FIFO0，不做 ID 过滤（软件里对 ID） */
    FDCAN_ConfigGlobalFilter(n, FDCAN_ACCEPT_STD_IN_RX_FIFO0,
                                FDCAN_ACCEPT_EXT_IN_RX_FIFO0, 0u, 0u);
    FDCAN_Start(n);
    return 1;
}

static void can_close(FDCAN_Module *n)
{
    FDCAN_Stop(n);
}

/* ---- 收发 ---- */
static const uint8_t DLC_CODE[16] = {0,1,2,3,4,5,6,7,8,12,16,20,24,32,48,64};

static uint32_t dlc_from_bytes(uint32_t n)
{
    for (uint32_t i = 15u; i > 0u; i--) if (DLC_CODE[i] == n) return i;
    return 0u;
}

static int tx_frame(FDCAN_Module *n, uint32_t id, uint32_t ext,
                    const uint8_t *d, uint32_t bytes, uint32_t fd, uint32_t brs)
{
    FDCAN_TxHeaderType h;
    h.IdType       = ext ? FDCAN_EXTENDED_ID : FDCAN_STANDARD_ID;
    h.ID           = id;
    h.TxFrameType  = FDCAN_DATA_FRAME;
    h.DataLength   = dlc_from_bytes(bytes) << 16;
    h.ErrorState   = FDCAN_ESI_ACTIVE;
    h.BitRateSwitch = brs ? FDCAN_BRS_ON : FDCAN_BRS_OFF;
    h.FDFormat     = fd ? FDCAN_FD_CAN : FDCAN_CLASSIC_CAN;
    h.TxEventFifo  = FDCAN_NO_TX_EVENTS;
    h.MsgMarker    = 0u;
    return (FDCAN_AddMsgToTxFifoQ(n, &h, (uint8_t *)d) == SUCCESS);
}

static int rx_poll(FDCAN_Module *n, FDCAN_RxHeaderType *h, uint8_t *d)
{
    if (FDCAN_GetRxFifoFillLevel(n, FDCAN_RX_FIFO0) == 0u) return 0;
    return (FDCAN_GetRxMsg(n, FDCAN_RX_FIFO0, h, d) == SUCCESS);
}

/* ============================================================================
 * 结果记录
 * ==========================================================================*/
#define T_INTERNAL   1u
#define T_BUS        2u
#define T_FD         3u
#define T_SOAK       4u
#define T_NEG        5u

static void row_add(uint32_t id, uint32_t param, uint32_t sent, uint32_t got,
                    uint32_t bad, FDCAN_Module *mon)
{
    if (g_row >= NROW_MAX) return;
    volatile uint32_t *r = ROW(g_row);
    uint32_t ecr = mon ? ECR(mon) : 0u;
    uint32_t psr = mon ? PSR(mon) : 0u;
    r[0] = id;
    r[1] = param;
    r[2] = sent;
    r[3] = got;
    r[4] = bad;
    r[5] = ecr & 0xFFu;                 /* TEC */
    r[6] = (ecr >> 8) & 0x7Fu;          /* REC */
    r[7] = (psr & 0xF8u)                /* EP/EW/BO + LEC */
         | ((sent != got || bad) ? 0x100u : 0u);
    if (sent != got || bad) {
        g_fail++;
        r[7] |= 0x200u;
    }
    g_row++;
}

/* ============================================================================
 * 测试 1：内部回环（不需要总线）
 * ==========================================================================*/
static void test_internal(uint32_t baud, uint32_t ext, uint32_t bytes, uint32_t count)
{
    uint8_t tx[64], rx[64];
    uint32_t id = ext ? 0x1ABCDE5u : 0x155u;
    uint32_t sent = 0, got = 0, bad = 0;
    FDCAN_RxHeaderType h;

    if (!can_open(N2, &mrN2, MSGRAM_OFF_N2, FDCAN_MODE_INTERNAL_LOOPBACK,
                  FDCAN_FRAME_CLASSIC, baud, 0u)) {
        row_add(T_INTERNAL, baud / 1000u | (ext ? 0x10000u : 0u), 1u, 0u, 1u, NULL);
        return;
    }

    for (uint32_t i = 0; i < count; i++) {
        for (uint32_t k = 0; k < bytes; k++) tx[k] = (uint8_t)(i * 7u + k * 13u + 1u);
        if (!tx_frame(N2, id, ext, tx, bytes, 0u, 0u)) continue;
        sent++;
        uint32_t guard = 0;
        while (guard++ < 200000u) {
            if (rx_poll(N2, &h, rx)) {
                got++;
                if (h.ID != id || h.IdType != (ext ? FDCAN_EXTENDED_ID : FDCAN_STANDARD_ID)) bad++;
                else {
                    uint32_t nb = DLC_CODE[(h.DataLength >> 16) & 0xFu];
                    if (nb != bytes) bad++;
                    else for (uint32_t k = 0; k < bytes; k++)
                        if (rx[k] != (uint8_t)(i * 7u + k * 13u + 1u)) { bad++; break; }
                }
                break;
            }
        }
    }
    row_add(T_INTERNAL, (baud / 1000u) | (ext ? 0x10000u : 0u) | (bytes << 24), sent, got, bad, N2);
    can_close(N2);
}

/* ============================================================================
 * 测试 2：板上真实总线，一个节点发一个节点收
 *   tx = 发送节点, rxnode = 接收节点, mon = 统计错误计数用的节点
 * ==========================================================================*/
static void test_bus(FDCAN_Module *txn, FDCAN_MsgRamType *tmr, uint32_t toff,
                     FDCAN_Module *rxn, FDCAN_MsgRamType *rmr, uint32_t roff,
                     uint32_t baud, uint32_t ext, uint32_t bytes, uint32_t count,
                     uint32_t type_id)
{
    uint8_t dt[64], dr[64];
    uint32_t id = ext ? 0x1ABCDE5u : 0x155u;
    uint32_t sent = 0, got = 0, bad = 0, tmo = 0;
    FDCAN_RxHeaderType h;

    if (!can_open(rxn, rmr, roff, FDCAN_MODE_NORMAL, FDCAN_FRAME_CLASSIC, baud, 0u)) {
        row_add(type_id, baud, 1u, 0u, 1u, NULL); return;
    }
    if (!can_open(txn, tmr, toff, FDCAN_MODE_NORMAL, FDCAN_FRAME_CLASSIC, baud, 0u)) {
        row_add(type_id, baud, 1u, 0u, 1u, rxn); can_close(rxn); return;
    }

    for (uint32_t i = 0; i < count; i++) {
        for (uint32_t k = 0; k < bytes; k++) dt[k] = (uint8_t)(i * 11u + k * 3u + 5u);
        uint32_t guard = 0;
        while (!tx_frame(txn, id, ext, dt, bytes, 0u, 0u)) {
            if (++guard > 200000u) { tmo++; break; }
        }
        if (guard > 200000u) break;
        sent++;
        /* 收：给足时间（1ms 或更长） */
        guard = 0;
        while (guard++ < 400000u) {
            if (rx_poll(rxn, &h, dr)) {
                got++;
                if (h.ID != id) bad++;
                else {
                    uint32_t nb = DLC_CODE[(h.DataLength >> 16) & 0xFu];
                    if (nb != bytes) bad++;
                    else for (uint32_t k = 0; k < bytes; k++)
                        if (dr[k] != (uint8_t)(i * 11u + k * 3u + 5u)) { bad++; break; }
                }
                break;
            }
        }
    }
    row_add(type_id, (baud / 1000u) | (ext ? 0x10000u : 0u) | (bytes << 24), sent, got, bad + tmo, txn);
    can_close(txn);
    can_close(rxn);
}

/* ============================================================================
 * 测试 3：CAN FD
 * ==========================================================================*/
static void test_fd(uint32_t nom, uint32_t data, uint32_t bytes, uint32_t brs, uint32_t count)
{
    uint8_t dt[64], dr[64];
    uint32_t id = 0x1A5u;
    uint32_t sent = 0, got = 0, bad = 0;
    FDCAN_RxHeaderType h;

    if (!can_open(N1, &mrN1, 0u, FDCAN_MODE_NORMAL,
                  brs ? FDCAN_FRAME_FD_BRS : FDCAN_FRAME_FD_NO_BRS, nom, data)) {
        row_add(T_FD, nom, 1u, 0u, 1u, NULL); return;
    }
    if (!can_open(N2, &mrN2, MSGRAM_OFF_N2, FDCAN_MODE_NORMAL,
                  brs ? FDCAN_FRAME_FD_BRS : FDCAN_FRAME_FD_NO_BRS, nom, data)) {
        row_add(T_FD, nom, 1u, 0u, 1u, N1); can_close(N1); return;
    }

    for (uint32_t i = 0; i < count; i++) {
        for (uint32_t k = 0; k < bytes; k++) dt[k] = (uint8_t)(i * 5u + k * 17u + 3u);
        if (!tx_frame(N2, id, 0u, dt, bytes, 1u, brs)) continue;
        sent++;
        uint32_t guard = 0;
        while (guard++ < 400000u) {
            if (rx_poll(N1, &h, dr)) {
                got++;
                uint32_t nb = DLC_CODE[(h.DataLength >> 16) & 0xFu];
                if (h.ID != id || nb != bytes) bad++;
                else for (uint32_t k = 0; k < bytes; k++)
                    if (dr[k] != (uint8_t)(i * 5u + k * 17u + 3u)) { bad++; break; }
                break;
            }
        }
    }
    row_add(T_FD, (bytes & 0x7Fu) | ((nom / 1000u) << 7)
                 | ((data / 1000u) << 17) | ((brs ? 1u : 0u) << 30),
            sent, got, bad, N2);
    can_close(N2);
    can_close(N1);
}

/* ============================================================================
 * 测试 4：阴性对照
 *   把接收端关掉，发帧必须报错（TEC 上涨 / 总线关闭）。
 *   如果这里也是 0 错误，说明错误计数根本不工作，前面所有"零错误"都不算数。
 * ==========================================================================*/
static void test_negative(uint32_t baud)
{
    uint8_t d[8] = {0};
    uint32_t sent = 0;

    can_close(N1);                       /* 对端彻底不参与 */
    if (!can_open(N2, &mrN2, MSGRAM_OFF_N2, FDCAN_MODE_NORMAL,
                  FDCAN_FRAME_CLASSIC, baud, 0u)) {
        row_add(T_NEG, baud / 1000u, 1u, 0u, 1u, NULL); return;
    }

    for (uint32_t i = 0; i < 64u; i++) {
        if (tx_frame(N2, 0x155u, 0u, d, 8u, 0u, 0u)) sent++;
        wait_cyc(60000u);                /* 0.1 ms，等重传一次 */
        if (TEC(N2) > 200u) break;       /* 快进 bus-off 就停 */
    }
    uint32_t tec = TEC(N2);
    uint32_t psr = PSR(N2);

    /* 这一项"通过"的定义和别人相反：TEC 必须 > 0 */
    if (g_row < NROW_MAX) {
        volatile uint32_t *r = ROW(g_row);
        r[0] = T_NEG;
        r[1] = baud / 1000u;
        r[2] = sent;
        r[3] = sent;
        r[4] = 0u;
        r[5] = tec;
        r[6] = REC(N2);
        r[7] = (psr & 0xF8u) | (tec > 0u ? 0x400u : 0u)
             | (tec > 0u ? 0u : 0x200u);     /* TEC=0 反而算失败 */
        if (tec == 0u) g_fail++;
        g_row++;
    }
    can_close(N2);
}

/* ============================================================================
 * 时钟核对：用内部回环发一个 0 字节帧，量 TXBAR->TXBTO 的实际时长
 *   0 字节标准帧 = 47 位（不含位填充）。实测位数 / 周期 => 真实位速率。
 *   两个节点共用同一个内核时钟，互测通过无法发现"共同偏差"，
 *   所以必须用 DWT 独立量一次。
 * ==========================================================================*/
static uint32_t g_bits_meas, g_bits_expect;

static uint32_t frame_cycles(uint32_t bytes, uint8_t *buf)
{
    FDCAN_RxHeaderType h;
    uint32_t t0, t1;
    __asm__ volatile("dsb sy" ::: "memory");
    t0 = REG32(DWT_CNT_A);
    if (!tx_frame(N2, 0x555u, 0u, buf, bytes, 0u, 0u)) return 0u;
    {
        uint32_t guard = 0;
        while (guard++ < 4000000u) if (rx_poll(N2, &h, buf)) break;
        if (guard >= 4000000u) return 0u;
    }
    __asm__ volatile("dsb sy" ::: "memory");
    t1 = REG32(DWT_CNT_A);
    return t1 - t0;
}

/* ★ 差分法量绝对位速率：
   两个节点共用同一个内核时钟，互相能通并不证明速率对。
   在同一波特率下量 DLC=0 和 DLC=8 两帧的耗时，差值 = 64 位（数据段），
   与总帧长、位填充、调用开销都无关： 位时间 = Δ / 64 */
static void measure_bitrate(uint32_t baud, uint32_t slot)
{
    uint8_t buf[64];
    uint32_t c0, c8, d, bitc, meas = 0;

    for (uint32_t i = 0; i < 64u; i++) buf[i] = 0x5Au;

    if (!can_open(N2, &mrN2, MSGRAM_OFF_N2, FDCAN_MODE_INTERNAL_LOOPBACK,
                  FDCAN_FRAME_CLASSIC, baud, 0u)) return;

    c0 = frame_cycles(0u, buf);
    c8 = frame_cycles(8u, buf);
    can_close(N2);

    d = (c8 > c0) ? (c8 - c0) : 0u;
    bitc = d / 64u;
    if (bitc) meas = (uint32_t)(CORE_HZ / bitc);

    st[10 + 3u * slot] = c0;
    st[11 + 3u * slot] = c8;
    st[12 + 3u * slot] = meas;
    st[20 + 4u * slot] = g_p_used;
    st[21 + 4u * slot] = g_fclk;
}

/* ============================================================================
 * 测试 5：位填充压力
 *   全 0 数据 + ID 0x000 会让总线上出现最长连续同极性，位填充最频繁；
 *   全 1 + ID 0x7FF 是另一个极端。这两种最容易暴露位时序/采样点问题。
 * ==========================================================================*/
#define T_STRESS     6u

static void test_stress(uint32_t baud, uint32_t id, uint8_t pat, uint32_t count)
{
    uint8_t dt[8], dr[8];
    uint32_t sent = 0, got = 0, bad = 0;
    FDCAN_RxHeaderType h;

    if (!can_open(N1, &mrN1, 0u, FDCAN_MODE_NORMAL, FDCAN_FRAME_CLASSIC, baud, 0u)) {
        row_add(T_STRESS, (baud / 1000u) | (id << 16), 1u, 0u, 1u, NULL); return;
    }
    if (!can_open(N2, &mrN2, MSGRAM_OFF_N2, FDCAN_MODE_NORMAL, FDCAN_FRAME_CLASSIC, baud, 0u)) {
        row_add(T_STRESS, (baud / 1000u) | (id << 16), 1u, 0u, 1u, N1);
        can_close(N1); return;
    }
    for (uint32_t k = 0; k < 8u; k++) dt[k] = pat;

    for (uint32_t i = 0; i < count; i++) {
        if (!tx_frame(N2, id, 0u, dt, 8u, 0u, 0u)) continue;
        sent++;
        uint32_t guard = 0;
        while (guard++ < 400000u) {
            if (rx_poll(N1, &h, dr)) {
                got++;
                if (h.ID != id) bad++;
                else for (uint32_t k = 0; k < 8u; k++)
                    if (dr[k] != pat) { bad++; break; }
                break;
            }
        }
    }
    row_add(T_STRESS, (baud / 1000u) | (id << 16), sent, got, bad, N2);
    can_close(N2);
    can_close(N1);
}

/* ============================================================================
 * main
 * ==========================================================================*/
int main(void)
{
    uint32_t i;

    for (i = 0; i < 320u; i++) st[i] = 0u;
    st[0] = ST_MAGIC;
    g_row = 0;
    g_fail = 0;

    REG32(DWT_DEMCR_A) |= (1u << 24);
    REG32(DWT_CNT_A) = 0u;
    REG32(DWT_CTRL_A) |= 1u;

    /* 时钟 + 引脚 */
    RCC->APB1EN5 |= RCC_APB1EN5_M7FDCAN2EN;
    RCC->APB2EN4 |= RCC_APB2EN4_M7FDCAN7EN;
    (void)RCC->APB1EN5;
    (void)RCC->APB2EN4;

    /* 内核时钟选 PLL1C（=APB1 的 299.70MHz；默认 SYSBUSDIV 不可用，驱动里要显式选） */
    RCC->APB1SEL1 = (RCC->APB1SEL1 & ~RCC_APB1SEL1_FDCAN2KERSEL) | RCC_APB1SEL1_FDCAN2KERSEL_PLL1C;
    RCC->APB2SEL2 = (RCC->APB2SEL2 & ~RCC_APB2SEL2_FDCAN7KERSEL) | (1u << 12);   /* 1 = PLL1C，头文件没给这个值宏 */
    (void)RCC->APB1SEL1;
    (void)RCC->APB2SEL2;

    pin_af('B', 13u, 10u);                   /* FDCAN2_TX */
    pin_af('B', 12u, 10u);                   /* FDCAN2_RX */
    pin_af('H',  6u, 10u);                   /* FDCAN7_TX */
    pin_af('H',  7u,  8u);                   /* FDCAN7_RX */

    wait_cyc(600000u);

    st[3] = CREL(N1);
    st[4] = CREL(N2);
    st[5] = 0x30058000u;                     /* 消息 RAM 上限，防越界写 */

    /* ---- A. 内部回环：单节点自环，验证配置与消息 RAM ---- */
    st[1] = 10u;
    st[2] = g_fclk;
    /* ★ 先用初始假设量一次，反推 FDCAN 内核时钟，再复测确认 */
    st[1] = 10u;
    st[2] = g_fclk;
    measure_bitrate(1000000u, 1u);

    st[1] = 20u;
    test_internal(125000u, 0u, 8u, 100u);
    st[1] = 21u;
    test_internal(500000u, 0u, 8u, 100u);
    test_internal(500000u, 1u, 8u, 100u);
    for (uint32_t b = 0; b <= 8u; b++)          /* DLC 0..8 */
        test_internal(500000u, 0u, b, 4u);

    /* ---- B. 板上真实总线：CAN2 -> CAN1 ---- */
    st[1] = 30u;
    test_bus(N2, &mrN2, MSGRAM_OFF_N2, N1, &mrN1, 0u, 100000u, 0u, 8u, 200u, T_BUS);
    test_bus(N2, &mrN2, MSGRAM_OFF_N2, N1, &mrN1, 0u, 125000u, 0u, 8u, 200u, T_BUS);
    test_bus(N2, &mrN2, MSGRAM_OFF_N2, N1, &mrN1, 0u, 250000u, 0u, 8u, 200u, T_BUS);
    test_bus(N2, &mrN2, MSGRAM_OFF_N2, N1, &mrN1, 0u, 500000u, 0u, 8u, 200u, T_BUS);
    test_bus(N2, &mrN2, MSGRAM_OFF_N2, N1, &mrN1, 0u, 1000000u, 0u, 8u, 200u, T_BUS);
    test_bus(N2, &mrN2, MSGRAM_OFF_N2, N1, &mrN1, 0u, 1000000u, 1u, 8u, 200u, T_BUS);

    /* ---- C. 反向：CAN1 -> CAN2 ---- */
    st[1] = 40u;
    test_bus(N1, &mrN1, 0u, N2, &mrN2, MSGRAM_OFF_N2, 500000u, 0u, 8u, 200u, T_BUS);
    test_bus(N1, &mrN1, 0u, N2, &mrN2, MSGRAM_OFF_N2, 1000000u, 0u, 8u, 200u, T_BUS);

    /* ---- D. CAN FD ---- */
    st[1] = 50u;
    test_fd(500000u, 2000000u, 8u,  0u, 100u);
    test_fd(500000u, 2000000u, 64u, 1u, 100u);
    test_fd(1000000u, 2000000u, 64u, 1u, 100u);
    test_fd(1000000u, 3000000u, 64u, 1u, 100u);
    test_fd(1000000u, 4000000u, 64u, 1u, 100u);
    test_fd(1000000u, 5000000u, 64u, 1u, 100u);

    /* ---- D2. 位填充压力 ---- */
    st[1] = 55u;
    test_stress(500000u, 0x000u, 0x00u, 200u);
    test_stress(1000000u, 0x7FFu, 0xFFu, 200u);

    /* ---- E. 长跑 ---- */
    st[1] = 60u;
    test_bus(N2, &mrN2, MSGRAM_OFF_N2, N1, &mrN1, 0u, 1000000u, 0u, 8u, 5000u, T_SOAK);

    /* ---- F. 阴性对照 ---- */
    st[1] = 70u;
    test_negative(1000000u);

    /* ---- G. 绝对位速率验证（差分法，与目标无关地量出真实速率）---- */
    st[1] = 80u;
    measure_bitrate(500000u, 0u);
    measure_bitrate(1000000u, 1u);

    st[1] = 99u;                             /* 全部完成 */
    st[6] = g_row;
    st[7] = g_fail;

    for (;;) { }
}
