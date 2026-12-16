// 列出裝置的所有訊號：名稱、資料型別、單位和取樣率。
// List all signals of a device: name, sample type, unit and sample rate.
#include <opendaq/opendaq.h>

#include <chrono>
#include <iostream>
#include <thread>

// 取樣率 = 1 / (每個 tick 的秒數 * 每筆樣本相隔的 tick 數)
double sampleRate(const daq::SignalPtr& signal)
{
    const auto domain = signal.getDomainSignal();
    if (!domain.assigned() || !domain.getDescriptor().assigned())
        return 0.0;
    const auto descriptor = domain.getDescriptor();
    const auto rule = descriptor.getRule();
    const auto resolution = descriptor.getTickResolution();
    if (!resolution.assigned() || !rule.assigned() || rule.getType() != daq::DataRuleType::Linear)
        return 0.0;
    const double delta = rule.getParameters().get("delta");
    return static_cast<double>(resolution.getDenominator()) / (static_cast<double>(resolution.getNumerator()) * delta);
}

int main(int argc, char* argv[])
{
    const std::string connection = argc > 1 ? argv[1] : "daqref://device0";  // @param connection

    try
    {
        const daq::InstancePtr instance = daq::Instance();
        const daq::DevicePtr device = instance.addDevice(connection);

        // 有些串流裝置（例如 HBK BMX60）連線後才陸續通知有哪些訊號，所以最多等 5 秒
        for (int i = 0; i < 50 && device.getSignalsRecursive().getCount() == 0; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));

        for (const auto& signal : device.getSignalsRecursive())
        {
            const auto descriptor = signal.getDescriptor();
            if (!descriptor.assigned() || !signal.getDomainSignal().assigned())
                continue;  // 沒有時間軸的訊號，本身就是時間軸

            std::cout << signal.getName() << "\n"
                      << "  ID：" << signal.getGlobalId() << "\n"
                      << "  型別：" << daq::convertSampleTypeToString(descriptor.getSampleType()) << "\n"
                      << "  單位：" << (descriptor.getUnit().assigned() ? descriptor.getUnit().getSymbol().toStdString() : "（無）") << "\n"
                      << "  取樣率：" << sampleRate(signal) << " S/s\n";
        }
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "錯誤：" << e.what() << "\n";
        return 1;
    }
}
