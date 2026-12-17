#include "ui/dashboard_panel.h"
#include "ui/panels.h"
#include "ui/panels_extra.h"

namespace daq_studio
{

QList<QPair<QString, QString>> panelTypes()
{
    return {{QStringLiteral("yt"), QObject::tr("波形圖")},        {QStringLiteral("numeric"), QObject::tr("數值顯示")},
            {QStringLiteral("gauge"), QObject::tr("指針儀表")},   {QStringLiteral("bar"), QObject::tr("長條圖")},
            {QStringLiteral("xy"), QObject::tr("X-Y 圖")},        {QStringLiteral("fft"), QObject::tr("頻譜 (FFT)")}};
}

std::unique_ptr<DashboardPanel> createPanel(const QString& typeId, const AppContext& context)
{
    if (typeId == QLatin1String("yt"))
        return std::make_unique<YtPanel>(context);
    if (typeId == QLatin1String("numeric"))
        return std::make_unique<NumericPanel>(context);
    if (typeId == QLatin1String("gauge"))
        return std::make_unique<GaugePanel>(context);
    if (typeId == QLatin1String("bar"))
        return std::make_unique<BarPanel>(context);
    if (typeId == QLatin1String("xy"))
        return std::make_unique<XyPanel>(context);
    if (typeId == QLatin1String("fft"))
        return std::make_unique<FftPanel>(context);
    return nullptr;
}

}  // namespace daq_studio
