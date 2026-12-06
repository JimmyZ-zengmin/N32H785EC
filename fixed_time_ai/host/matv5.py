#!/usr/bin/env python3
"""
matv5.py — 最小 MATLAB v5 读取器（只依赖 numpy + zlib）

Ottawa 数据集是压缩的 MAT v5（miCOMPRESSED），里面只有 numeric array。
不需要 scipy / h5py。只实现 read_numeric() 够用。

用法:
    from matv5 import read_numeric
    d = read_numeric("H-A-1.mat")     # -> {"Channel_1": ndarray, ...}
"""
import struct
import zlib

import numpy as np

_MTYPES = {
    1: "int8", 2: "uint8", 3: "int16", 4: "uint16",
    5: "int32", 6: "uint32", 7: "single", 8: "double",
    9: "double",  # placeholder, real part depends on outer type
    10: "int64", 11: "uint64", 12: "function", 13: "opaque",
}
_NP = {
    1: np.int8, 2: np.uint8, 3: np.int16, 4: np.uint16,
    5: np.int32, 6: np.uint32, 7: np.float32, 9: np.float64,
    10: np.int64, 11: np.uint64,
}
_BYTES = {1: 1, 2: 1, 3: 2, 4: 2, 5: 4, 6: 4, 7: 4, 9: 8, 10: 8, 11: 8}


def _align8(n):
    return n + ((8 - (n % 8)) % 8)


def _elements(buf, off, end):
    while off < end:
        if off + 8 > end:
            break
        typ, size = struct.unpack_from("<II", buf, off)
        if size == 0 or off + 8 + size > end:
            break
        yield typ, off + 8, size
        off = _align8(off + 8 + size)


def _read_matrix(payload):
    sub = list(_elements(payload, 0, len(payload)))
    if not sub:
        return None, None
    # array flags (type 6)
    dims = None
    name = None
    data = None
    data_type = None
    for typ, pos, size in sub:
        if typ == 6:
            continue
        if typ == 5:  # dimensions
            dims = struct.unpack_from("<%dI" % (size // 4), payload, pos)
        elif typ == 1:  # name
            name = payload[pos:pos + size].rstrip(b"\0").decode("ascii", "replace")
        elif typ in (7, 9):  # miSINGLE / miDOUBLE real part
            data_type = typ
            arr = np.frombuffer(payload, dtype=_NP[typ],
                                count=size // _BYTES[typ], offset=pos)
            data = arr.copy()
    if dims is None or data is None:
        return name, data
    n = int(np.prod(dims))
    if data.size >= n:
        data = data[:n].reshape(dims, order="F")
    return name, data


def read_numeric(path, max_vars=8):
    """返回 {变量名: ndarray}，跳过非 numeric 变量。"""
    raw = open(path, "rb").read()
    if len(raw) < 128:
        raise ValueError("too short: %s" % path)
    out = {}
    for typ, pos, size in _elements(raw, 128, len(raw)):
        if len(out) >= max_vars:
            break
        chunk = raw[pos:pos + size]
        if typ == 15:  # miCOMPRESSED
            chunk = zlib.decompress(chunk)
        if not chunk or len(chunk) < 8:
            continue
        mtyp, msize = struct.unpack_from("<II", chunk, 0)
        if mtyp != 14:  # miMATRIX
            continue
        body = chunk[8:8 + msize]
        name, data = _read_matrix(body)
        if data is not None:
            out[name or "ans"] = data
    return out
