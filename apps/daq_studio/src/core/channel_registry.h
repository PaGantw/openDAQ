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

#include <QObject>
#include <QVector>

#include <vector>

#include "core/channel.h"
#include "core/daq_session.h"

namespace daq_studio
{

// The list of all channels the user can work with: numeric signals of the connected devices plus math channels.
// Settings the user made (name, scaling, enabled ...) survive device refreshes as long as the signal id stays.
class ChannelRegistry : public QObject
{
    Q_OBJECT

public:
    explicit ChannelRegistry(QObject* parent = nullptr);

    const std::vector<ChannelPtr>& channels() const { return channels_; }
    std::vector<ChannelPtr> enabledChannels() const;
    std::vector<ChannelPtr> deviceChannels() const;  // enabled, non-math
    ChannelPtr find(const QString& id) const;

    // Synchronizes device channels with the current devices. New channels are enabled automatically
    // until maxAutoEnabled channels are active.
    void refresh(const QVector<DeviceSnapshot>& devices, int maxAutoEnabled = 8);

    ChannelPtr addMathChannel(const QString& name);
    void remove(const QString& id);
    void setEnabled(const ChannelPtr& channel, bool enabled);
    void notifyChanged() { Q_EMIT channelsChanged(); }

    // Project persistence of user settings
    QByteArray saveSettings() const;
    void loadSettings(const QByteArray& json);

Q_SIGNALS:
    void channelsChanged();

private:
    QColor nextColor();

    std::vector<ChannelPtr> channels_;
    int colorIndex_ = 0;
    int mathCounter_ = 0;
};

}  // namespace daq_studio
