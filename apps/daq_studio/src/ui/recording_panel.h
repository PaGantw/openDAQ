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
#include <QString>
#include <QWidget>

#include <functional>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;

namespace daq_studio
{

class AcquisitionEngine;
class ChannelRegistry;
class Recorder;

// Controls for recording to files: folder, name, formats, time limit and trigger.
class RecordingPanel : public QWidget
{
    Q_OBJECT

public:
    RecordingPanel(ChannelRegistry& registry, AcquisitionEngine& engine, Recorder& recorder, QWidget* parent = nullptr);

    // Called to start acquisition when the user starts a recording while nothing is running.
    void setStartAcquisition(std::function<void()> callback) { startAcquisition_ = std::move(callback); }

    // For automated test sequences: same as pressing the button. Returns an error text, empty on success.
    QString folder() const;  // where recordings are saved
    QString startNow();
    void stopNow();

Q_SIGNALS:
    void message(const QString& text);

private Q_SLOTS:
    void toggle();
    void update();
    void chooseFolder();

private:
    void loadSettings();
    void saveSettings() const;
    void refreshTriggerChannels();

    ChannelRegistry& registry_;
    AcquisitionEngine& engine_;
    Recorder& recorder_;
    std::function<void()> startAcquisition_;

    QLineEdit* folder_ = nullptr;
    QLineEdit* baseName_ = nullptr;
    QCheckBox* csv_ = nullptr;
    QCheckBox* tdms_ = nullptr;
    QCheckBox* hdf5_ = nullptr;
    QDoubleSpinBox* splitSeconds_ = nullptr;
    QDoubleSpinBox* splitMegabytes_ = nullptr;
    QDoubleSpinBox* minFreeMegabytes_ = nullptr;
    QCheckBox* writeInfo_ = nullptr;
    QLabel* freeSpace_ = nullptr;
    QElapsedTimer freeSpaceClock_;
    QDoubleSpinBox* duration_ = nullptr;
    QCheckBox* triggered_ = nullptr;
    QComboBox* triggerChannel_ = nullptr;
    QDoubleSpinBox* level_ = nullptr;
    QComboBox* edge_ = nullptr;
    QDoubleSpinBox* pre_ = nullptr;
    QDoubleSpinBox* post_ = nullptr;
    QPushButton* button_ = nullptr;
    QLabel* status_ = nullptr;
    QTimer* timer_ = nullptr;
    QStringList lastFiles_;
};

}  // namespace daq_studio
