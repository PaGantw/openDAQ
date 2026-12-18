// 用功能方塊（function block）處理訊號：Statistics 計算平均值和 RMS。
// Process a signal with a function block: averages and RMS.
#include <opendaq/opendaq.h>

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

// 依名稱找訊號；名稱留空就用第一個。串流裝置連線後才陸續通知有哪些訊號，而且順序不固定，
// 所以用名稱找，最多等 5 秒。有時間軸（domain signal）的才是量測訊號。
daq::SignalPtr findSignal(const daq::DevicePtr& device, const std::string& name)
{
    for (int i = 0; i < 50; ++i)
    {
        for (const auto& signal : device.getSignalsRecursive())
            if (signal.getDomainSignal().assigned() && (name.empty() || signal.getName() == name))
                return signal;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    throw std::runtime_error("找不到訊號：" + name);
}

int main(int argc, char* argv[])
{
    const std::string connection = argc > 1 ? argv[1] : "daqref://device0";  // @param connection
    const std::string signalName = argc > 2 ? argv[2] : "AI0";  // @param signal
    const int blockSize = argc > 3 ? std::stoi(argv[3]) : 100;  // @param blockSize

    try
    {
        const daq::InstancePtr instance = daq::Instance();
        const daq::DevicePtr device = instance.addDevice(connection);

        std::cout << "可用的功能方塊：\n";
        for (const auto& [id, type] : instance.getAvailableFunctionBlockTypes())
            std::cout << "  " << id << "  " << type.getDescription() << "\n";

        const daq::FunctionBlockPtr statistics = instance.addFunctionBlock("RefFBModuleStatistics");
        statistics.setPropertyValue("BlockSize", blockSize);
        statistics.getInputPorts()[0].connect(findSignal(device, signalName));

        // 功能方塊的輸出也是訊號，讀法和裝置的訊號相同
        const daq::SignalPtr average = statistics.getSignals()[0];
        const auto reader = daq::StreamReader<double, int64_t>(average);
        std::vector<double> values(5);
        size_t filled = 0;
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (filled < values.size() && std::chrono::steady_clock::now() < end)
        {
            daq::SizeT count = values.size() - filled;
            reader.read(values.data() + filled, &count, 100);
            filled += count;
        }
        std::cout << average.getName() << "（每 " << blockSize << " 筆一個值）：\n";
        for (size_t i = 0; i < filled; ++i)
            std::cout << "  " << values[i] << "\n";
        return filled > 0 ? 0 : 2;
    }
    catch (const std::exception& e)
    {
        std::cerr << "錯誤：" << e.what() << "\n";
        return 1;
    }
}
