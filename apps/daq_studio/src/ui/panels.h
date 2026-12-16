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
    QString typeName() const override { return tr("Y-t 波形圖"); }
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

class NumericPanel : public DashboardPanel
{
    Q_OBJECT

public:
    explicit NumericPanel(const AppContext& context, QWidget* parent = nullptr);
    QString typeId() const override { return QStringLiteral("numeric"); }
    QString typeName() const override { return tr("數值顯示"); }
    void refresh() override;

protected:
    void channelsChanged() override { dirty_ = true; }

private:
    struct Tile
    {
        ChannelPtr channel;
        QLabel* name = nullptr;
        QLabel* value = nullptr;
        QLabel* detail = nullptr;
    };
    void rebuild();

    QWidget* body_ = nullptr;
    QGridLayout* grid_ = nullptr;
    std::vector<Tile> tiles_;
    bool dirty_ = true;
};

}  // namespace daq_studio
