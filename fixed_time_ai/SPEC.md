# Fixed-Time AI Runtime — 接口规范 v0.1

> 本规范是第三方开发者与平台之间的唯一契约。
> 平台负责"固定时间"的骨架，开发者负责"自己的内容"。
> 框架暂未命名；`fixed_time_ai/` 只是目录名，不是产品名。

---

## 1. 这个平台解决什么

在 N32H785EC（Cortex-M7 + 1MB TCM）上，让**任意开发者**把自己训练的模型接进来，
并且推理时间是一个**可测、可声明、可复现**的固定值。

平台提供：

- 固定拍运行器（周期调用，无调度器抢拍）
- TCM 内存布局（代码 ITCM / 权重+激活 DTCM）
- 权重导出格式（Python → C 数组）
- WCET 计数器与自检接口
- 阴性对照流程（验证"固定"是真的来自 TCM）

开发者提供：

- 自己的模型（输入 128 维、输出 N 类，或按 §2 扩展）
- 自己的特征前处理（可选，必须给出固定维度）
- 自己的数据（用平台自检脚本验证）

---

## 2. 输入 / 输出契约（v0.1 锁定）

### 2.1 输入

```c
#define FT_INPUT_DIM  128
typedef struct {
    float v[FT_INPUT_DIM];   /* 阶次谱 bin 0..127，float32，逐样本去增益 */
} ft_input_t;
```

约定：

- `v[i]` 是第 i 个阶次 bin 的 log 幅度；
- 顺序固定，bin 0 在 `v[0]`；
- 前处理由开发者负责，平台只接收 128 维数组；
- **扩展维度**：若需要非 128 维，改 `FT_INPUT_DIM` 并在 `SPEC.md` 记录，
  但会破坏已有模型兼容性，属于 breaking change。

### 2.2 输出

```c
typedef struct {
    float logit[FT_NCLASS];  /* 原样输出，不做 softmax */
    int   label;             /* argmax，平台填 */
} ft_output_t;
```

约定：

- 平台不做 softmax，开发者输出 logit；
- `label` 由运行器算，开发者不用填；
- `FT_NCLASS` 默认 4，可改，但同样要记录。

---

## 3. 第三方模型接口（必须实现）

```c
/* ft_model.h */
typedef struct {
    const char *name;                 /* 模型名，写进自检报告 */
    int         nclass;               /* 类别数 */
    int         macs;                 /* 理论 MAC 数，用于交叉核对 */
    void      (*init)(void);          /* 一次性初始化，可 NULL */
    int       (*infer)(const ft_input_t *in, ft_output_t *out);
} ft_model_t;
```

规则（违反即失去固定时间保证）：

1. `infer` 内**禁止**动态内存分配（`malloc` / `new`）；
2. 禁止递归；
3. 禁止可变循环次数（循环上界必须是编译期常量）；
4. 禁止从 Flash 读权重：权重必须链接到 DTCM 段；
5. 禁止浮点除法（除非除数是编译期常量）；
6. 必须开 `FPSCR.FZ`（flush-to-zero），平台在 `ft_runtime_init()` 里统一开；
7. `infer` 返回 0 成功，非 0 视为推理失败并计数。

---

## 4. 内存布局（板测铁律，不可协商）

来自本板 2026-11-27 实测（`../firmware/tcm_probe/TCM访问周期实测报告-20261127.md`）：

| 区域 | 访问周期 | 用途 |
|---|---|---|
| **DTCM** | 固定（256 轮仅 1 轮不同） | 权重、激活、输入/输出缓冲 |
| **ITCM** | 用作数据访问会抖（255/256 轮不同） | **只放代码** |
| AXI SRAM | 固定但慢 4.6 倍 | DMA 缓冲（TCM 不能被 DMA 访问） |

必须：

```c
/* 权重 / 激活 */
__attribute__((section(".dtcm_buf"))) static float w[...];

/* 推理代码 */
__attribute__((section(".itcm_func"))) int my_infer(...) { ... }
```

TCM 配置：复位后 TCM 是 0KB，必须先写 `0x51105280` 配置寄存器再复位。
平台提供 `ft_tcm_ensure(FT_TCM_512K_512K)`，第三方在 `main()` 第一行调用。

---

## 5. 固定拍运行器

```c
void ft_runtime_init(const ft_model_t *model, uint32_t tick_us);
int  ft_runtime_step(const ft_input_t *in, ft_output_t *out);
void ft_runtime_stats(ft_stats_t *s);
```

- `tick_us` 默认 1000（1 kHz）；
- `ft_runtime_step()` 由主循环按拍调用，不抢占、不中断里跑模型；
- `ft_stats_t` 至少包含：
  - `cycles_last`：上一拍周期
  - `cycles_max`：最大周期（WCET 实测）
  - `cycles_min`：最小周期
  - `overrun`：超预算次数
  - `infer_fail`：`infer` 非 0 次数

判据：`cycles_max - cycles_min` 必须为 0 或在声明的抖动上界内。

---

## 6. 权重导出格式（Python → C）

`host/ft_export.py` 接受一个 dict：

```python
{
  "name": "my_model",
  "nclass": 4,
  "macs": 83008,
  "layers": [
    {"type": "conv1d", "w": [[...]], "b": [...]},
    ...
  ]
}
```

输出：

```
generated/ft_weights.h
generated/ft_weights.c   /* 所有数组带 .dtcm_buf 段属性 */
```

自检：`host/ft_export.py --roundtrip` 会导出 → 重新载入 → 比对，
要求最大误差 ≤ 2 ppm（与已验证的 ocls_selftest 同一判据）。

---

## 7. 第三方 5 分钟接入

见 `QUICKSTART.md`。

---

## 8. 版本与破坏性变更

- 当前 `SPEC v0.1`，输入 128 维、输出默认 4 类；
- 输入维度、输出接口、内存段属性变更 = breaking，升 v0.2 并迁移所有示例；
- 新增字段（如 `ft_stats_t`）不算 breaking。
