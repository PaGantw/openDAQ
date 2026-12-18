# 連線到一台裝置，並印出它的基本資料。
# Connect to a device and print its basic information.
import sys

import opendaq as daq

connection = sys.argv[1] if len(sys.argv) > 1 else "daqref://device0"  # @param connection

# Instance 是 openDAQ 的起點，它會載入模組
instance = daq.Instance()

print("找到的裝置：")
for info in instance.available_devices:
    print(" ", info.name, info.connection_string)

device = instance.add_device(connection)
info = device.info
print("已連線：", device.name)
print("  製造商：", info.manufacturer)
print("  型號：", info.model)
print("  序號：", info.serial_number)

instance.remove_device(device)
