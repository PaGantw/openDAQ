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

#include "core/test_sequence.h"

class QPushButton;
class QTableWidget;
class QLabel;

namespace daq_studio
{

class ChannelRegistry;

// Edit, run and save automated test sequences (wait / check / record steps).
class SequencePanel : public QWidget
{
    Q_OBJECT

public:
    SequencePanel(ChannelRegistry& registry, QWidget* parent = nullptr);

    SequenceRunner& runner() { return runner_; }
    const std::vector<SequenceStep>& steps() const { return steps_; }
    void setSteps(const std::vector<SequenceStep>& steps);
    // Lines for the PDF report ("PASS  step - detail").
    QStringList resultLines() const;

    QString saveToFile(const QString& path) const;
    QString loadFromFile(const QString& path);

Q_SIGNALS:
    void message(const QString& text);

private Q_SLOTS:
    void addStep();
    void removeStep();
    void moveUp();
    void run();
    void save();
    void load();

private:
    void rebuild();

    ChannelRegistry& registry_;
    SequenceRunner runner_;
    std::vector<SequenceStep> steps_;
    QTableWidget* table_ = nullptr;
    QPushButton* runButton_ = nullptr;
    QLabel* summary_ = nullptr;
};

}  // namespace daq_studio
