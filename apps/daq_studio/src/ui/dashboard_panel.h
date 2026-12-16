/*
 * Copyright 2022-2026 openDAQ d.o.o.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <QFrame>
#include <QJsonObject>
#include <QStringList>

#include <memory>
#include <vector>

#include "core/channel.h"

class QLabel;
class QMenu;
class QToolButton;
class QVBoxLayout;

namespace daq_studio
{

class ChannelRegistry;
class AcquisitionEngine;
class DaqSession;

// Objects shared by all panels.
struct AppContext
{
    ChannelRegistry* registry = nullptr;
    AcquisitionEngine* engine = nullptr;
    DaqSession* session = nullptr;
};

// A tile on a dashboard page (plot, numeric display, gauge ...).
class DashboardPanel : public QFrame
{
    Q_OBJECT

public:
    DashboardPanel(const AppContext& context, QWidget* parent = nullptr);

    virtual QString typeId() const = 0;
    virtual QString typeName() const = 0;
    virtual void refresh() = 0;  // called about 20 times per second while the page is visible
    virtual QString learnTopic() const = 0;  // topic of the "explain" command
    virtual void fillMenu(QMenu& menu, const QPoint& pos);          // context menu entries, pos in panel coordinates
    virtual ChannelPtr channelAt(const QPoint&) const { return nullptr; }  // channel under the mouse, when there is one
    virtual void configure();    // default: choose channels
    virtual QJsonObject save() const;
    virtual void load(const QJsonObject& json);

    // Channels shown by the panel; an empty selection means "all enabled channels".
    std::vector<ChannelPtr> channels() const;
    void setChannelIds(const QStringList& ids) { channelIds_ = ids; channelsChanged(); }
    const QStringList& channelIds() const { return channelIds_; }

    void setTitle(const QString& title);

Q_SIGNALS:
    void removeRequested(DashboardPanel* panel);
    void explainRequested(DashboardPanel* panel);

protected:
    virtual void channelsChanged() {}
    void setBody(QWidget* body);

    AppContext ctx_;

private:
    void updateIcons();

    QStringList channelIds_;
    QLabel* titleLabel_ = nullptr;
    QToolButton* explainButton_ = nullptr;
    QToolButton* configButton_ = nullptr;
    QToolButton* closeButton_ = nullptr;
    QVBoxLayout* bodyLayout_ = nullptr;
};

// Creates panels by type id. Types: yt, numeric, gauge, bar, xy, fft, table.
std::unique_ptr<DashboardPanel> createPanel(const QString& typeId, const AppContext& context);
QList<QPair<QString, QString>> panelTypes();  // (typeId, display name)

}  // namespace daq_studio
