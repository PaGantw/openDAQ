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

#include <QWidget>

#include <vector>

#include "ui/dashboard_panel.h"

class QComboBox;
class QLabel;

namespace daq_studio
{

// Round gauge for each selected channel with a configurable range.
class GaugePanel : public DashboardPanel
{
    Q_OBJECT

public:
    explicit GaugePanel(const AppContext& context, QWidget* parent = nullptr);
    QString typeId() const override { return QStringLiteral("gauge"); }
    QString typeName() const override { return tr("指針儀表"); }
    QString learnTopic() const override { return QStringLiteral("gauge-bar-xy"); }
    void refresh() override;
    void configure() override;
    QJsonObject save() const override;
    void load(const QJsonObject& json) override;

private:
    class Canvas;
    Canvas* canvas_ = nullptr;
    double min_ = -10.0;
    double max_ = 10.0;
};

// Bar graph (one bar per selected channel) with a configurable range and the channel alarm limits marked.
class BarPanel : public DashboardPanel
{
    Q_OBJECT

public:
    explicit BarPanel(const AppContext& context, QWidget* parent = nullptr);
    QString typeId() const override { return QStringLiteral("bar"); }
    QString typeName() const override { return tr("長條圖"); }
    QString learnTopic() const override { return QStringLiteral("gauge-bar-xy"); }
    void refresh() override;
    void configure() override;
    QJsonObject save() const override;
    void load(const QJsonObject& json) override;

private:
    class Canvas;
    Canvas* canvas_ = nullptr;
    double min_ = -10.0;
    double max_ = 10.0;
};

// X-Y plot: the first selected channel is the X axis, the others are Y.
class XyPanel : public DashboardPanel
{
    Q_OBJECT

public:
    explicit XyPanel(const AppContext& context, QWidget* parent = nullptr);
    QString typeId() const override { return QStringLiteral("xy"); }
    QString typeName() const override { return tr("X-Y 圖"); }
    QString learnTopic() const override { return QStringLiteral("gauge-bar-xy"); }
    void refresh() override;
    QJsonObject save() const override;
    void load(const QJsonObject& json) override;

private:
    class Canvas;
    Canvas* canvas_ = nullptr;
    QComboBox* windowCombo_ = nullptr;
};

// Live frequency spectrum of the selected channels.
class FftPanel : public DashboardPanel
{
    Q_OBJECT

public:
    explicit FftPanel(const AppContext& context, QWidget* parent = nullptr);
    QString typeId() const override { return QStringLiteral("fft"); }
    QString typeName() const override { return tr("頻譜 (FFT)"); }
    QString learnTopic() const override { return QStringLiteral("spectrum"); }
    void refresh() override;
    QJsonObject save() const override;
    void load(const QJsonObject& json) override;

private:
    class Canvas;
    Canvas* canvas_ = nullptr;
    QComboBox* sizeCombo_ = nullptr;
    QComboBox* windowCombo_ = nullptr;
    QComboBox* scaleCombo_ = nullptr;
    QLabel* peakLabel_ = nullptr;
    int tick_ = 0;
};

}  // namespace daq_studio
