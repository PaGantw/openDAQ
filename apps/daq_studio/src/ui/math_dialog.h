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

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;

namespace daq_studio
{

class ChannelRegistry;

// Creates a math channel: a formula of other channels (a, b, c ... in the order of the checked inputs),
// optionally followed by a filter.
class MathDialog : public QDialog
{
    Q_OBJECT

public:
    explicit MathDialog(ChannelRegistry& registry, QWidget* parent = nullptr);

    // Adds the math channel to the registry when the dialog is accepted.
    void accept() override;

private:
    void updateState();

    ChannelRegistry& registry_;
    QLineEdit* name_ = nullptr;
    QLineEdit* unit_ = nullptr;
    QListWidget* inputs_ = nullptr;
    QLineEdit* expression_ = nullptr;
    QLabel* message_ = nullptr;
    QComboBox* filter_ = nullptr;
    QDoubleSpinBox* cutoff_ = nullptr;
    QDoubleSpinBox* cutoff2_ = nullptr;
    QSpinBox* order_ = nullptr;
    QSpinBox* window_ = nullptr;
    QPushButton* ok_ = nullptr;
};

}  // namespace daq_studio
