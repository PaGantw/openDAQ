# 用功能方塊（function block）處理訊號：Statistics 計算平均值和 RMS。
# Process a signal with a function block: averages and RMS.
import sys
import time

import opendaq as daq

connection = sys.argv[1] if len(sys.argv) > 1 else "daqref://device0"  # @param connection
signal_name = sys.argv[2] if len(sys.argv) > 2 else "AI0"  # @param signal
block_size = int(sys.argv[3]) if len(sys.argv) > 3 else 100  # @param blockSize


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

print("可用的功能方塊：")
for type_id in instance.available_function_block_types:
    print(" ", type_id)

statistics = instance.add_function_block("RefFBModuleStatistics")
statistics.set_property_value("BlockSize", block_size)
statistics.input_ports[0].connect(find_signal(device, signal_name))

# 功能方塊的輸出也是訊號，讀法和裝置的訊號相同
average = statistics.signals[0]
reader = daq.StreamReader(average, value_type=daq.SampleType.Float64, domain_type=daq.SampleType.Int64)
values = []
end = time.monotonic() + 10
while len(values) < 5 and time.monotonic() < end:
    values.extend(reader.read(5 - len(values), timeout_ms=100))

print(f"{average.name}（每 {block_size} 筆一個值）：")
for value in values:
    print(" ", value)
sys.exit(0 if values else 2)
