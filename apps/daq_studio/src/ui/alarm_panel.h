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

class QLabel;
class QTableView;
class QTimer;

namespace daq_studio
{

class AlarmMonitor;

// Alarm log: one row for every time a channel left or re-entered its limits.
class AlarmPanel : public QWidget
{
    Q_OBJECT

public:
    explicit AlarmPanel(AlarmMonitor& monitor, QWidget* parent = nullptr);

private Q_SLOTS:
    void rebuild();
    void updateSummary();

private:
    class Model;

    AlarmMonitor& monitor_;
    Model* model_ = nullptr;
    QTableView* table_ = nullptr;
    QLabel* summary_ = nullptr;
    QTimer* timer_ = nullptr;
    bool changed_ = false;
};

}  // namespace daq_studio
