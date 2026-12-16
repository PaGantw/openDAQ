# 持續讀取一個訊號的數值和時間。
# Continuously read the values and time stamps of one signal.
import sys
import time

import opendaq as daq

connection = sys.argv[1] if len(sys.argv) > 1 else "daqref://device0"  # @param connection
signal_name = sys.argv[2] if len(sys.argv) > 2 else "AI0"  # @param signal
seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 2  # @param seconds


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
resolution = signal.domain_signal.descriptor.tick_resolution
seconds_per_tick = resolution.numerator / resolution.denominator

total = 0
first_tick = None
end = time.monotonic() + seconds
while time.monotonic() < end:
    values, ticks = reader.read_with_domain(10000, timeout_ms=100)  # 回傳 numpy 陣列
    if len(values) == 0:
        continue
    if first_tick is None:
        first_tick = ticks[0]
    total += len(values)
    print(f"t = {(ticks[-1] - first_tick) * seconds_per_tick:.3f} s  {values[-1]:.4f}  （這次讀到 {len(values)} 筆）")

print(signal.name, "共讀到", total, "筆")
sys.exit(0 if total > 0 else 2)
