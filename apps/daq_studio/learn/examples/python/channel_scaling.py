# 在電腦端做縮放、歸零和上下限檢查：y = a * x + b - tare
# Scale, tare and limit-check samples on the PC.
import sys
import time

import numpy as np
import opendaq as daq

connection = sys.argv[1] if len(sys.argv) > 1 else "daqref://device0"  # @param connection
signal_name = sys.argv[2] if len(sys.argv) > 2 else "AI0"  # @param signal
scale_a = float(sys.argv[3]) if len(sys.argv) > 3 else 2  # @param scaleA
scale_b = float(sys.argv[4]) if len(sys.argv) > 4 else 0  # @param scaleB
low_limit = float(sys.argv[5]) if len(sys.argv) > 5 else -8  # @param lowLimit
high_limit = float(sys.argv[6]) if len(sys.argv) > 6 else 8  # @param highLimit


def find_signal(device, name):
    """依名稱找訊號；名稱留空就用第一個。

    串流裝置連線後才陸續通知有哪些訊號，而且順序不固定，所以用名稱找，最多等 5 秒。
    有時間軸（domain signal）的才是量測訊號。
    """
    for _ in range(50):
        for signal in device.signals_recursive:
            if signal.domain_signal is not None and name in ("", signal.name):
                return signal
        time.sleep(0.1)
    sys.exit(f"找不到訊號：{name}")


instance = daq.Instance()
device = instance.add_device(connection)
signal = find_signal(device, signal_name)
reader = daq.StreamReader(signal, value_type=daq.SampleType.Float64, domain_type=daq.SampleType.Int64)


def read_block(wanted, timeout_s):
    """讀滿 wanted 筆，最多等 timeout_s 秒"""
    parts, filled = [], 0
    end = time.monotonic() + timeout_s
    while filled < wanted and time.monotonic() < end:
        part = reader.read(wanted - filled, timeout_ms=100)
        parts.append(part)
        filled += len(part)
    return np.concatenate(parts)


# 歸零：先量一段，取平均當作零點
tare = float(np.mean(scale_a * read_block(500, 2) + scale_b))
print("零點 tare =", tare)

y = scale_a * read_block(1000, 2) + scale_b - tare
over_limit = int(np.count_nonzero((y < low_limit) | (y > high_limit)))
print("換算後範圍：", y.min(), "到", y.max())
print(len(y), "筆中有", over_limit, "筆超出上下限")
