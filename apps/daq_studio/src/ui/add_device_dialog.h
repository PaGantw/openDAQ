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

#include <QDialog>

class QLineEdit;
class QPushButton;
class QTableWidget;

namespace daq_studio
{

class DaqSession;

// Lists devices found by openDAQ (simulated + LAN discovery) and lets the user
// pick one or type a connection string manually.
class AddDeviceDialog : public QDialog
{
    Q_OBJECT

public:
    AddDeviceDialog(DaqSession& session, QWidget* parent = nullptr);

    QString connectionString() const;

private Q_SLOTS:
    void refresh();
    void onSelectionChanged();

private:
    DaqSession& session_;
    QTableWidget* table_ = nullptr;
    QLineEdit* connectionEdit_ = nullptr;
    QPushButton* refreshButton_ = nullptr;
};

}  // namespace daq_studio
