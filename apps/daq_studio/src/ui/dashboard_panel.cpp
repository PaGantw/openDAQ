#include "ui/dashboard_panel.h"

#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/channel_registry.h"
#include "ui/channel_select_dialog.h"

namespace daq_studio
{

DashboardPanel::DashboardPanel(const AppContext& context, QWidget* parent)
    : QFrame(parent)
    , ctx_(context)
{
    setFrameShape(QFrame::StyledPanel);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(4, 2, 4, 4);
    outer->setSpacing(2);

    auto* header = new QHBoxLayout();
    titleLabel_ = new QLabel(this);
    QFont f = titleLabel_->font();
    f.setBold(true);
    titleLabel_->setFont(f);
    header->addWidget(titleLabel_, 1);
    auto* configButton = new QToolButton(this);
    configButton->setText(QStringLiteral("⚙"));
    configButton->setToolTip(tr("設定"));
    configButton->setAutoRaise(true);
    auto* closeButton = new QToolButton(this);
    closeButton->setText(QStringLiteral("✕"));
    closeButton->setToolTip(tr("移除此面板"));
    closeButton->setAutoRaise(true);
    header->addWidget(configButton);
    header->addWidget(closeButton);
    outer->addLayout(header);

    bodyLayout_ = new QVBoxLayout();
    bodyLayout_->setContentsMargins(0, 0, 0, 0);
    outer->addLayout(bodyLayout_, 1);

    connect(configButton, &QToolButton::clicked, this, [this] { configure(); });
    connect(closeButton, &QToolButton::clicked, this, [this] { Q_EMIT removeRequested(this); });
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
