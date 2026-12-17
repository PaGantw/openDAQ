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
#include <QString>
#include <QStringList>

#include <vector>

namespace daq_studio
{

// Everything that goes into a PDF test report.
struct ReportData
{
    QString title;
    QString operatorName;
    QString notes;
    QString sourceFile;           // recording the statistics belong to
    QImage plot;                  // screenshot of the waveform (may be empty)
    QStringList statHeader;       // column titles of the statistics table
    std::vector<QStringList> statRows;
    QStringList alarmLines;       // one text line per alarm event
    QStringList sequenceLines;    // one text line per test step, e.g. "PASS  Check ..."
    bool hasSequence = false;
    bool sequencePassed = true;
};

// Writes an A4 PDF. Returns an empty string on success, otherwise a readable error.
QString writeReportPdf(const QString& path, const ReportData& data);

}  // namespace daq_studio
