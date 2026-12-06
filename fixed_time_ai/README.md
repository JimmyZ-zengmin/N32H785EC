# fixed_time_ai — 板上固定推理时间框架（v0.1）

> **框架暂未命名。** 目录名只是工作名，不是产品名。
> 这是平台，不是一个模型：第三方按接口接入自己的内容，平台保证跑起来的时间是固定、可测、可复现的。

---

## 1. 一句话

在 N32H785EC（Cortex-M7 + 1MB TCM）上，把你自己的模型接进来，
得到一条**能写进规格书的推理时间上界**，而不是"平均跑得挺快"。

---

## 2. 为什么需要它

现有 CNN 资产已经证明：

- 角度域特征在变速工况下显著优于时间域（0.931 vs 0.378，外推转速）；
- 小 conv1d 在板上 83,008 MAC 跑出 **0.543 ms 上界**，与 Python logits 误差 2 ppm；
- 但这是**一个人、一个模型、手调出来**的。

本框架把已经验证过的东西变成**别人可以直接用的骨架**：

```
你带你的模型 → 平台给你 TCM 布局 + 固定拍运行器 + 权重导出 + WCET 计数 + 自检报告
```

---

## 3. 目录

```
fixed_time_ai/
├── SPEC.md                 接口契约（唯一权威）
├── QUICKSTART.md           第三方 5 分钟接入
├── README.md               本文件
├── host/                   PC 侧工具
│   ├── ft_export.py        模型权重 → C 数组（DTCM 段）
│   ├── ft_selftest.py      真实数据端到端自检
│   └── ft_schema.md        权重格式说明
├── firmware/               板上侧
│   ├── ft_model.h          插件接口
│   ├── ft_runtime.h/.c     固定拍运行器 + 统计
│   ├── ft_layout.h         TCM 配置/段属性
│   └── example_model.c     示例模型（Ottawa 训练导出）
├── examples/
│   └── my_first_model.c    第三方模板
└── tests/
    └── selftest_report.md  自检数字
```

---

## 4. 硬件地基（先看这条，否则会踩坑）

本板实测（`../firmware/tcm_probe/TCM访问周期实测报告-20261127.md`）：

| 区域 | 周期固定吗 | 平台用途 |
|---|---|---|
| DTCM | 是 | 权重 / 激活 / 输入输出 |
| ITCM | 用作数据会抖 | **只放代码** |
| AXI SRAM | 是但慢 4.6× | DMA 缓冲 |

复位后 TCM 是 0KB，必须先配置再复位。平台提供 `ft_tcm_ensure()`。

---

## 5. 分成两种用法

### 5.1 第三方接入（你开发你的内容）

1. 读 `SPEC.md`，实现 `ft_model_t`；
2. 用 `host/ft_export.py` 把你的权重导成 C 数组；
3. 复制 `examples/my_first_model.c` 改；
4. 跑 `host/ft_selftest.py --model your_model` 出报告。

你不改运行器、不改内存布局、不改计数器。

### 5.2 我们自己开发（拿数据测试）

用 Ottawa 真实数据子集跑 `host/ft_selftest.py`，
产出 `tests/selftest_report.md`，验证平台本身没坏。

---

## 6. 诚实的边界

- 框架保证的是**走约定路径的推理时间固定**，不是整个应用固定；
- 今天板测部分若只在 PC 上模拟，报告里就写"PC 侧"，不冒充板测；
- 没有 ETG / IEC 61508 / DO-178C 认证；
- 不是实时操作系统，主循环按拍调用，不在中断里跑模型；
- 第三方模型若违反 SPEC §3 的规则，固定时间保证失效。

---

## 7. 协议

**本框架不是 MIT，有单独的署名协议**：见 [LICENSE](LICENSE)。
允许商用、闭源、修改，但必须在产品文档 / About / 论文中署名
JimmyZ-zengmin 并给出仓库链接。板子和 EtherCAT 固件仍是 MIT，不受影响。

## 8. 相关文档

- `../docs/DAILY_PLAN_2026-12-06.md` — 今日工作计划
- `../docs/TEST_REPORT.md` — 板级测试报告
- `../firmware/EVIDENCE_ORDER_DOMAIN_CLS.md` — 阶次域分类原始证据
- `../firmware/EVIDENCE_OTTAWA_REAL.md` — Ottawa 真实数据证据
- `../firmware/tcm_probe/TCM访问周期实测报告-20261127.md` — TCM 实测
