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

#include <QElapsedTimer>

#include "ui/dashboard_panel.h"

class QComboBox;
class QCheckBox;
class QGridLayout;
class QLabel;
class QPushButton;

namespace daq_studio
{

class YtPlotWidget;

class YtPanel : public DashboardPanel
{
    Q_OBJECT

public:
    explicit YtPanel(const AppContext& context, QWidget* parent = nullptr);
    QString typeId() const override { return QStringLiteral("yt"); }
    QString typeName() const override { return tr("波形圖"); }
    QString learnTopic() const override { return QStringLiteral("plot"); }
    void fillMenu(QMenu& menu, const QPoint& pos) override;
    ChannelPtr channelAt(const QPoint& pos) const override;
    void refresh() override;
    QJsonObject save() const override;
    void load(const QJsonObject& json) override;

protected:
    void channelsChanged() override { dirty_ = true; }

private:
    void updateCursorInfo();
    void syncChannels();

    YtPlotWidget* plot_ = nullptr;
    QComboBox* windowCombo_ = nullptr;
    QCheckBox* lanes_ = nullptr;
    QPushButton* pauseButton_ = nullptr;
    QLabel* info_ = nullptr;
    bool dirty_ = true;
};

// One value on the numeric panel: the number is drawn as large as the tile allows.
class ValueTile : public QFrame
{
    Q_OBJECT

public:
    explicit ValueTile(ChannelPtr channel, QWidget* parent = nullptr);
    void refresh();
    const ChannelPtr& channel() const { return channel_; }
    QSize sizeHint() const override { return {240, 120}; }
    QSize minimumSizeHint() const override { return {170, 92}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    ChannelPtr channel_;
    QString value_;
    QString detail_;
    bool overLimit_ = false;
};

class NumericPanel : public DashboardPanel
{
    Q_OBJECT

public:
    explicit NumericPanel(const AppContext& context, QWidget* parent = nullptr);
    QString typeId() const override { return QStringLiteral("numeric"); }
    QString typeName() const override { return tr("數值顯示"); }
    QString learnTopic() const override { return QStringLiteral("numeric"); }
    void refresh() override;
    ChannelPtr channelAt(const QPoint& pos) const override;

protected:
    void channelsChanged() override { dirty_ = true; }
    void resizeEvent(QResizeEvent* event) override;

private:
    void rebuild();
    void relayout();

    QWidget* body_ = nullptr;
    QGridLayout* grid_ = nullptr;
    QLabel* empty_ = nullptr;
    std::vector<ValueTile*> tiles_;
    QElapsedTimer sinceRefresh_;
    int columns_ = 0;
    bool dirty_ = true;
};

}  // namespace daq_studio
