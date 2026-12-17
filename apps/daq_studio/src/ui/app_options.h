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

namespace daq_studio
{

// User options that change how data is shown or reported. Stored with QSettings, changes are announced with changed().
class AppOptions : public QObject
{
    Q_OBJECT

public:
    static AppOptions& instance();

    // Plots
    bool showGaps() const { return showGaps_; }                  // shade missing data and break the line there
    bool allPoints() const { return allPoints_; }                // draw every sample instead of min/max per pixel
    int maxPoints() const { return maxPoints_; }                 // limit when drawing every sample
    // Playback table and reports
    bool gapStatistics() const { return gapStatistics_; }        // gap count and duration in the statistics table and report

    void setShowGaps(bool on);
    void setAllPoints(bool on);
    void setMaxPoints(int points);
    void setGapStatistics(bool on);

Q_SIGNALS:
    void changed();

private:
    AppOptions();
    void save() const;

    bool showGaps_ = true;
    bool allPoints_ = false;
    int maxPoints_ = 500000;
    bool gapStatistics_ = true;
};

// Dialog with all options (menu: 檢視 > 顯示選項).
void showOptionsDialog(class QWidget* parent);

}  // namespace daq_studio
