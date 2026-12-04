/**
 * system for N32H785 first-boot (M7 + 1MB TCM)
 * 只做两件事：配 TCM（0x04 = 512K ITCM + 512K DTCM）、配时钟（HSE 200MHz）。
 * 时钟值来自已验证的 v30/sysclk_100m，不碰 600MHz。
 *
 * ★ TCM 配置写完必须软件复位一次才生效，所以本函数可能"永远不会返回"：
 *   第一次启动：读到 cfg!=0x04 → 写 0x04 → 复位
 *   第二次启动：读到 cfg==0x04 → 直接返回，继续后面流程
 */
#include <stdint.h>

#define REG32(a)   (*(volatile uint32_t *)(a))

#define TCM_CFG_REG      0x51105280u
#define TCM_SIZE_VALUE   0x04u          /* 512K ITCM + 512K DTCM = 1MB TCM */

#define RCC_BASE         0x58030000u
/* ★ 修正：偏移用 v30 长期验证过的值。此前用 +0x00/+0x10/+0x14/+0xB4 全部错位，
   导致 PLL1 从未真正使能，CPU 跑在复位默认 HSI 时钟。
   SYSBUSDIV1=+0x40 已由手册 §RCC 确认。 */
#define PLL1CTRL1        (RCC_BASE + 0x00u)
#define PLL1CTRL2        (RCC_BASE + 0x04u)
#define SRCCTRL1         (RCC_BASE + 0x30u)
#define SYSBUSDIV1       (RCC_BASE + 0x40u)
#define PLL1DIV          (RCC_BASE + 0x34u)   /* SDK n32h7xx.h 权威定义 */
#define AHB5EN1          (RCC_BASE + 0xE4u)
#define AHB5EN2          (RCC_BASE + 0xE8u)

#define AIRCR            (0xE000ED0Cu)
#define AIRCR_SYSRESET   0x05FA0004u
#define VTOR             (0xE000ED08u)
#define FLASH_BASE       0x15000000u

uint32_t SystemCoreClock = 600000000u;   /* 标准工况满频，PLL1ADIV=1 */

static void delay(volatile uint32_t n) { while (n--) __asm__("nop"); }

/* 配 TCM；若刚写入则复位，复位后再次进入时直接返回 */
static void config_tcm(void)
{
    uint32_t cur = REG32(TCM_CFG_REG);

    if (cur != TCM_SIZE_VALUE) {
        REG32(TCM_CFG_REG) = TCM_SIZE_VALUE;
        __asm__ volatile("dsb sy" ::: "memory");
        delay(20000);
        REG32(AIRCR) = AIRCR_SYSRESET;   /* 复位使 TCM 配置生效 */
        __asm__ volatile("dsb sy; isb" ::: "memory");
        for (;;) { }                      /* 不会到这里 */
    }
    /* 已是目标值：直接返回 */
}

/* HSE 200MHz（复用 v30 已验证的 sysclk_100m 顺序）*/
static int clock_init(void)
{
    uint32_t v; int i;

    REG32(SRCCTRL1) |= (1u << 2);                     /* HSE on */
    for (i = 0; i < 100000 && !(REG32(SRCCTRL1) & (1u << 30)); i++) delay(10);
    if (!(REG32(SRCCTRL1) & (1u << 30))) return -1;

    v = REG32(PLL1CTRL1);
    REG32(PLL1CTRL1) = (v & ~0xFFFu) | 7u | (1u << 17); /* BWAJ=7, RST */
    REG32(PLL1CTRL2) = 0x60000u;                        /* HSE25 x 393216/16384 = 600MHz */
    REG32(PLL1CTRL1) |= (1u << 19) | (1u << 16);        /* LDOEN, PD */
    delay(200);
    REG32(PLL1CTRL1) &= ~(1u << 16);                    /* PD=0 */
    v = REG32(PLL1CTRL1);
    REG32(PLL1CTRL1) = (v & ~(0x3u << 28)) | (0x3u << 28); /* SRC=HSE */
    delay(100);
    REG32(PLL1CTRL1) &= ~(1u << 17);                    /* RST deassert */
    for (i = 0; i < 200000 && !(REG32(PLL1CTRL1) & (1u << 20)); i++) delay(10);
    if (!(REG32(PLL1CTRL1) & (1u << 20))) return -2;     /* PLL 未锁 */
    REG32(PLL1CTRL1) |= (1u << 18);                     /* EN */
    delay(200);

    /* ★ 标准工况满频的关键：PLL1ADIV=1（手册/官方模板值）。
       复位默认 ADIV=2 会把 600MHz 砍成 300MHz。
       ADIV 编码实测（2026-11-30）：0=4.7M(无效) 1=600M 2=300M 3=200M。
       不碰 M7HYPSEL/PLL2 —— 保持标准工况。 */
    v = REG32(PLL1DIV);
    REG32(PLL1DIV) = (v & ~(0x3Fu)) | 1u;          /* PLL1ADIV=1 → 600MHz */

    /* ★ 600MHz 稳定的关键：官方总线分频。CPU 600M 但 AXI/MSI 降频。
       实测（2026-11-30）：用 v30 的 0x200 → 几秒内 BusFault(IBUSERR+LSPERR) 心跳停；
       官方 0x01001100 (AXIHYPDIV=1,MSIDIV=1) → 30秒长稳 0 fault，主频 600.0~600.2MHz。 */
    REG32(SYSBUSDIV1) = 0x01001100u;
    v = REG32(SRCCTRL1);
    REG32(SRCCTRL1) = (v & ~(0x3u << 24)) | (0x3u << 24); /* SCLKSW=PLL1 */
    for (i = 0; i < 200000; i++) {
        if (((REG32(SRCCTRL1) >> 24) & 3u) == 3u) break;
        delay(10);
    }
    if (((REG32(SRCCTRL1) >> 24) & 3u) != 3u) return -3;
    return 0;
}

void SystemInit(void)
{
    /* FPU 开（CMSIS 标准做法） */
    __asm__ volatile(
        "ldr r0, =0xE000ED88\n"
        "ldr r1, [r0]\n"
        "orr r1, r1, #(0xF << 20)\n"
        "str r1, [r0]\n"
        "dsb sy\n"
        "isb\n"
        ::: "r0", "r1"
    );

    REG32(VTOR) = FLASH_BASE;         /* 向量表仍在 Flash（启动阶段） */

    config_tcm();                     /* 可能复位一次 */
    (void)clock_init();
}
