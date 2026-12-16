// 列出通道的設定（property），修改其中一個，再讀回確認。
// List the properties of a channel, change one and read it back.
#include <opendaq/opendaq.h>

#include <iostream>
#include <stdexcept>

int main(int argc, char* argv[])
{
    const std::string connection = argc > 1 ? argv[1] : "daqref://device0";  // @param connection
    const std::string propertyName = argc > 2 ? argv[2] : "Amplitude";  // @param propertyName
    const double newValue = argc > 3 ? std::stod(argv[3]) : 3.5;  // @param newValue

    try
    {
        const daq::InstancePtr instance = daq::Instance();
        const daq::DevicePtr device = instance.addDevice(connection);
        const auto channels = device.getChannelsRecursive();
        if (channels.getCount() == 0)
            throw std::runtime_error("這台裝置沒有 openDAQ 通道，所以沒有可以設定的通道屬性");
        const daq::ChannelPtr channel = channels[0];

        std::cout << channel.getName() << " 的設定：\n";
        for (const auto& property : channel.getVisibleProperties())
        {
            std::cout << "  " << property.getName() << " = " << channel.getPropertyValue(property.getName());
            if (property.getUnit().assigned())
                std::cout << " " << property.getUnit().getSymbol();
            std::cout << (property.getReadOnly() ? "（唯讀）" : "") << "\n";
        }

        channel.setPropertyValue(propertyName, newValue);
        std::cout << "改成 " << newValue << "，讀回：" << channel.getPropertyValue(propertyName) << "\n";
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "錯誤：" << e.what() << "\n";
        return 1;
    }
}
