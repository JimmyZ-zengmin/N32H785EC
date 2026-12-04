/* 预编译 soem.lib 引用了 ucrt 的 timespec64_get，本机 SDK 没导出。
 * 给调试工具补桩。 */
#include <string.h>

static int ts64_stub(int clock_id, void *ts)
{
    (void)clock_id;
    if (ts) memset(ts, 0, 16);
    return 0;
}
void *__imp__timespec64_get = (void *)ts64_stub;
