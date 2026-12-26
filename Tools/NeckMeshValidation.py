"""Validate exported head topology before running the neck regression."""
import math
import struct

def read_head(data):
    """Reject truncated, extra or non-finite/invalid mesh payloads."""
    if len(data) < 8:
        raise ValueError("Head.bin: missing mesh header")
    n, m = struct.unpack_from("<ii", data)
    if not (0 < n <= 100000 and 0 < m <= 300000):
        raise ValueError("Head.bin: invalid vertex/triangle count")
    if len(data) != 8 + 12 * (n + m):
        raise ValueError("Head.bin: invalid byte length")
    positions = list(struct.iter_unpack("<fff", data[8:8 + 12*n]))
    triangles = list(struct.iter_unpack("<iii", data[8 + 12*n:]))
    if any(not math.isfinite(v) for point in positions for v in point):
        raise ValueError("Head.bin: non-finite vertex")
    if any(len(set(t)) != 3 or min(t) < 0 or max(t) >= n for t in triangles):
        raise ValueError("Head.bin: invalid triangle indices")
    return positions, triangles
