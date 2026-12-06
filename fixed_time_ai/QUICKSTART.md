# Quickstart — 第三方接入（5 分钟）

> 目标：把你自己的模型接进平台，拿到一份固定推理时间报告。
> 前提：Python 3 + numpy；板上 GCC（arm-none-eabi）用于编译验证。

---

## 第 1 步：准备你的模型

平台只接收一个 dict（128 维输入，默认 4 类）：

```python
model = {
    "name": "my_first_model",
    "nclass": 4,
    "macs": 83008,
    "layers": [
        {
            "type": "conv1d",
            "w": [[...]],   # shape (out_ch, in_ch, kernel)
            "b": [...],
        },
    ],
}
```

如果你还不会导出权重，先用自带示例：`python host/ft_selftest.py --example`。

---

## 第 2 步：导出 C 数组

```bash
python host/ft_export.py --model model.json --out generated/
```

产出 `generated/ft_weights.h` / `.c`，所有数组带 `.dtcm_buf` 段属性。

自检往返一致性：

```bash
python host/ft_export.py --model model.json --roundtrip
```

判据：最大误差 ≤ 2 ppm。不过就不要往下走。

---

## 第 3 步：写你的推理函数

复制模板：

```bash
cp examples/my_first_model.c generated/my_model.c
```

只改三处：

```c
#include "ft_weights.h"          /* 你导出的权重 */

static int my_infer(const ft_input_t *in, ft_output_t *out) {
    /* 你的推理：固定循环上界、无 malloc、无递归、权重在 DTCM */
    return 0;
}

const ft_model_t FT_MODEL = {
    .name   = "my_first_model",
    .nclass = 4,
    .macs   = 83008,
    .init   = NULL,
    .infer  = my_infer,
};
```

---

## 第 4 步：接运行器

```c
#include "ft_runtime.h"
#include "ft_layout.h"
#include "ft_weights.h"

int main(void) {
    ft_tcm_ensure(FT_TCM_512K_512K);   /* 必须第一行，复位后 TCM 是 0KB */
    ft_runtime_init(&FT_MODEL, 1000);  /* 1 kHz */

    while (1) {
        ft_input_t  in;
        ft_output_t out;
        /* 你负责把 128 维特征填进 in.v[] */
        ft_runtime_step(&in, &out);    /* 按拍调用，不在中断里跑 */
        /* out.label / out.logit 可用 */
    }
}
```

---

## 第 5 步：跑自检

```bash
python host/ft_selftest.py --model model.json --data ../data/ottawa --out tests/my_report.md
```

报告包含：

- 导出往返误差
- 真实数据准确率（按 trial 划分，不随机切段）
- 周期统计（若板测可用则写板测，否则明确标 PC 侧）
- 阴性对照（权重放普通 SRAM 时抖动是否变大）

---

## 常见踩坑（本板实测踩过）

| 现象 | 原因 | 正解 |
|---|---|---|
| HardFault 访问 0x20000000 | 复位后 TCM 是 0KB | 先 `ft_tcm_ensure()` 再复位 |
| 周期随输入变化 | 权重/激活落在 AXI SRAM | 全部钉 `.dtcm_buf` |
| MAC 但慢 100× | 编译器用了软浮点 | `-mfloat-abi=hard -ffast-math` |
| 偶发长尾 | 非规格化数走 VFP 慢路径 | `ft_runtime_init()` 开 FZ |
| DMA 读 TCM 失败 | TCM 只能被 M7 核和 MDMA 访问 | 换 AXI SRAM 缓冲 |
| 超预算判断忽对忽错 | DWT 时钟频率填错 | `ft_runtime_set_dwt_mhz()` 按实测填，不猜 |

详细契约见 `SPEC.md`。
