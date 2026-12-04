/* SOES HAL：本芯片的 ESC 是片内直连内存（0x400B0000），
 * 所以 ESC_read/ESC_write 就是 memcpy，不需要 SPI/并口时序。 */
#include <string.h>
#include "esc.h"
#include "esc_eep.h"
#include "ecat_slv.h"

#define ESC_MEM_BASE    0x400B0000u
#define ESC_ALEVENT     0x0220u

void ESC_read(uint16_t address, void *buf, uint16_t len)
{
    memcpy(buf, (const void *)(ESC_MEM_BASE + address), len);
    /* SOES 轮询模式在每次读时更新 ALevent（与 xmc4 HAL 一致） */
    ESCvar.ALevent = *(volatile uint16_t *)(ESC_MEM_BASE + ESC_ALEVENT);
}

void ESC_write(uint16_t address, void *buf, uint16_t len)
{
    memcpy((void *)(ESC_MEM_BASE + address), buf, len);
}

/* 板级初始化已经在 main 里做完，这里不需要重复 */
void ESC_init(const esc_cfg_t *cfg)
{
    (void)cfg;
}

void ESC_reset(void)
{
    /* 本板不做 ESC 硬复位；需要时由 main 的板级初始化负责 */
}

/* 本板有真实 AT24C32，主站通过 ESC 的 EEPROM 寄存器直接读，不走 SOES 的
 * EEPROM 模拟通道；这里给空实现满足链接，避免误用。 */
int8_t EEP_read(uint32_t addr, uint8_t *data, uint16_t size)
{
    (void)addr;
    memset(data, 0xFF, size);
    return 0;
}

int8_t EEP_write(uint32_t addr, uint8_t *data, uint16_t size)
{
    (void)addr; (void)data; (void)size;
    return 0;
}
