#include "ui/dashboard_page.h"

#include <QGridLayout>
#include <QJsonArray>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

namespace daq_studio
{

DashboardPage::DashboardPage(const AppContext& context, QWidget* parent)
    : QWidget(parent)
    , ctx_(context)
{
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    content_ = new QWidget(scroll);
    grid_ = new QGridLayout(content_);
    grid_->setContentsMargins(4, 4, 4, 4);
    scroll->setWidget(content_);
    outer->addWidget(scroll);
}

DashboardPanel* DashboardPage::addPanel(const QString& typeId)
{
    auto panel = createPanel(typeId, ctx_);
    if (!panel)
        return nullptr;
    auto* raw = panel.release();
    raw->setParent(content_);
    raw->setMinimumHeight(raw->typeId() == QLatin1String("numeric") ? 140 : 280);
    connect(raw, &DashboardPanel::removeRequested, this, &DashboardPage::removePanel);
    panels_.push_back(raw);
    relayout();
    return raw;
}

void DashboardPage::removePanel(DashboardPanel* panel)
{
    panels_.erase(std::remove(panels_.begin(), panels_.end(), panel), panels_.end());
    panel->deleteLater();
    relayout();
}

void DashboardPage::setColumns(int columns)
{
    columns_ = std::clamp(columns, 1, 4);
    relayout();
}

void DashboardPage::relayout()
{
    while (grid_->count() > 0)
        delete grid_->takeAt(0);
    int index = 0;
    for (auto* panel : panels_)
    {
        grid_->addWidget(panel, index / columns_, index % columns_);
        panel->show();
        ++index;
    }
    const int rows = static_cast<int>((panels_.size() + columns_ - 1) / columns_);
    for (int r = 0; r < rows; ++r)
        grid_->setRowStretch(r, 1);
}

void DashboardPage::refresh()
{
    for (auto* panel : panels_)
        panel->refresh();
}

QJsonObject DashboardPage::save() const
{
    QJsonObject o;
    o[QStringLiteral("columns")] = columns_;
    QJsonArray array;
    for (auto* panel : panels_)
        array.push_back(panel->save());
    o[QStringLiteral("panels")] = array;
    return o;
}

void DashboardPage::load(const QJsonObject& json)
{
    for (auto* panel : panels_)
        panel->deleteLater();
    panels_.clear();
    columns_ = std::clamp(json[QStringLiteral("columns")].toInt(1), 1, 4);
    for (const auto& value : json[QStringLiteral("panels")].toArray())
    {
        const auto o = value.toObject();
        if (auto* panel = addPanel(o[QStringLiteral("type")].toString()))
            panel->load(o);
    }
    relayout();
}

}  // namespace daq_studio
