#include "ui/dashboard_panel.h"

#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QMenu>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/channel_registry.h"
#include "ui/channel_select_dialog.h"
#include "ui/theme.h"

namespace daq_studio
{

DashboardPanel::DashboardPanel(const AppContext& context, QWidget* parent)
    : QFrame(parent)
    , ctx_(context)
{
    setProperty("card", true);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(12, 8, 10, 10);
    outer->setSpacing(6);

    auto* header = new QHBoxLayout();
    header->setSpacing(2);
    titleLabel_ = new QLabel(this);
    titleLabel_->setProperty("cardTitle", true);
    header->addWidget(titleLabel_, 1);
    const auto addButton = [&](const QString& toolTip)
    {
        auto* button = new QToolButton(this);
        button->setToolTip(toolTip);
        button->setAccessibleName(toolTip);
        button->setIconSize({16, 16});
        header->addWidget(button);
        return button;
    };
    explainButton_ = addButton(tr("說明：這個面板的程式怎麼寫"));
    configButton_ = addButton(tr("選擇通道"));
    closeButton_ = addButton(tr("移除這個面板"));
    outer->addLayout(header);

    bodyLayout_ = new QVBoxLayout();
    bodyLayout_->setContentsMargins(0, 0, 0, 0);
    outer->addLayout(bodyLayout_, 1);

    connect(explainButton_, &QToolButton::clicked, this, [this] { Q_EMIT explainRequested(this); });
    connect(configButton_, &QToolButton::clicked, this, [this] { configure(); });
    connect(closeButton_, &QToolButton::clicked, this, [this] { Q_EMIT removeRequested(this); });
    connect(&Theme::instance(), &Theme::changed, this, &DashboardPanel::updateIcons);
    updateIcons();
}

void DashboardPanel::updateIcons()
{
    const QColor color = Theme::colors().textMuted;
    explainButton_->setIcon(Theme::icon(QStringLiteral("code"), color));
    configButton_->setIcon(Theme::icon(QStringLiteral("settings"), color));
    closeButton_->setIcon(Theme::icon(QStringLiteral("close"), color));
}

void DashboardPanel::fillMenu(QMenu& menu, const QPoint&)
{
    menu.addAction(Theme::icon(QStringLiteral("settings")), tr("選擇通道…"), this, [this] { configure(); });
    menu.addAction(Theme::icon(QStringLiteral("close")), tr("移除面板"), this, [this] { Q_EMIT removeRequested(this); });
}

void DashboardPanel::setTitle(const QString& title)
{
    titleLabel_->setText(title);
}

void DashboardPanel::setBody(QWidget* body)
{
    bodyLayout_->addWidget(body);
}

void DashboardPanel::configure()
{
    ChannelSelectDialog dialog(*ctx_.registry, channelIds_, this);
    if (dialog.exec() == QDialog::Accepted)
        setChannelIds(dialog.selectedIds());
}

QJsonObject DashboardPanel::save() const
{
    QJsonObject o;
    o[QStringLiteral("type")] = typeId();
    o[QStringLiteral("channels")] = QJsonArray::fromStringList(channelIds_);
    return o;
}

void DashboardPanel::load(const QJsonObject& json)
{
    channelIds_.clear();
    for (const auto& v : json[QStringLiteral("channels")].toArray())
        channelIds_ << v.toString();
    channelsChanged();
}

std::vector<ChannelPtr> DashboardPanel::channels() const
{
    std::vector<ChannelPtr> result;
    if (channelIds_.isEmpty())
    {
        for (const auto& c : ctx_.registry->enabledChannels())
            result.push_back(c);
        return result;
    }
    for (const auto& id : channelIds_)
        if (auto c = ctx_.registry->find(id))
            result.push_back(c);
    return result;
}

}  // namespace daq_studio
