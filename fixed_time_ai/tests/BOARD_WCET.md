## 板上 WCET 实测（2026-12-06，真实板测）

固件：`firmware/board_wcet_test.c`，编译见 `build_board_test.cmd`。
烧录前核对：板上 Flash 向量表前 64 字节与仓库 `soes_port.hex` 逐字节一致，
确认 SOES 固件已在远程仓库备份后才覆盖。50 kHz 烧录，AIRCR 复位。

```
magic   0x46543157 ("FT1W")
ticks   4096
cycles_last  2354
cycles_min   2354
cycles_max   2369
spread       15 周期（0.63% 相对 max）
overrun      0
infer_fail   0
dwt_mhz      200（未重新标定，只是本板一个默认点）
```

代码/数据落位（`arm-none-eabi-nm` 核对）：

```
demo_infer       0x000004b4  -> ITCM
ft_runtime_step  0x00000574  -> ITCM
s_in / s_out     0x20008000  -> DTCM
```

**判据 S3：0.63% 散布，不是零。** DTCM 访问实测报告
（`../firmware/tcm_probe/TCM访问周期实测报告-20261127.md`）里
DTCM 是 256 轮只有 1 轮不同；本测试 15 周期抖动说明还有别的抖动源——
可能是输入拷贝路径，或 DWT 频率不是真 200 MHz。

这里写 **S3 PARTIAL**，不写 PASS：
- 确认：4096 拍 0 超时、0 推理失败、上界 2369 周期可测；
- 未确认：散布为零。要拿"完全固定"证据，还得定位这 15 周期。
