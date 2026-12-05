# 立创开源平台（OSHWHub）上传清单

Date: 2026-12-05
Repo: https://github.com/JimmyZ-zengmin/N32H785EC

---

## 1. 协议怎么选

**选 MIT。**

理由：

- 你的 GitHub 已经是 MIT，两个平台保持一致，避免“GitHub MIT、立创 CERN”这种自相矛盾；
- MIT 允许复制、修改、商用、再分发，只要求保留版权和许可声明；
- OSHWHub 的协议列表里有 MIT，可直接选；
- 不要选 CC BY-NC：NC 不是 OSI 认可的开源许可，商业用户会直接避开；
- 不要选 GPL：你的固件还链接 SOES GPLv2，GPLv3 不兼容，GPLv2 又会把整个工程变 copyleft，和你“大家拿去用、保留署名”的目标不一致。

如果平台审核或用户更认硬件协议，备选是 **CERN-OHL-P-2.0**（宽松型硬件协议，允许商用和闭源衍生，只要求保留声明和修改说明）。但它和 GitHub 的 MIT 不一致，第一版不建议。

### 第三方许可不能改

- SOES：GPLv2 with linking exception，见 `third_party/soes/LICENSE`；
- SOEM 工具：GPLv3，见 `third_party/soem/`；
- 立创工程的协议是 MIT，但不能覆盖这两个第三方组件；附件里放 `NOTICE`。

---

## 2. 上传什么

### 必须上传：源工程

立创开源平台的核心是 **可编辑工程**，不是 Gerber。

- 文件：`hardware/easyeda/N32H785EC_Board_2026-12-04.epro2`
- 方式：在 **立创 EDA Pro 4.1.60** 打开，保存/同步到立创账号，然后在 OSHWHub 点“发作品 → 开源工程 → 选这个工程”。
- 不要只传 Gerber：Gerber 只能给板厂生产，别人不能改原理图/PCB，平台会认为不是完整开源工程。

### 建议一起上传的附件

| 附件 | 文件 | 用途 |
|---|---|---|
| Gerber | `hardware/gerber/Gerber_N32H785EC_6L_2026-12-04.zip` | 直接打样 |
| 原理图 PDF | `hardware/schematic/N32H785EC_SCH_2026-12-04.pdf` | 不装 EDA 也能看 |
| BOM | `hardware/bom/N32H785EC_BOM_2026-12-04.xlsx` | 采购/复刻成本 |
| 装配图 | `hardware/assembly/*.pdf`（如果有） | 焊接/SMT |
| 固件源码 | `firmware/` 打包 zip | 别人能编译 |
| 预编译固件 | `firmware/prebuilt/soes_port.hex` / `.elf` | 直接烧录验证 |
| 文档 | `README.md`、`docs/QUICKSTART.md`、`docs/TEST_REPORT.md` | 使用/测试说明 |
| 许可证 | `LICENSE`、`NOTICE` | MIT + 第三方声明 |
| 照片 | `docs/images/board_top.jpg`、`board_angle.jpg` | 封面/展示 |

固件**建议上传源码 + HEX**，不要只丢一个 GitHub 链接。平台用户不一定点外链；源码 + HEX 才能“下载即复现”。

### 不要上传

- `.workbuddy/`（本地记忆）
- `data/`、`build/`、`*.obj`、`*.pdb`
- 厂商 SDK / DFP pack / `.pack`
- `tools/env.cmd`（本地路径）
- 任何带 `C:\Users\min` 的日志/配置

---

## 3. 项目页面怎么写

标题：

```
N32H785EC EtherCAT 开发板（双网口 / RS485 / CAN / 电机控制排针）
```

简介：

```
基于国民技术 N32H785EC（Cortex-M7 + 片内 EtherCAT ESC）的 100×100 mm 六层开发板。
双路 100M EtherCAT、2×RS485、2×CAN FD、AT24C32 SII EEPROM、SWD/串口调试、
3 组 20pin 电机驱动排针。固件基于 SOES，已到 OP，1 kHz 周期 WKC=0。
```

标签：

```
EtherCAT, N32H785EC, 开发板, 电机控制, RS485, CAN, 六层板
```

协议：**MIT**。

复刻成本：按 BOM 填，别写“0”。

### 测试状态要写清楚

可以放一段：

```
功能验证：EtherCAT OP、1 kHz 30k 周期 WKC=0；RS485 双通道、CAN/CAN FD、
EEPROM、J1 数据通路已验证。2 小时长跑在 Windows/Realtek/Npcap 主机上出现
70 次 WKC 错误，ESC RX 错误计数为 0，定位为主机/NIC 丢帧；详见 TEST_REPORT.md。
```

不要把 2 h 长跑写成“零错误通过”；平台不是量产认证，但也没必要造假。

---

## 4. 发布步骤

1. 用立创 EDA Pro 4.1.60 打开 `.epro2`，确认原理图/PCB/BOM 都能打开；
2. 保存/同步到立创账号；
3. OSHWHub 右上角 **发作品 → 开源工程**；
4. 选中工程 → 去编辑；
5. 封面 23:16、≤1 MB；
6. 协议选 **MIT**；
7. 填标题、标签、简介、复刻成本；
8. 上传附件：Gerber、原理图 PDF、BOM、固件源码 zip、HEX、LICENSE/NOTICE、测试报告；
9. 发布，拿到 OSHWHub 链接；
10. 把 OSHWHub 链接补到 GitHub README，GitHub 链接也放到 OSHWHub 描述里。

---

## 5. 一句话结论

- 协议：**MIT**，和 GitHub 一致；
- 主文件：**EasyEDA Pro `.epro2` 源工程**，不是只传 Gerber；
- 固件：**源码 + HEX 都传**，并保留 SOES/SOEM 的第三方许可说明；
- 不要传 `.workbuddy`、SDK、build、带本地路径的文件。
