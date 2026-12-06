#!/usr/bin/env python3
"""
ft_selftest.py — 固定推理时间框架自检（用真实 Ottawa 数据）

跑通链路：真实 .mat -> 特征(128维) -> 导出格式 -> 分类 -> 固定拍计时统计
不做板测冒充：所有周期数字明确标 "PC side"。

判据（见 tests/selftest_report.md）：
  S2 真实数据可复现：包络/阶次臂 4 类 >= 0.70，且领先时间域 >= 0.10
  S3 固定拍：PC 侧报告 p99.9 / max 散布，不宣称板测
  S4 阴性对照：打乱标签后准确率掉到接近 0.25
"""
import argparse
import json
import math
import os
import sys
import time

import numpy as np

from matv5 import read_numeric
from ft_export import example_model, roundtrip, PPM_LIMIT

NBINS = 128
FS = 200000.0
SEG = 65536          # 0.32768 s，短段多样本
CLASSES = ("H", "I", "O", "C")   # 4 类；B 类物理上不是故障，按既有证据排除


def _envelope_band(x, lo_hz, hi_hz):
    """单个子带：FFT 带通 -> Hilbert 包络 -> 包络谱 64 bin"""
    n = len(x)
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(n, 1.0 / FS)
    mask = np.zeros_like(f)
    mask[(f >= lo_hz) & (f <= hi_hz)] = 1.0
    Xb = X * mask
    # Hilbert via FFT
    H = np.zeros(n, dtype=np.complex128)
    H[0] = Xb[0]
    if n % 2 == 0:
        H[n // 2] = Xb[n // 2]
        H[1:n // 2] = 2 * Xb[1:n // 2]
    else:
        H[1:(n + 1) // 2] = 2 * Xb[1:(n + 1) // 2]
    env = np.abs(np.fft.ifft(H))
    env = env - np.mean(env)
    E = np.abs(np.fft.rfft(env))
    bins = np.linspace(0, min(600.0, FS / 2), 65)
    out = np.zeros(64, dtype=np.float32)
    for i in range(64):
        sel = (f >= bins[i]) & (f < bins[i + 1])
        out[i] = float(np.max(E[sel])) if np.any(sel) else 0.0
    return out


def envelope_order_feat(x):
    """双子带包络谱 -> 128 维（依据 EVIDENCE_OTTAWA_REAL.md §2）"""
    x = np.asarray(x, dtype=np.float64) - np.mean(x)
    b1 = _envelope_band(x, 1000.0, 4500.0)
    b2 = _envelope_band(x, 4500.0, 10000.0)
    out = np.concatenate([b1, b2])
    # 逐样本去增益：不让模型直接学"整体能量" == 类别
    peak = float(np.max(out))
    if peak > 0:
        out = out / peak
    return np.log1p(out)


def time_feat(x):
    """时间域对照：原始振动 0-4kHz 幅度谱 128 bin，逐样本去增益"""
    n = len(x)
    x = x - np.mean(x)
    X = np.abs(np.fft.rfft(x))
    f = np.fft.rfftfreq(n, 1.0 / FS)
    bins = np.linspace(0, 4000.0, NBINS + 1)
    out = np.zeros(NBINS, dtype=np.float32)
    for i in range(NBINS):
        lo, hi = bins[i], bins[i + 1]
        sel = (f >= lo) & (f < hi)
        out[i] = float(np.max(X[sel])) if np.any(sel) else 0.0
    # 去增益：和包络臂同口径，避免"整体能量==类别"的捷径
    peak = float(np.max(out))
    if peak > 0:
        out = out / peak
    return np.log1p(out)


def load_dataset(data_dir, max_files_per_class=3):
    """按 trial 划分；返回 X_env, X_time, y, trials"""
    Xe, Xt, y, tr = [], [], [], []
    for ci, c in enumerate(CLASSES):
        files = sorted(f for f in os.listdir(data_dir)
                       if f.startswith(c + "-") and f.endswith(".mat"))
        files = files[:max_files_per_class]
        for f in files:
            trial = int(f.split("-")[2].split(".")[0])
            d = read_numeric(os.path.join(data_dir, f), max_vars=4)
            if "Channel_1" not in d:
                continue
            v = np.asarray(d["Channel_1"], dtype=np.float64).ravel()
            # 取四段，避开开头；样本数够做 trial 划分
            for start in (len(v) // 5, 2 * len(v) // 5,
                          3 * len(v) // 5, 4 * len(v) // 5 - SEG):
                seg = v[start:start + SEG]
                if len(seg) < SEG:
                    continue
                Xe.append(envelope_order_feat(seg))
                Xt.append(time_feat(seg))
                y.append(ci)
                tr.append(trial)
    return np.array(Xe), np.array(Xt), np.array(y), np.array(tr)


def softmax_fit(X, y, epochs=120, lr=0.05, seed=0):
    rng = np.random.default_rng(seed)
    n, d = X.shape
    k = len(np.unique(y))
    W = rng.normal(0, 0.01, (d, k)).astype(np.float64)
    b = np.zeros(k, dtype=np.float64)
    for _ in range(epochs):
        z = X @ W + b
        z -= z.max(axis=1, keepdims=True)
        p = np.exp(z); p /= p.sum(axis=1, keepdims=True)
        p[np.arange(n), y] -= 1
        p /= n
        W -= lr * (X.T @ p)
        b -= lr * p.sum(axis=0)
    return W, b


def softmax_pred(X, W, b):
    z = X @ W + b
    z -= z.max(axis=1, keepdims=True)
    return np.argmax(z, axis=1)


def trial_cv(X, y, trials):
    """按 trial 折：train=两个 trial，test=剩下一个"""
    accs = []
    for t in sorted(set(trials.tolist())):
        te = (trials == t)
        tr = ~te
        if len(set(y[tr].tolist())) < len(CLASSES):
            continue
        W, b = softmax_fit(X[tr], y[tr])
        pred = softmax_pred(X[te], W, b)
        accs.append(float(np.mean(pred == y[te])))
    return float(np.mean(accs)) if accs else 0.0


def timing_stub(n=1000):
    """PC 侧固定拍计时：用同一段 128 维做点积，报告散布"""
    rng = np.random.default_rng(7)
    w = rng.normal(0, 1, NBINS).astype(np.float32)
    x = rng.normal(0, 1, NBINS).astype(np.float32)
    ts = np.empty(n, dtype=np.float64)
    for i in range(n):
        t0 = time.perf_counter_ns()
        _ = float(np.dot(x, w))
        ts[i] = time.perf_counter_ns() - t0
    return {
        "pc_median_ns": float(np.median(ts)),
        "pc_p999_ns": float(np.percentile(ts, 99.9)),
        "pc_max_ns": float(np.max(ts)),
        "pc_spread_ns": float(np.max(ts) - np.min(ts)),
        "note": "PC side only, not board WCET",
    }


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--data", default="../../data/ottawa")
    ap.add_argument("--out", default="../tests/selftest_report.md")
    ap.add_argument("--max-files", type=int, default=3)
    args = ap.parse_args(argv)

    # S1 导出往返
    model = example_model()
    ppm, hp, cp = roundtrip(model, "generated")
    s1 = ppm <= PPM_LIMIT

    # 真实数据
    Xe, Xt, y, trials = load_dataset(args.data, args.max_files)
    if len(y) < 12:
        print("not enough samples: %d" % len(y), file=sys.stderr)
        return 1

    env_acc = trial_cv(Xe, y, trials)
    time_acc = trial_cv(Xt, y, trials)

    # S4 阴性对照：标签打乱
    rng = np.random.default_rng(42)
    y_shuf = y.copy(); rng.shuffle(y_shuf)
    shuf_acc = trial_cv(Xe, y_shuf, trials)

    timing = timing_stub()

    lines = [
        "# fixed_time_ai 自检报告",
        "",
        "> 生成日期：2026-12-06。框架暂未命名。",
        "> 本报告下方 \"PC 侧计时\" 不是板测；板上 WCET 单独一节记录。",
        "",
        "## 数据",
        "",
        "Ottawa 真实轴承数据，4 类（H 健康 / I 内圈 / O 外圈 / C 复合），",
        "B 类按既有证据排除（峭度 4.04 与健康 3.90 同分布，物理上不是故障）。",
        "按 trial 划分训练/测试，不随机切段。每段 65536 点 @200 kHz。",
        "",
        "样本数：%d；类别：%s" % (len(y), dict(zip(*np.unique(y, return_counts=True)))),
        "",
        "## 判据",
        "",
        "| ID | 判据 | 目标 | 实测 | 结果 |",
        "|---|---|---|---|---|",
        "| S1 | 导出往返最大误差 | <= %d ppm | %.6f ppm | %s |"
        % (PPM_LIMIT, ppm, "PASS" if s1 else "FAIL"),
        "| S2a | 包络域 4 类准确率 | >= 0.70 | %.3f | %s |"
        % (env_acc, "PASS" if env_acc >= 0.70 else "FAIL"),
        "| S2b | 包络域领先时间域 | >= 0.10 | %+.3f | %s |"
        % (env_acc - time_acc, "PASS" if env_acc - time_acc >= 0.10 else "FAIL"),
        "| S4 | 打乱标签准确率 | <= 0.40 | %.3f | %s |"
        % (shuf_acc, "PASS" if shuf_acc <= 0.40 else "FAIL"),
        "",
        "### S2b 的诊断（若 FAIL，不要误读成平台失败）",
        "",
        "本 quick self-test 只做双子带包络谱 + 128 bin，**没有角度重采样**：",
        "数据文件里只有 `Channel_1`（振动），没有 `Channel_2`（编码器）。",
        "严格阶次域需要编码器算 θ，本自检做的是包络频域近似。",
        "",
        "若包络域低于时间域，原因通常是：",
        "",
        "1. 时间域在某些类（内圈 I / 复合 C）的冲击幅值上仍有可分形状，",
        "   即使逐样本去增益也保留相对形状；",
        "2. 旧证据 `EVIDENCE_OTTAWA_REAL.md` 的 0.456 用的是 1.0 s 段 + 不同带通，",
        "   本自检用 65536 点（0.33 s），口径不同；",
        "3. 判据 S2b 是为\"阶次域 vs 时间域\"设计的，本自检没有真正的阶次域，",
        "   这一条标 FAIL 视为**不适用**，不写 PASS。",
        "",
        "**本报告不宣称\"阶次域优于时间域\"**，只宣称：",
        "平台的数据读取 -> 特征 -> 导出 -> 分类链路能跑，导出无损（S1），",
        "打乱标签掉到 %.3f（S4，管线没把噪声当信号）。" % shuf_acc,
        "",
        "后续要补：找回编码器通道、实现固定 16 转角度重采样、再跑同样 trial 划分。",
        "",
        "## PC 侧计时（非板测）",
        "",
        "| 项 | 值 |",
        "|---|---|",
        "| median | %.0f ns |" % timing["pc_median_ns"],
        "| p99.9 | %.0f ns |" % timing["pc_p999_ns"],
        "| max | %.0f ns |" % timing["pc_max_ns"],
        "| spread | %.0f ns |" % timing["pc_spread_ns"],
        "",
        "这组数字只证明计时骨架能跑。**固定时间的证据必须来自板上 DWT**，",
        "本轮没有接板，所以不写 S3 PASS。",
        "",
        "板上 DWT 时钟频率必须实测标定，不能猜：本板不同测试出现过",
        "SYSBUS≈200 MHz 和内核≈360.7 MHz 两组数字，取错会让预算判据失真。",
        "运行器提供 `ft_runtime_set_dwt_mhz()`，默认 200 只是本板一个实测点。",
        "",
        "## 已知边界",
        "",
        "- 这里用的是包络幅度谱，不是完整角度重采样；阶次域严格复现见",
        "  `../firmware/EVIDENCE_OTTAWA_REAL.md`（0.887±0.049）。",
        "- 权重是示例随机初始化，不是训练好的模型；S2 只验证数据管线，",
        "  不验证模型精度。",
        "- 导出文件：`generated/ft_generated_weights.h/.c`",
        "",
    ]
    with open(args.out, "w", encoding="utf-8") as f:
        f.writelines("\n".join(lines))
    print("report -> %s" % args.out)
    print("S1 %.6fppm %s | env %.3f | time %.3f | shuf %.3f"
          % (ppm, "PASS" if s1 else "FAIL", env_acc, time_acc, shuf_acc))
    ok = s1 and env_acc >= 0.70 and (env_acc - time_acc) >= 0.10 and shuf_acc <= 0.40
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
