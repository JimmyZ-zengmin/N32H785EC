/* SOEM 主站：把 SOES 从站推到 OP，并做 1000 周期过程数据交换。
 * 输出 0x7000 LED（1 字节），输入 0x6000 button+encoder（5 字节）。
 *
 * 编译：tools\build_op_test.bat
 */
#include <stdio.h>
#include <string.h>
#include "soem/soem.h"

static uint8 IOmap[4096];
static ecx_contextt ctx;

int main(int argc, char *argv[])
{
    int i, wkc, ok = 0;
    uint8 out = 0;

    if (argc < 2) {
        printf("usage: soem_op_test <ifname>\n");
        return 1;
    }
    memset(&ctx, 0, sizeof(ctx));

    if (!ecx_init(&ctx, argv[1])) {
        printf("ecx_init failed\n");
        return 2;
    }
    if (ecx_config_init(&ctx) <= 0) {
        printf("no slaves\n");
        return 3;
    }
    ecx_config_map_group(&ctx, IOmap, 0);
    ecx_configdc(&ctx);

    printf("slaves=%d, outputs=%d bytes, inputs=%d bytes\n",
           ctx.slavecount,
           ctx.slavelist[0].Obytes, ctx.slavelist[0].Ibytes);

    /* SAFEOP */
    ctx.slavelist[0].state = EC_STATE_SAFE_OP;
    printf("writestate SAFEOP ret=%d\n", ecx_writestate(&ctx, 0));
    for (i = 0; i < 10; i++) {
        osal_usleep(100000);
        ecx_readstate(&ctx);
        printf("  poll %d: state=0x%02X alcode=0x%04X\n",
               i, ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode);
        if (ctx.slavelist[1].state == EC_STATE_SAFE_OP) break;
    }
    printf("after SAFEOP request: state=0x%02X alcode=0x%04X\n",
           ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode);

    /* OP：转换期间要持续发过程数据，否则看门狗会超时 */
    ctx.slavelist[0].state = EC_STATE_OPERATIONAL;
    ecx_writestate(&ctx, 0);
    for (i = 0; i < 50; i++) {
        ecx_send_processdata(&ctx);
        ecx_receive_processdata(&ctx, EC_TIMEOUTRET);
        osal_usleep(10000);
        ecx_readstate(&ctx);
        if (ctx.slavelist[1].state == EC_STATE_OPERATIONAL) break;
    }
    printf("after OP request:     state=0x%02X alcode=0x%04X (tries=%d)\n",
           ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode, i);

    if (ctx.slavelist[1].state != EC_STATE_OPERATIONAL) {
        printf("not operational, abort\n");
        return 4;
    }

    /* 1000 周期过程数据：LED 1Hz 翻转，读回 encoder */
    for (i = 0; i < 1000; i++) {
        if ((i % 500) == 0) {
            out ^= 0x01;
            ctx.slavelist[1].outputs[0] = out;
        }
        ecx_send_processdata(&ctx);
        wkc = ecx_receive_processdata(&ctx, EC_TIMEOUTRET);
        if (wkc >= 3) ok++;
        osal_usleep(1000);
    }

    printf("cycles ok=%d/1000, last WKC=%d\n", ok, wkc);
    printf("inputs:");
    for (i = 0; i < ctx.slavelist[1].Ibytes; i++) {
        printf(" %02X", ctx.slavelist[1].inputs[i]);
    }
    printf("\nstate=0x%02X alcode=0x%04X\n",
           ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode);

    ctx.slavelist[0].state = EC_STATE_INIT;
    ecx_writestate(&ctx, 0);
    ecx_close(&ctx);
    return (ok > 900) ? 0 : 5;
}
