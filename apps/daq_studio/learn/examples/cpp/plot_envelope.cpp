// 畫波形前先縮減資料：每個畫素欄只留最小值和最大值，尖峰就不會消失。
// Min/max decimation: what a plot does before drawing many samples.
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
    const int columns = argc > 3 ? std::stoi(argv[3]) : 24;  // @param columns
    const int samplesPerColumn = argc > 4 ? std::stoi(argv[4]) : 10;  // @param samplesPerColumn

    try
    {
        const daq::InstancePtr instance = daq::Instance();
        const daq::DevicePtr device = instance.addDevice(connection);
        const daq::SignalPtr signal = findSignal(device, signalName);
        const auto reader = daq::StreamReader<double, int64_t>(signal);

        std::vector<double> samples(static_cast<size_t>(columns) * samplesPerColumn);
        size_t filled = 0;
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (filled < samples.size() && std::chrono::steady_clock::now() < end)
        {
            daq::SizeT count = samples.size() - filled;
            reader.read(samples.data() + filled, &count, 100);
            filled += count;
        }
        if (filled < samples.size())
            throw std::runtime_error("等待資料逾時");

        const auto full = std::minmax_element(samples.begin(), samples.end());
        const double low = *full.first;
        const double range = std::max(*full.second - low, 1e-9);
        for (int c = 0; c < columns; ++c)
        {
            const auto begin = samples.begin() + static_cast<std::ptrdiff_t>(c) * samplesPerColumn;
            const auto minMax = std::minmax_element(begin, begin + samplesPerColumn);
            // 用文字畫：從最小值到最大值畫一條線，等於波形圖上的一條垂直線
            const int from = static_cast<int>((*minMax.first - low) / range * 49);
            const int to = static_cast<int>((*minMax.second - low) / range * 49);
            std::cout << std::string(from, ' ') << std::string(to - from + 1, '#') << "\n";
        }
        std::cout << samples.size() << " 筆縮減成 " << columns << " 欄\n";
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "錯誤：" << e.what() << "\n";
        return 1;
    }
}
