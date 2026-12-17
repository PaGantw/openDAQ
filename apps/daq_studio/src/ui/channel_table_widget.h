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

#include "core/channel.h"

class QMenu;
class QTableWidget;
class QTableWidgetItem;
class QTimer;

namespace daq_studio
{

class ChannelRegistry;

// Channel list (like a channel setup table): show/hide, name, scaling, tare and alarm limits.
class ChannelTableWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ChannelTableWidget(ChannelRegistry& registry, QWidget* parent = nullptr);

    struct Hit
    {
        ChannelPtr channel;  // null when the mouse is not over a row
        QString topic;       // help topic of the column
    };
    Hit hit(const QPoint& pos) const;
    void fillMenu(QMenu& menu, const QPoint& pos);

private Q_SLOTS:
    void rebuild();
    void refreshValues();
    void onItemChanged(QTableWidgetItem* item);

private:
    enum Column
    {
        ColShow,
        ColName,
        ColDevice,
        ColUnit,
        ColRate,
        ColScaleA,
        ColScaleB,
        ColValue,
        ColTare,
        ColAlarm,
        ColLow,
        ColHigh,
        ColGaps,
        ColCount
    };

    void chooseColor(const ChannelPtr& channel);
    void twoPointCalibration(const ChannelPtr& channel);

    ChannelRegistry& registry_;
    QTableWidget* table_ = nullptr;
    QTimer* timer_ = nullptr;
    bool updating_ = false;
};

}  // namespace daq_studio
