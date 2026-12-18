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

#include <QImage>
#include <QJsonObject>
#include <QWidget>

#include <memory>
#include <vector>

#include "ui/dashboard_panel.h"

class QGridLayout;

namespace daq_studio
{

// One dashboard tab: a grid of panels.
class DashboardPage : public QWidget
{
    Q_OBJECT

public:
    explicit DashboardPage(const AppContext& context, QWidget* parent = nullptr);

    DashboardPanel* addPanel(const QString& typeId);
    void refresh();
    void setColumns(int columns);
    int columns() const { return columns_; }
    QImage picture() const;  // all panels, also those that are scrolled out of view

    QJsonObject save() const;
    void load(const QJsonObject& json);

Q_SIGNALS:
    void explainRequested(DashboardPanel* panel);

private:
    void relayout();
    void removePanel(DashboardPanel* panel);

    AppContext ctx_;
    QWidget* content_ = nullptr;
    QGridLayout* grid_ = nullptr;
    std::vector<DashboardPanel*> panels_;
    int columns_ = 1;
};

}  // namespace daq_studio
