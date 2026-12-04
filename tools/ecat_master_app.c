/* 通用 EtherCAT 链路测试主站（SOEM）。
 *
 * 目标：不绑定任何私有协议，对任意标准从站做
 *   - SII / SM / FMMU 配置
 *   - INIT → PREOP → SAFEOP → OP
 *   - 固定周期过程数据交换，统计 WKC / 周期抖动 / 状态
 *   - 可选故障注入：主站停发，观察从站看门狗与恢复
 *
 * 用法：
 *   ecat_master_app.exe <ifname> [cycle_us] [seconds]
 *                       [--out HEX] [--drop-at s] [--drop-ms ms]
 *
 * 默认 1000 us、10 s。CSV 写到 data/ecat/。
 */
#include "soem/soem.h"      /* 必须先于 windows.h：它带 winsock2 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <direct.h>
#include <windows.h>

static uint8 IOmap[4096];
static ecx_contextt ctx;
static FILE *csv;

static int64_t qpc_now(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

static void print_counters(const char *tag, const uint8 *c)
{
    printf("%s: 0300=%u 0301=%u 030C=%u 030D=%u\n",
           tag, c[0x00], c[0x01], c[0x0C], c[0x0D]);
}

int main(int argc, char *argv[])
{
    int i, wkc, cycle_us = 1000, seconds = 10;
    long long cycles;
    int drop_at_s = -1, drop_ms = 0;
    int wkc_err = 0, late = 0, state_err = 0;
    int fault_seen = 0, recovered = 0;
    int out_byte = 0;
    int no_csv = 0;
    int64_t freq, period, deadline, t0, max_jitter = 0, sum_jitter = 0;
    char path[256];
    char errpath[256];
    FILE *errcsv = NULL;
    int err_rows = 0;
    char ifname[1024] = {0};
    time_t now;
    uint8 in_first[16], in_last[16];
    uint8 ctr_start[16], ctr_end[16];
    int inbytes;

    if (argc < 2) {
        printf("usage: %s <ifname|auto> [cycle_us] [seconds] [--out HEX] "
               "[--drop-at s] [--drop-ms ms] [--no-csv]\n"
               "  --no-csv disables the full per-cycle CSV; an error-only CSV is still written.\n",
               argv[0]);
        return 1;
    }

    if (!strcmp(argv[1], "auto")) {
        /* 优先 Ethernet/Realtek/Intel，跳过 Wi-Fi/虚拟/回环 */
        ec_adaptert *head = ec_find_adapters(), *a;
        int pass;
        for (pass = 0; pass < 2 && !ifname[0]; pass++) {
            for (a = head; a; a = a->next) {
                if (strstr(a->desc, "Wi-Fi") || strstr(a->desc, "WLAN") ||
                    strstr(a->desc, "Virtual") || strstr(a->desc, "Loopback") ||
                    strstr(a->desc, "WAN Miniport") || strstr(a->desc, "Teredo"))
                    continue;
                if (pass == 0 &&
                    !(strstr(a->desc, "Ethernet") || strstr(a->desc, "Realtek") ||
                      strstr(a->desc, "Intel")))
                    continue;
                strncpy(ifname, a->name, sizeof(ifname) - 1);
                printf("auto iface: %s\n            (%s)\n", a->name, a->desc);
                break;
            }
        }
        ec_free_adapters(head);
        if (!ifname[0]) {
            printf("no usable Ethernet adapter found\n");
            return 2;
        }
    } else {
        strncpy(ifname, argv[1], sizeof(ifname) - 1);
    }
    if (argc > 2) cycle_us = atoi(argv[2]);
    if (argc > 3) seconds = atoi(argv[3]);
    for (i = 4; i < argc; i++) {
        if (!strcmp(argv[i], "--out") && i + 1 < argc) out_byte = (int)strtol(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--drop-at") && i + 1 < argc) drop_at_s = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--drop-ms") && i + 1 < argc) drop_ms = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--no-csv")) no_csv = 1;
    }
    cycles = (long long)seconds * 1000000 / cycle_us;

    /* Windows 不是 RTOS：把定时器精度提到 1ms，进程/线程提到最高，
       尽量压低周期抖动；剩余抖动要在报告里如实统计。 */
    timeBeginPeriod(1);
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    memset(&ctx, 0, sizeof(ctx));
    if (!ecx_init(&ctx, ifname)) {
        printf("ecx_init failed\n");
        return 2;
    }
    if (ecx_config_init(&ctx) <= 0) {
        printf("no slaves found\n");
        return 3;
    }
    ecx_config_map_group(&ctx, IOmap, 0);
    ecx_configdc(&ctx);

    if (ctx.slavecount < 1) {
        printf("slavecount=0\n");
        return 3;
    }
    inbytes = ctx.slavelist[1].Ibytes;
    if (inbytes > (int)sizeof(in_first)) inbytes = sizeof(in_first);
    printf("slaves=%d  out=%uB  in=%uB  cycle=%dus  duration=%ds\n",
           ctx.slavecount, ctx.slavelist[0].Obytes, ctx.slavelist[0].Ibytes,
           cycle_us, seconds);
    printf("slave1 name='%s' man=0x%08X id=0x%08X\n",
           ctx.slavelist[1].name, ctx.slavelist[1].eep_man, ctx.slavelist[1].eep_id);

    /* SAFEOP */
    ctx.slavelist[0].state = EC_STATE_SAFE_OP;
    ecx_writestate(&ctx, 0);
    for (i = 0; i < 50; i++) {
        osal_usleep(10000);
        ecx_readstate(&ctx);
        if (ctx.slavelist[1].state == EC_STATE_SAFE_OP) break;
    }
    if (ctx.slavelist[1].state != EC_STATE_SAFE_OP) {
        printf("SAFEOP failed: state=0x%02X code=0x%04X\n",
               ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode);
        return 4;
    }

    /* OP：转换期间持续发过程数据，防看门狗 */
    ctx.slavelist[0].state = EC_STATE_OPERATIONAL;
    ecx_writestate(&ctx, 0);
    for (i = 0; i < 100; i++) {
        if (ctx.slavelist[0].Obytes > 0) ctx.slavelist[1].outputs[0] = (uint8)out_byte;
        ecx_send_processdata(&ctx);
        ecx_receive_processdata(&ctx, EC_TIMEOUTRET);
        osal_usleep(1000);
        ecx_readstate(&ctx);
        if (ctx.slavelist[1].state == EC_STATE_OPERATIONAL) break;
    }
    if (ctx.slavelist[1].state != EC_STATE_OPERATIONAL) {
        printf("OP failed: state=0x%02X code=0x%04X\n",
               ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode);
        return 5;
    }
    printf("OP reached\n");

    memset(ctr_start, 0, sizeof(ctr_start));
    ecx_FPRD(&ctx.port, ctx.slavelist[1].configadr, 0x0300,
             sizeof(ctr_start), ctr_start, EC_TIMEOUTRET);
    print_counters("counters start", ctr_start);

    /* 0x030C is 8-bit; a start value of 255 means an earlier run saturated it.
       A delta from 255 to 255 is meaningless, so refuse to start a "clean"
       soak instead of producing another uninterpretable result. */
    if (ctr_start[0x0C] == 255) {
        printf("ERROR: 0x030C is saturated at 255. Power-cycle the board to clear it, then rerun.\n");
        return 6;
    }

    _mkdir("data");
    _mkdir("data/ecat");
    now = time(NULL);
    strftime(errpath, sizeof(errpath), "data/ecat/errors_%Y%m%d_%H%M%S.csv", localtime(&now));
    errcsv = fopen(errpath, "w");
    if (errcsv) {
        fprintf(errcsv, "cycle,elapsed_us,proc_us,jitter_us,wkc,state,alcode,flags\n");
        printf("error csv      : %s\n", errpath);
    } else {
        printf("warning: cannot open %s\n", errpath);
    }

    path[0] = 0;
    if (!no_csv) {
        strftime(path, sizeof(path), "data/ecat/link_%Y%m%d_%H%M%S.csv", localtime(&now));
        csv = fopen(path, "w");
        if (csv) {
            fprintf(csv, "cycle,proc_us,jitter_us,wkc,state,alcode,sent,in_hex\n");
        } else {
            printf("warning: cannot open %s\n", path);
        }
    }

    QueryPerformanceFrequency((LARGE_INTEGER *)&freq);
    period = freq * cycle_us / 1000000;
    deadline = qpc_now();
    t0 = deadline;
    memset(in_first, 0, sizeof(in_first));
    memset(in_last, 0, sizeof(in_last));

    for (i = 0; i < cycles; i++) {
        int64_t cycle_start = qpc_now(), t, proc_us, jitter;
        char hex[64];
        int k, n = 0;

        /* 故障注入：主站停发 */
        if (drop_at_s >= 0 && drop_ms > 0) {
            int64_t el = (cycle_start - t0) * 1000000 / freq;
            if (el >= (int64_t)drop_at_s * 1000000 &&
                el < (int64_t)drop_at_s * 1000000 + (int64_t)drop_ms * 1000) {
                if (!fault_seen) {
                    printf("drop master at %.3f s\n", (double)el / 1e6);
                    fault_seen = 1;
                }
                /* 停发期间也要记录从站状态，否则报告里看不到看门狗 */
                if ((i % 10) == 0) ecx_readstate(&ctx);
                if (csv) {
                    fprintf(csv, "%d,0,0,0,%u,%u,0,\n", i,
                            ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode);
                }
                deadline += period;
                while (qpc_now() < deadline) { }
                continue;
            }
            if (fault_seen == 1 &&
                el >= (int64_t)drop_at_s * 1000000 + (int64_t)drop_ms * 1000) {
                int j;
                ecx_readstate(&ctx);
                printf("after drop: state=0x%02X code=0x%04X\n",
                       ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode);
                ctx.slavelist[0].state = EC_STATE_SAFE_OP | EC_STATE_ACK;
                ecx_writestate(&ctx, 0);
                for (j = 0; j < 50; j++) {
                    osal_usleep(10000);
                    ecx_readstate(&ctx);
                    if (ctx.slavelist[1].state == EC_STATE_SAFE_OP) break;
                }
                ctx.slavelist[0].state = EC_STATE_OPERATIONAL;
                ecx_writestate(&ctx, 0);
                for (j = 0; j < 100; j++) {
                    if (ctx.slavelist[0].Obytes > 0) ctx.slavelist[1].outputs[0] = (uint8)out_byte;
                    ecx_send_processdata(&ctx);
                    ecx_receive_processdata(&ctx, EC_TIMEOUTRET);
                    osal_usleep(1000);
                    ecx_readstate(&ctx);
                    if (ctx.slavelist[1].state == EC_STATE_OPERATIONAL) break;
                }
                printf("recover: state=0x%02X code=0x%04X\n",
                       ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode);
                recovered = (ctx.slavelist[1].state == EC_STATE_OPERATIONAL);
                fault_seen = 2;
            }
        }

        if (ctx.slavelist[0].Obytes > 0) ctx.slavelist[1].outputs[0] = (uint8)out_byte;

        ecx_send_processdata(&ctx);
        wkc = ecx_receive_processdata(&ctx, EC_TIMEOUTRET);
        if (wkc < ctx.grouplist[0].outputsWKC * 2 + ctx.grouplist[0].inputsWKC) wkc_err++;
        if (ctx.slavelist[1].state != EC_STATE_OPERATIONAL) state_err++;

        if (i == 0) memcpy(in_first, ctx.slavelist[1].inputs, inbytes);
        memcpy(in_last, ctx.slavelist[1].inputs, inbytes);

        t = qpc_now();
        proc_us = (t - cycle_start) * 1000000 / freq;
        jitter = (cycle_start - deadline) * 1000000 / freq;
        if (jitter < 0) jitter = -jitter;
        if (jitter > max_jitter) max_jitter = jitter;
        sum_jitter += jitter;
        if (jitter > cycle_us / 2) late++;

        if (errcsv) {
            int expected = ctx.grouplist[0].outputsWKC * 2 + ctx.grouplist[0].inputsWKC;
            int bad_wkc = (wkc < expected);
            int bad_state = (ctx.slavelist[1].state != EC_STATE_OPERATIONAL);
            int bad_late = (jitter > cycle_us / 2);
            if (bad_wkc || bad_state || bad_late) {
                fprintf(errcsv, "%d,%lld,%lld,%lld,%d,%u,%u,%s%s%s\n",
                        i,
                        (long long)((cycle_start - t0) * 1000000 / freq),
                        (long long)proc_us, (long long)jitter, wkc,
                        ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode,
                        bad_wkc ? "WKC" : "",
                        bad_state ? "|STATE" : "",
                        bad_late ? "|LATE" : "");
                err_rows++;
            }
        }

        if (csv) {
            for (k = 0; k < inbytes && n < (int)sizeof(hex) - 4; k++)
                n += snprintf(hex + n, sizeof(hex) - n, "%02X", ctx.slavelist[1].inputs[k]);
            hex[n] = 0;
            fprintf(csv, "%d,%lld,%lld,%d,%u,%u,1,%s\n",
                    i, (long long)proc_us, (long long)jitter, wkc,
                    ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode, hex);
        }

        deadline += period;
        while (qpc_now() < deadline) { }
    }

    if (csv) fclose(csv);
    if (errcsv) fclose(errcsv);

    memset(ctr_end, 0, sizeof(ctr_end));
    ecx_FPRD(&ctx.port, ctx.slavelist[1].configadr, 0x0300,
             sizeof(ctr_end), ctr_end, EC_TIMEOUTRET);
    print_counters("counters end  ", ctr_end);
    printf("counter delta : 0300=%u 0301=%u 030C=%u 030D=%u\n",
           (uint8)(ctr_end[0x00] - ctr_start[0x00]),
           (uint8)(ctr_end[0x01] - ctr_start[0x01]),
           (uint8)(ctr_end[0x0C] - ctr_start[0x0C]),
           (uint8)(ctr_end[0x0D] - ctr_start[0x0D]));

    printf("\n=== link summary ===\n");
    printf("cycles         : %lld\n", cycles);
    printf("WKC errors     : %d\n", wkc_err);
    printf("state != OP    : %d\n", state_err);
    printf("late (>%dus)   : %d\n", cycle_us / 2, late);
    printf("jitter avg/max : %lld / %lld us\n", sum_jitter / cycles, max_jitter);
    printf("inputs first   : ");
    for (i = 0; i < inbytes; i++) printf("%02X ", in_first[i]);
    printf("\ninputs last    : ");
    for (i = 0; i < inbytes; i++) printf("%02X ", in_last[i]);
    printf("\n");
    if (drop_at_s >= 0)
        printf("fault/recover  : seen=%d recovered=%d\n", fault_seen, recovered);
    if (path[0]) printf("csv            : %s\n", path);
    else         printf("csv            : disabled (--no-csv)\n");
    printf("error rows     : %d (%s)\n", err_rows, errpath);
    printf("final state    : 0x%02X code=0x%04X\n",
           ctx.slavelist[1].state, ctx.slavelist[1].ALstatuscode);

    ctx.slavelist[0].state = EC_STATE_INIT;
    ecx_writestate(&ctx, 0);
    ecx_close(&ctx);
    return (wkc_err == 0 && state_err == 0) ? 0 : 6;
}
