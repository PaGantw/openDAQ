# 檢查資料有沒有缺漏：相鄰樣本的時間差應該固定，變大就是中間少了資料。
# Detect missing data: the time step between samples must be constant.
import sys
import time

import numpy as np
import opendaq as daq

connection = sys.argv[1] if len(sys.argv) > 1 else "daqref://device0"  # @param connection
signal_name = sys.argv[2] if len(sys.argv) > 2 else "AI0"  # @param signal
seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 3  # @param seconds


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

# 線性時間軸的 delta 就是每筆樣本應該相隔的 tick 數
rule = signal.domain_signal.descriptor.rule
if rule.type != daq.DataRuleType.Linear:
    sys.exit("這個訊號的時間軸不是等間隔，不能用這個方法檢查")
step = rule.parameters["delta"]

reader = daq.StreamReader(signal, value_type=daq.SampleType.Float64, domain_type=daq.SampleType.Int64)
total = gaps = lost = 0
last = None
end = time.monotonic() + seconds
while time.monotonic() < end:
    values, ticks = reader.read_with_domain(10000, timeout_ms=100)
    if len(ticks) == 0:
        continue
    if last is not None:
        ticks_to_check = np.concatenate(([last], ticks))
    else:
        ticks_to_check = ticks
    missing = np.diff(ticks_to_check) // step - 1
    for count in missing[missing > 0]:
        print("缺漏：少了", count, "筆")
        gaps += 1
        lost += int(count)
    last = ticks[-1]
    total += len(ticks)

print(f"讀到 {total} 筆，缺漏 {gaps} 次，共少 {lost} 筆")
sys.exit(0 if total > 0 else 2)
