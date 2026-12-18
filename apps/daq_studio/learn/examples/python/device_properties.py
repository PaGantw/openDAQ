# 列出通道的設定（property），修改其中一個，再讀回確認。
# List the properties of a channel, change one and read it back.
import sys

import opendaq as daq

connection = sys.argv[1] if len(sys.argv) > 1 else "daqref://device0"  # @param connection
property_name = sys.argv[2] if len(sys.argv) > 2 else "Amplitude"  # @param propertyName
new_value = float(sys.argv[3]) if len(sys.argv) > 3 else 3.5  # @param newValue

instance = daq.Instance()
device = instance.add_device(connection)
channels = device.channels_recursive
if len(channels) == 0:
    sys.exit("這台裝置沒有 openDAQ 通道，所以沒有可以設定的通道屬性")
channel = channels[0]

print(channel.name, "的設定：")
for prop in channel.visible_properties:
    unit = prop.unit.symbol if prop.unit else ""
    note = "（唯讀）" if prop.read_only else ""
    print(" ", prop.name, "=", channel.get_property_value(prop.name), unit, note)

channel.set_property_value(property_name, new_value)
print("改成", new_value, "，讀回：", channel.get_property_value(property_name))
