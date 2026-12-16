#include "ui/dashboard_panel.h"
#include "ui/panels.h"

namespace daq_studio
{

QList<QPair<QString, QString>> panelTypes()
{
    return {{QStringLiteral("yt"), QObject::tr("Y-t 波形圖")}, {QStringLiteral("numeric"), QObject::tr("數值顯示")}};
}

std::unique_ptr<DashboardPanel> createPanel(const QString& typeId, const AppContext& context)
{
    if (typeId == QLatin1String("yt"))
        return std::make_unique<YtPanel>(context);
    if (typeId == QLatin1String("numeric"))
        return std::make_unique<NumericPanel>(context);
    return nullptr;
}

}  // namespace daq_studio
