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

#include <QString>
#include <QTextStream>

namespace daq_studio
{

// Connection troubleshooting without the GUI (daq_studio --diagnose <connection-string>).
// Prints the loaded modules and the connection string prefixes they support, the devices
// found by discovery, then connects and reads data from every signal for a few seconds.
// The full openDAQ debug log is written to logFile.
// Returns 0 if at least one signal delivered samples.
int runDiagnose(QTextStream& out, const QString& modulePath, const QString& connectionString, const QString& logFile);

}  // namespace daq_studio
