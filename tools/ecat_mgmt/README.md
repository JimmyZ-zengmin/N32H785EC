# EtherCAT 主站管理工具（PC 侧）

从 PC 侧管理这块 N32H785EC 从站：识别身份、读写 SDO、监控 ESC 寄存器。
全部走 pyads，不需要打开 TwinCAT GUI。

---

## 为什么需要 PLC 代理

TwinCAT 3.1 不提供 CoE 的 ADS 接口。实测 `ADSIGRP_CANOPEN_SDO (0xF302)`
在 AMS 端口 851 / 301 / 300，以及 1000–1199、0x7000–0x700F 段（两个 NetId 共 440 个端口）
全部返回 `service is not supported (1793)` 或 `port not found (6)`。

所以 mailbox 事务必须由 PLC 任务里的 `FB_EcCoESdoRead` / `FB_EcCoESdoWrite` 发起，
PC 侧只读写 PLC 变量。`plc/ECAT_SVC.TcPOU` 就是这个代理。

---

## 前提

1. TwinCAT 工程里要有 `ECAT_SVC` 这个 PROGRAM，并且被某个 PLC 任务调用
   （任务里加 `<PouCall>`，或把 PROGRAM 改成 FB 在 MAIN 里实例化）
2. PLC 任务周期建议 **10 ms**。单次 SDO 事务约 70 ms，放在 1 ms 任务里会让
   1–2 个周期超期（不影响 EtherCAT，但 PLC 抖动数据会难看）
3. **`ECAT_SVC.sNetId` 必须改成你的 EtherCAT 主站设备的 AmsNetId**
   - 在 XAE 里选中 `Device 1 (EtherCAT)`，看属性里的 `AmsNetId`
   - 本工程实测值为 `10.73.57.37.2.1`
   - **注意不是本机 PLC 的 NetId**（那是 `10.73.57.37.1.1`），写错会读不到
4. 从站固定地址默认 `1001`（单从站扫描时 TwinCAT 分配的值）

---

## 导入 POU 的步骤

1. 关掉 XAE（或先保存），把 `plc/ECAT_SVC.TcPOU` 复制到
   `<你的工程>\<PLC项目名>\POUs\`
2. 在 `<PLC项目名>.plcproj` 里加一条编译项：

```xml
<Compile Include="POUs\ECAT_SVC.TcPOU">
  <SubType>Code</SubType>
</Compile>
```

3. 再加 PLC 库引用（`FB_EcCoESdoRead` 等来自 Tc2_EtherCAT）：

```xml
<PlaceholderReference Include="Tc2_EtherCAT">
  <DefaultResolution>Tc2_EtherCAT, * (Beckhoff Automation GmbH)</DefaultResolution>
  <Namespace>Tc2_EtherCAT</Namespace>
</PlaceholderReference>
```

4. 在任务的 `.TcTTO` 里加 `<PouCall><Name>ECAT_SVC</Name></PouCall>`
5. 打开 XAE，Build（应 0 错误），然后 **TwinCAT → Activate Configuration**
   （第一次必须激活；之后只改 POU 时热下载 `Login` 就够）
6. 确认 PLC 符号里出现 `ECAT_SVC.nSeq` 等变量

> 编译后 `PLC1.tmc` 会从 ~16 KB 涨到 ~103 KB，说明 Tc2_EtherCAT 链接成功。

---

## 脚本

| 脚本 | 用途 | 用法 |
|---|---|---|
| `ecat_identify.py` | 读 CoE `0x1018` 身份 | `python ecat_identify.py [从站地址]` |
| `p02_full_test.py` | SDO 写 + 读回校验 + 错误路径 | `python p02_full_test.py` |
| `p03_monitor.py` | 健康监控（AL/SM/IFCV/LOST_LINK） | `python p03_monitor.py [秒数] [间隔ms]` |
| `al_fast_watch.py` | 高速只盯 AL_STATUS | `python al_fast_watch.py [秒数]` |

前两个脚本顶部有 `AMS_NETID` / `AMS_PORT` 常量，换机器要改。

---

## 实测行为（供对照）

**识别（0x1018）**

```
Vendor ID   : 0x00001337
Product code: 0x12783456
Revision    : 0x00000001
Serial      : 0x00000000
```

⚠️ 这与 ESI/SII 声明的 `Vendor 0 / Product 0x4E333248` **不一致**。
根因在从站固件 `objectlist.c` 的 `SDO1018[]` 硬编码了 SSC 默认 demo 值。

**SDO 写读闭环**：写 `0x7100:1 = 0xA5A5`，读回 `42405`，MATCH，耗时 72–80 ms。

**拔线测试**：拔 J1 → `wkc = 0`（立即判定链路断）；插回 → `AL=OP`，
`LOST_LINK P0` 计数器递增。

---

## 三个坑（都是实测踩到的）

**1. `FB_EcPhysicalReadCmd` 的 `bError` 不反映总线层**

从站不在总线上时它照样 `bError = FALSE`，只是 `wkc = 0`。
所以 POU 里的判据是 `xRegValid := (NOT bError) AND (wkc > 0)`。
第一版只看 `bError`，结果对不存在的从站地址 1012 也报“读取成功”。

**2. SM status 寄存器语义对不上 ET1100**

`0x0805 + 8n` 按 ET1100 手册 bit4-7 是 SM state，但实测 SM0=0x02、SM1=0x80、
SM2=0x11，两个邮箱状态都不一样。**N32H785 片内 ESC 的位定义需要查它自己的手册**，
不要照抄 Beckhoff。目前只做原始字节快照，不做语义解读。

另外 SM status 的低位是 buffer 标志，**每帧翻转**，直接监控会刷屏。

**3. 越界寄存器不报错**

读 `0x1FFF` 返回 `7b fe 7b fe`，`wkc = 1`。这是 ESC 硬件行为，不是代理的问题。

---

## 未验证的部分

- `AL_CODE` 的 40 条映射表（含 `0x001B` SM watchdog、`0x001D` SM 配置错误）
  **从未被真实故障触发过**。拔网线测不出来——链路断了连寄存器都读不到，
  这类错误码只出现在“链路正常但从站自己掉站”的场景。
- 多从站（当前只有单从站台架）
