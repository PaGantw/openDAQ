# 計算一段資料的最小、最大、平均和 RMS（數值面板的作法）。
# Minimum, maximum, mean and RMS of a block of samples.
import sys
import time

import numpy as np
import opendaq as daq

connection = sys.argv[1] if len(sys.argv) > 1 else "daqref://device0"  # @param connection
signal_name = sys.argv[2] if len(sys.argv) > 2 else "AI0"  # @param signal
block_size = int(sys.argv[3]) if len(sys.argv) > 3 else 1000  # @param blockSize
blocks = int(sys.argv[4]) if len(sys.argv) > 4 else 3  # @param blocks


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


for i in range(blocks):
    x = read_block(block_size, 10)
    rms = np.sqrt(np.mean(x ** 2))
    print(f"第 {i + 1} 段  最小 {x.min():.4f}  最大 {x.max():.4f}  平均 {x.mean():.4f}  RMS {rms:.4f}")
