# N32H785EC EtherCAT 开发板

**100 × 100 mm 六层板｜片内 EtherCAT ESC｜双 100M 网口｜2×RS485｜2×CAN FD｜H1/H2 三轴电机资源**

基于国民技术 **N32H785XKB7EC**（Cortex-M7 + 片内 EtherCAT ESC）的 EtherCAT 从站 / 工业接口开发板。板子把 EtherCAT、RS485、CAN、EEPROM、调试口和电机控制资源集中在一张 100 × 100 mm 的六层板上，适合做 EtherCAT IO、电机控制、总线网关和教学验证。

> 这是开发/评估板，不是经过 EMC/ESD 或 ETG 一致性认证的量产产品。

---

## 1. 主要参数

| 项目          | 参数                                          |
| ----------- | ------------------------------------------- |
| 主控          | N32H785XKB7EC，Cortex-M7 + Cortex-M4，BGA-265 |
| 存储          | 4 MB Flash，1 MB TCM，480 KB System SRAM      |
| 运算          | CORDIC + FMAC，适合 FOC/三角函数/滤波                |
| EtherCAT    | 片内 ESC，2 个 MII 端口，2 × YT8512H 100M PHY      |
| EtherCAT 存储 | AT24C32，4 KB，SII 配置                         |
| 现场总线        | 2 × RS485，2 × CAN FD                        |
| 调试          | 2 × 5 SWD + USART1 调试口                      |
| 扩展          | H1/H2 2 × 39 排针，按 AXIS 1/2/3 分出三轴电机控制资源 |
| 电源          | 5 V 输入 → 3.3 V / VCORE；24 V 电机电源外部输入        |
| 板型          | 100 × 100 mm，6 层，2026-12-04 版本              |
| 开源协议        | MIT（第三方 SOES/SOEM 遵循各自许可证）                  |

---

## 2. 硬件介绍

### 2.1 主控：N32H785XKB7EC

- Cortex-M7 内核，带 FPU、D-Cache/I-Cache；
- 4 MB Flash、1 MB TCM、480 KB System SRAM；
- 3 个 12-bit ADC、2 个 12-bit DAC、4 个比较器；
- ATIM1–4 高级定时器：互补 PWM、死区、刹车；
- GTIMA/GTIMB 通用定时器，支持正交编码器；
- SHRTIM1/2 高分辨率定时器，100 ps 级；
- 2 路 FDCAN、USB HS、SPI/I2C/UART 等。

这不是“只跑协议栈”的板子：H1/H2 把电机控制需要的**高级 PWM、ADC、比较器、DAC、SPI、编码器定时器**都引出来了。

### 2.2 EtherCAT 从站

- 片内 EtherCAT ESC，**2 个 MII 端口**；
- U5 / U6 两颗 **YT8512H 100M PHY**，分别对应 J1 / J2；
- MDC = PC7，MDIO = PF6，两颗 PHY 共用；
- PHY 地址：U5 = 2，U6 = 3；
- AT24C32 存 SII，支持 ESI/身份信息；
- 固件基于 **SOES**，已跑到 OP，1 kHz 周期；
- 预留分布式时钟（DC）硬件，当前固件未启用 SYNC0。

> J1 数据通路已验证；J2 是 P1 下行口，链路 100M 已验证，菊花链数据需要第二个从站接力。

### 2.3 现场总线

**RS485 ×2**

- U11：USART3，RO=PD9，DI=PD8，DE=PD12，P4 端子；
- U12：USART1，RO=PB15，DI=PB14，DE=PD11，P3 端子；
- 已测 14 档波特率，最高 18.73 Mbaud；983040 B 长跑零错。

**CAN ×2**

- U9：CAN1，FDCAN2，PB13/PB12；
- U10：CAN2，FDCAN7，PH6/PH7；
- 支持经典 CAN 与 CAN FD；
- SW5 / SW6 分别给 CAN1 / CAN2 加 120 Ω 终端电阻；
- 已测经典 100k–1M、FD 5M、1M × 5000 帧。

### 2.4 电源与时钟

- 5 V 输入，TMI3411 降压到 3.3 V；
- 内部 SMPS 产生 VCORE；
- 24 V 电机电源独立输入，不经过板载 3.3 V；
- HSE：25 MHz TCXO，±1 ppm 级；
- LSE：32.768 kHz，PC14/PC15；
- 两颗 PHY 各自 25 MHz 晶振（X3/X4）。

### 2.5 调试与交互

- H3 2×5 调试口：
  - 4 = NRST
  - 5 = SWO
  - 6 = SWCLK
  - 8 = SWDIO
  - 7 = PA10 / USART1_RX
  - 9 = PA9 / USART1_TX
  - 2 = 5V，10 = GND
- 可以直接用 USB-TTL 接 H3 的 7/9 脚拿串口；
- LED1 红色 = PE15，LED2 绿色 = PB2，低有效；
- SW3 = BOOT0，SW4 = NRST；
- USB2 接口硬件已预留，当前固件未实现 USB 功能。

### 2.6 电机扩展资源

H1/H2 是 **2×39 排针**，按 AXIS 1/2/3 分出三轴电机控制资源；当前网表没有独立 3×20pin 连接器。关键资源包括：

| 资源            | 用途                                  |
| ------------- | ----------------------------------- |
| ATIM1 / ATIM4 | 3 相互补 PWM + 死区 + 刹车，适合 BLDC / 多相功率级 |
| ATIM3         | 部分互补 PWM / 刹车                       |
| SHRTIM2       | 100 ps 高分辨率 PWM，适合开关电源/高频功率级        |
| ADC1/2/3      | 相电流、母线电压、温度采样                       |
| DAC1/2        | 电流基准 / 比较器阈值                        |
| COMP1–4       | 硬件过流、过零、窗口保护                        |
| SPI7          | 智能驱动配置/状态（与 ATIM4 共用 PJ1–PJ4，二选一）   |
| 编码器定时器        | 增量编码器/霍尔接口                          |

> H1/H2 的 2.54mm 排针不能走电机相电流；电机功率请走独立端子。逐脚资源见 `docs/H1_PIN_ANALYSIS.md`。

---

## 3. 支持的功能

| 功能                               | 状态                      |
| -------------------------------- | ----------------------- |
| EtherCAT 从站，INIT/PREOP/SAFEOP/OP | ✅ 已验证                   |
| 1 kHz 周期数据，1 B 输出 / 6 B 输入       | ✅ 30k 周期 WKC=0          |
| 看门狗：主站停发 → SAFEOP+ERROR          | ✅ 已验证                   |
| J1 数据通路                          | ✅ 已验证                   |
| J2 链路 100 Mbps                   | ✅ 已验证；数据需第二从站           |
| RS485 ×2                         | ✅ 板内环回验证，最高 18.73 Mbaud |
| CAN / CAN FD ×2                  | ✅ 双节点验证，5 Mbit/s FD     |
| AT24C32 / SII                    | ✅ 读写验证                  |
| SWD + USART1 调试                  | ✅ 可用                    |
| 电机 PWM / ADC / 比较器扩展             | ✅ 资源已引出，驱动板需自备          |
| DC SYNC0                         | ⏳ 硬件有，固件未启用             |
| USB                              | ⏳ 硬件预留，固件未实现            |
| EMC / ESD / ETG 一致性              | ❌ 未做，开发板不宣称工业认证         |

### 验证说明

- 1 kHz、30k 周期：WKC 0，late 0，host 抖动 avg 0.2 µs / p99 6 µs；
- 2 小时长跑在 Windows + Realtek + Npcap 主机上出现 70 次 WKC 错误；ESC RX 错误计数为 0，AL 状态保持 OP，定位为主机/网卡丢帧，详见 `docs/TEST_REPORT.md`。这份报告没有把主机问题写成板子通过，也没有把板子写成故障。

---

## 4. 适合做什么

- EtherCAT IO / 远程 IO 从站；
- EtherCAT + RS485/CAN 总线网关；
- 步进/BLDC 电机控制验证板（外接功率级）；
- N32H785EC / SOES / EtherCAT 学习与教学；
- 六层板、BGA-265、双 PHY 的硬件参考设计。

---

## 5. 1MB TCM 与固定推理时间 AI 框架（即将开源）

**TCM 是 N32H785EC 片内的 1MB Tightly Coupled Memory（紧耦合内存），不是框架名，也不是一块新开发板。**

TCM 挂在核旁边，低延迟、可预测，访问不走 Cache，不受 Cache miss 抖动影响。把权重、激活和中间张量放进 TCM，指令/数据访问周期更容易估算，最坏执行时间（WCET）才有机会被约束。

- 1MB 紧耦合内存，核旁低延迟访问；
- 不走 Cache，减少 Cache miss 带来的时间抖动；
- 为固定推理时间 AI 框架提供可预测的存储基础。

**持续关注本项目：即将基于这 1MB TCM 开源一种固定推理时间 AI 框架，框架暂未命名。开源的是框架，不是 TCM 硬件，也不是这块开发板。**

---

## 6. 开源资料

| 资料              | 位置                                                   |
| --------------- | ---------------------------------------------------- |
| EasyEDA Pro 源工程 | `hardware/easyeda/N32H785EC_Board_2026-12-04.epro2`  |
| 6 层 Gerber + 钻孔 | `hardware/gerber/Gerber_N32H785EC_6L_2026-12-04.zip` |
| 原理图 PDF         | `hardware/schematic/N32H785EC_SCH_2026-12-04.pdf`    |
| BOM             | `hardware/bom/N32H785EC_BOM_2026-12-04.xlsx`         |
| 固件源码            | `firmware/`                                          |
| 预编译固件           | `firmware/prebuilt/soes_port.hex`                    |
| 测试报告            | `docs/TEST_REPORT.md`                                |
| 硬件资源清单          | `docs/BOARD_RESOURCE_INVENTORY.md`                   |
| H1 引脚分析         | `docs/H1_PIN_ANALYSIS.md`                            |

GitHub：<https://github.com/JimmyZ-zengmin/N32H785EC>

---

## 7. 许可证

- 本项目固件、硬件设计文件、文档：**MIT**，可商用，保留版权和许可声明即可；
- SOES：GPLv2 with linking exception；
- SOEM 工具：GPLv3；
- EtherCAT 是 Beckhoff Automation GmbH & Co. KG 的注册商标。

如果你用这个板子做产品，保留署名、引用仓库即可。开发板不提供任何形式的工业认证或量产保证。
