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
#include <QStringList>

class QListWidget;
class QCheckBox;

namespace daq_studio
{

class ChannelRegistry;

class ChannelSelectDialog : public QDialog
{
    Q_OBJECT

public:
    ChannelSelectDialog(ChannelRegistry& registry, const QStringList& selected, QWidget* parent = nullptr);
    QStringList selectedIds() const;  // empty = all enabled channels

private:
    QListWidget* list_ = nullptr;
    QCheckBox* all_ = nullptr;
};

}  // namespace daq_studio
