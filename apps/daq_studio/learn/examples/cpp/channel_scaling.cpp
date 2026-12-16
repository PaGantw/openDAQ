// 在電腦端做縮放、歸零和上下限檢查：y = a * x + b - tare
// Scale, tare and limit-check samples on the PC.
#include <opendaq/opendaq.h>

#include <algorithm>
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
    const double scaleA = argc > 3 ? std::stod(argv[3]) : 2;  // @param scaleA
    const double scaleB = argc > 4 ? std::stod(argv[4]) : 0;  // @param scaleB
    const double lowLimit = argc > 5 ? std::stod(argv[5]) : -8;  // @param lowLimit
    const double highLimit = argc > 6 ? std::stod(argv[6]) : 8;  // @param highLimit

    try
    {
        const daq::InstancePtr instance = daq::Instance();
        const daq::DevicePtr device = instance.addDevice(connection);
        const daq::SignalPtr signal = findSignal(device, signalName);
        const auto reader = daq::StreamReader<double, int64_t>(signal);

        // 讀滿 count 筆，最多等 2 秒
        const auto readBlock = [&reader](size_t wanted)
        {
            std::vector<double> block(wanted);
            size_t filled = 0;
            const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(2);
            while (filled < wanted && std::chrono::steady_clock::now() < end)
            {
                daq::SizeT count = wanted - filled;
                reader.read(block.data() + filled, &count, 100);
                filled += count;
            }
            block.resize(filled);
            return block;
        };

        // 歸零：先量一段，取平均當作零點
        double tare = 0.0;
        const auto reference = readBlock(500);
        for (const double x : reference)
            tare += (scaleA * x + scaleB) / static_cast<double>(reference.size());
        std::cout << "零點 tare = " << tare << "\n";

        size_t total = 0, overLimit = 0;
        double lowest = 0.0, highest = 0.0;
        for (const double x : readBlock(1000))
        {
            const double y = scaleA * x + scaleB - tare;
            lowest = total == 0 ? y : std::min(lowest, y);
            highest = total == 0 ? y : std::max(highest, y);
            overLimit += (y < lowLimit || y > highLimit) ? 1 : 0;
            ++total;
        }
        std::cout << "換算後範圍：" << lowest << " 到 " << highest << "\n"
                  << total << " 筆中有 " << overLimit << " 筆超出上下限\n";
        return total > 0 ? 0 : 2;
    }
    catch (const std::exception& e)
    {
        std::cerr << "錯誤：" << e.what() << "\n";
        return 1;
    }
}
