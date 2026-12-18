# 列出裝置的所有訊號：名稱、資料型別、單位和取樣率。
# List all signals of a device: name, sample type, unit and sample rate.
import sys
import time

import opendaq as daq

connection = sys.argv[1] if len(sys.argv) > 1 else "daqref://device0"  # @param connection


def sample_rate(signal):
    """取樣率 = 1 / (每個 tick 的秒數 * 每筆樣本相隔的 tick 數)"""
    descriptor = signal.domain_signal.descriptor
    if descriptor is None or descriptor.rule is None or descriptor.rule.type != daq.DataRuleType.Linear:
        return 0.0
    resolution = descriptor.tick_resolution
    return resolution.denominator / (resolution.numerator * descriptor.rule.parameters["delta"])


instance = daq.Instance()
device = instance.add_device(connection)

# 有些串流裝置（例如 HBK BMX60）連線後才陸續通知有哪些訊號，所以最多等 5 秒
for _ in range(50):
    if len(device.signals_recursive) > 0:
        break
    time.sleep(0.1)

for signal in device.signals_recursive:
    descriptor = signal.descriptor
    if descriptor is None or signal.domain_signal is None:
        continue  # 沒有時間軸的訊號，本身就是時間軸
    print(signal.name)
    print("  ID：", signal.global_id)
    print("  型別：", descriptor.sample_type)
    print("  單位：", descriptor.unit.symbol if descriptor.unit else "（無）")
    print("  取樣率：", sample_rate(signal), "S/s")
