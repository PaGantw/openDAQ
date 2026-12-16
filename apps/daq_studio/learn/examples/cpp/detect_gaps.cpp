// 檢查資料有沒有缺漏：相鄰樣本的時間差應該固定，變大就是中間少了資料。
// Detect missing data: the time step between samples must be constant.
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
    const double seconds = argc > 3 ? std::stod(argv[3]) : 3;  // @param seconds

    try
    {
        const daq::InstancePtr instance = daq::Instance();
        const daq::DevicePtr device = instance.addDevice(connection);
        const daq::SignalPtr signal = findSignal(device, signalName);

        // 線性時間軸的 delta 就是每筆樣本應該相隔的 tick 數
        const auto rule = signal.getDomainSignal().getDescriptor().getRule();
        if (rule.getType() != daq::DataRuleType::Linear)
            throw std::runtime_error("這個訊號的時間軸不是等間隔，不能用這個方法檢查");
        const int64_t step = rule.getParameters().get("delta");

        const auto reader = daq::StreamReader<double, int64_t>(signal);
        std::vector<double> values(10000);
        std::vector<int64_t> ticks(values.size());
        size_t total = 0, gaps = 0;
        int64_t lost = 0, last = 0;

        const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (std::chrono::steady_clock::now() < end)
        {
            daq::SizeT count = values.size();
            reader.readWithDomain(values.data(), ticks.data(), &count, 100);
            for (daq::SizeT i = 0; i < count; ++i)
            {
                const int64_t missing = total > 0 ? (ticks[i] - last) / step - 1 : 0;
                if (missing > 0)
                {
                    ++gaps;
                    lost += missing;
                    std::cout << "缺漏：第 " << total << " 筆之前少了 " << missing << " 筆\n";
                }
                last = ticks[i];
                ++total;
            }
        }
        std::cout << "讀到 " << total << " 筆，缺漏 " << gaps << " 次，共少 " << lost << " 筆\n";
        return total > 0 ? 0 : 2;
    }
    catch (const std::exception& e)
    {
        std::cerr << "錯誤：" << e.what() << "\n";
        return 1;
    }
}
