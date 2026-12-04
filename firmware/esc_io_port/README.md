# ESC_IO 官方样例移植（阶段 1）

## 这是什么

把官方 `Nations.N32H7x5_EtherCAT.1.5.0/samples/ESC_IO` 的**板级层**移植到本板（开发板001），
用 GCC 构建，验证官方上电顺序 + PLL1B 时钟 + MII 引脚配置在本板可用。

**不含 SSC 协议栈**（原因见下）。

## 已验证

烧录 `esc_io_port.elf` 后跑 `tools/ecat_clean_test.py`：

```
0x1000 : 0x5FF3FDBF -> 0xA5A55A5A
0x0300 : 0 -> 0
0x030C : 0 -> 0
```

官方板级初始化路径可用。

## 本板适配点

| 项 | 官方 YT 板 | 本板 |
|---|---|---|
| P0 RXD0/RXD1 | PC4 / PC5 | **PF8 / PF9** |
| P0 RX_DV | PA7 | **PA0** |
| P0 TXD2 | PE3 | **PB7** |
| MDC / MDIO | PC1 / PA2 | **PC7 / PF6** |
| EEPROM | PE8 / PE9 | **PE5 / PE6** |
| RESET_OUT | PD1 | **PD13（改 GPIO 推挽拉高）** |
| P1 全部 | PJ4/PJ3/PI3… | 按本板网表（PG2/PG3/PG4/PG5、PF4、PI8、PH4/PH15/PF14/PF15、PH13、PH12、PG6） |
| PHY 地址偏移 | 1 | **2**（U5=2，U6=3） |

**PD13 的关键坑**：本板 PD13 有 R56 10k 下拉。若按官方把它交给 `ESC_RESET_OUT` 并在
初始化后 `DISABLE`，引脚变高阻被下拉成低，PHY 的 `RESET_N` 一直有效，帧根本进不来
（`0x0300=0`、`0x1000` 不变）。本移植改成 GPIO 推挽拉高，和 `ecatslave` 一致。

## 构建

```bash
cd firmware/esc_io_port
cmd //c build_port.cmd
```

输出 `esc_io_port.elf` / `.bin`。

## 阶段 2 的硬阻塞：SSC 协议栈源码

官方 SDK **不包含** SSC 生成的协议栈源码。`ssc/Src/readme.txt` 原文：

> 我们不提供由 SSC 生成的协议栈源码，用户需自行生成，并用对应的补丁修改完源码后
> 将所有源文件拷贝至当前目录下。

生成条件：

1. 安装 Beckhoff **SSC Tool**；
2. 拥有 **ETG Vendor ID**（在 ethercat.org 注册获得）；
3. 导入 `ssc/Config/ESC_IO/Nations_ESC_IO_Config.xml`，生成源码；
4. 把 `patch/ESC_IO/Nations_ESC_IO_Patch.bat` 拷到生成目录运行。

拿到源码后，把 `ecatslv.c`、`esc.c`、`mailbox.c`、`objdef.c`、`ioSample.c` 等加入
`build_port.cmd` 的源文件列表，`main_port.c` 换成官方 `main.c` 的 `HW_Init()/MainInit()/MainLoop()`
流程即可。

## 当前状态

- `ESC_BSP_ModuleInit()` 返回 0（PHY 扩展寄存器写失败），但 ESC 数据通路正常。
  诊断位在状态块 `st[8]`（EEPROM loaded）、`st[9]`（PHY config）。待查。
- 裸 ESC 只能到 INIT；SOEM 能发现从站（`1 slaves found`），进 OP 需要协议栈。
