# 权重导出格式（ft_schema v0.1）

`ft_export.py` 的输出契约。第三方按这个生成 C 数组，板上运行器按这个链接。

---

## 1. 输入 JSON

```json
{
  "name": "my_first_model",
  "nclass": 4,
  "macs": 83008,
  "layers": [
    {
      "type": "conv1d",
      "w": [[[0.1, 0.2, ...]]],
      "b": [0.01, ...]
    },
    {
      "type": "linear",
      "w": [[0.1, ...]],
      "b": [0.01, ...]
    }
  ]
}
```

字段：

| 字段 | 类型 | 说明 |
|---|---|---|
| `name` | string | 模型名，写进自检报告 |
| `nclass` | int | 类别数，默认 4 |
| `macs` | int | 理论 MAC 数，用于交叉核对周期 |
| `layers` | list | 层列表，顺序即执行顺序 |
| `type` | string | `conv1d` 或 `linear` |
| `w` | nested list | 权重，展平成 float32 |
| `b` | list | 偏置，展平成 float32 |

---

## 2. 输出文件

```
generated/
├── ft_generated_weights.h   声明 + 模型元数据宏
└── ft_generated_weights.c   数组定义，带 FT_DTCM 段属性
```

头文件内容：

```c
#define FT_MODEL_NAME    "my_first_model"
#define FT_MODEL_NCLASS  4
#define FT_MODEL_MACS    83008

extern const float ft_w0[...];
extern const float ft_b0[...];
```

C 文件所有数组：

```c
FT_DTCM const float ft_w0[N] = { ... };
```

**`FT_DTCM` 是关键**：权重必须落 DTCM。本板实测 ITCM 用作数据访问会抖
（255/256 轮不同），AXI SRAM 慢 4.6 倍。

---

## 3. 精度与往返判据

- 权重以 `%.9g` 输出，float32 精度；
- `--roundtrip` 导出后重新解析比对，最大误差 **≤ 2 ppm**；
- 2 ppm 来自已验证的 `ocls_selftest`（板上 vs Python logits 最大误差 2 ppm）。

---

## 4. 不支持（v0.1）

- 量化权重（int8 / uint8）——后续版本；
- 稀疏矩阵；
- 运行时可变形状；
- 从 Flash 读权重——违反固定时间契约。
