// 把一個訊號錄製成 CSV 檔。
// Record one signal to a CSV file.
#include <opendaq/opendaq.h>

#include <chrono>
#include <filesystem>
#include <fstream>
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
    const double seconds = argc > 3 ? std::stod(argv[3]) : 2;  // @param seconds
    const std::string fileName = argc > 4 ? argv[4] : "opendaq_recording.csv";  // @param file

    try
    {
        const daq::InstancePtr instance = daq::Instance();
        const daq::DevicePtr device = instance.addDevice(connection);
        const daq::SignalPtr signal = findSignal(device, signalName);

        const auto reader = daq::StreamReader<double, int64_t>(signal);
        const auto resolution = signal.getDomainSignal().getDescriptor().getTickResolution();
        const double secondsPerTick = static_cast<double>(resolution.getNumerator()) / resolution.getDenominator();

        std::ofstream file(fileName);
        if (!file)
            throw std::runtime_error("無法建立檔案：" + fileName);
        file.precision(9);
        file << "time [s]," << signal.getName() << "\n";

        std::vector<double> values(10000);
        std::vector<int64_t> ticks(values.size());
        size_t total = 0;
        int64_t firstTick = 0;
        const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (std::chrono::steady_clock::now() < end)
        {
            daq::SizeT count = values.size();
            reader.readWithDomain(values.data(), ticks.data(), &count, 100);
            if (total == 0 && count > 0)
                firstTick = ticks[0];
            // 時間由 tick 換算，資料有缺漏時也不會錯位
            for (daq::SizeT i = 0; i < count; ++i)
                file << (ticks[i] - firstTick) * secondsPerTick << ',' << values[i] << '\n';
            total += count;
        }

        file.close();  // 這時才會寫完，所以關檔後再檢查
        if (!file)
            throw std::runtime_error("寫入檔案時發生錯誤，可能是磁碟空間不足");
        std::cout << "已錄製 " << total << " 筆到 " << std::filesystem::absolute(fileName).string() << "\n";
        return total > 0 ? 0 : 2;
    }
    catch (const std::exception& e)
    {
        std::cerr << "錯誤：" << e.what() << "\n";
        return 1;
    }
}
