// 計算一段資料的最小、最大、平均和 RMS（數值面板的作法）。
// Minimum, maximum, mean and RMS of a block of samples.
#include <opendaq/opendaq.h>

#include <algorithm>
#include <chrono>
#include <cmath>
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
    const int blockSize = argc > 3 ? std::stoi(argv[3]) : 1000;  // @param blockSize
    const int blocks = argc > 4 ? std::stoi(argv[4]) : 3;  // @param blocks

    try
    {
        const daq::InstancePtr instance = daq::Instance();
        const daq::DevicePtr device = instance.addDevice(connection);
        const daq::SignalPtr signal = findSignal(device, signalName);
        const auto reader = daq::StreamReader<double, int64_t>(signal);

        int done = 0;
        std::vector<double> samples;
        std::vector<double> buffer(blockSize);
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (done < blocks && std::chrono::steady_clock::now() < end)
        {
            daq::SizeT count = blockSize - samples.size();
            reader.read(buffer.data(), &count, 100);
            samples.insert(samples.end(), buffer.begin(), buffer.begin() + count);
            if (samples.size() < static_cast<size_t>(blockSize))
                continue;

            double sum = 0.0, sumOfSquares = 0.0;
            for (const double x : samples)
            {
                sum += x;
                sumOfSquares += x * x;
            }
            const auto range = std::minmax_element(samples.begin(), samples.end());
            std::cout << "第 " << ++done << " 段  最小 " << *range.first << "  最大 " << *range.second << "  平均 "
                      << sum / blockSize << "  RMS " << std::sqrt(sumOfSquares / blockSize) << "\n";
            samples.clear();
        }
        return done == blocks ? 0 : 2;
    }
    catch (const std::exception& e)
    {
        std::cerr << "錯誤：" << e.what() << "\n";
        return 1;
    }
}
