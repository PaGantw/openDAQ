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

#include <QHash>
#include <QJsonObject>
#include <QJsonArray>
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

    // User settings (name, unit, scaling, color, limits) as JSON. loadSettings() also remembers the settings of
    // channels that are not connected, so they are applied when the device is added later. The tare value is not
    // stored because it only makes sense for the running measurement.
    QByteArray saveSettings() const;
    // Math channels are part of project files only (device channel settings are kept per device in saveSettings()).
    QJsonArray mathChannelsToJson() const;
    void mathChannelsFromJson(const QJsonArray& array);
    void removeMathChannels();
    void loadSettings(const QByteArray& json);

    // Settings changed by the user in the table
    void rename(const ChannelPtr& channel, const QString& name);
    void setUnit(const ChannelPtr& channel, const QString& unit);
    void setColor(const ChannelPtr& channel, const QColor& color);
    void notifySettingsChanged() { Q_EMIT settingsChanged(); }

Q_SIGNALS:
    void channelsChanged();
    void settingsChanged();  // name, unit, scaling, color or limits

private:
    QColor nextColor();
    static QJsonObject toJson(const Channel& channel);
    static void applyJson(Channel& channel, const QJsonObject& json);

    std::vector<ChannelPtr> channels_;
    QHash<QString, QJsonObject> stored_;  // by storageKey
    int colorIndex_ = 0;
    int mathCounter_ = 0;
};

}  // namespace daq_studio
