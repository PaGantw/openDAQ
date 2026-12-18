// 連線到一台裝置，並印出它的基本資料。
// Connect to a device and print its basic information.
#include <opendaq/opendaq.h>

#include <iostream>

int main(int argc, char* argv[])
{
    const std::string connection = argc > 1 ? argv[1] : "daqref://device0";  // @param connection

    try
    {
        // Instance 是 openDAQ 的起點，它會載入模組（*.module.dll）
        const daq::InstancePtr instance = daq::Instance();

        std::cout << "找到的裝置：\n";
        for (const auto& info : instance.getAvailableDevices())
            std::cout << "  " << info.getName() << "  " << info.getConnectionString() << "\n";

        const daq::DevicePtr device = instance.addDevice(connection);
        const daq::DeviceInfoPtr info = device.getInfo();
        std::cout << "已連線：" << device.getName() << "\n"
                  << "  製造商：" << info.getManufacturer() << "\n"
                  << "  型號：" << info.getModel() << "\n"
                  << "  序號：" << info.getSerialNumber() << "\n";

        instance.removeDevice(device);
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "錯誤：" << e.what() << "\n";
        return 1;
    }
}
