# 畫波形前先縮減資料：每個畫素欄只留最小值和最大值，尖峰就不會消失。
# Min/max decimation: what a plot does before drawing many samples.
import sys
import time

import numpy as np
import opendaq as daq

connection = sys.argv[1] if len(sys.argv) > 1 else "daqref://device0"  # @param connection
signal_name = sys.argv[2] if len(sys.argv) > 2 else "AI0"  # @param signal
columns = int(sys.argv[3]) if len(sys.argv) > 3 else 24  # @param columns
samples_per_column = int(sys.argv[4]) if len(sys.argv) > 4 else 10  # @param samplesPerColumn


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


samples = read_block(columns * samples_per_column, 10).reshape(columns, samples_per_column)
low, high = samples.min(), samples.max()
for lo, hi in zip(samples.min(axis=1), samples.max(axis=1)):
    # 用文字畫：從最小值到最大值畫一條線，等於波形圖上的一條垂直線
    start = int((lo - low) / max(high - low, 1e-9) * 49)
    stop = int((hi - low) / max(high - low, 1e-9) * 49)
    print(" " * start + "#" * (stop - start + 1))
print(samples.size, "筆縮減成", columns, "欄")
