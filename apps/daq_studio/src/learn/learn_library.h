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

// LearnLibrary: the "how is this programmed?" help content.
// Topics (learn/topics/*.md), example programs (learn/examples) and the openDAQ Studio source files they refer to are
// compiled into the program as Qt resources, so the code shown to the user is always the code that was built.

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

namespace daq_studio
{

struct LearnParameter
{
    QString name;          // matches "@param <name>" in the example source
    QString label;
    QString defaultValue;
};

struct LearnSource
{
    QString file;      // path relative to the repository root
    QString fragment;  // learn region ("add-device") or function ("Class::function"), empty = whole file
    QString label;
};

struct LearnTopic
{
    QString id;
    QString title;
    int order = 0;
    QString example;  // file name without extension, empty = no example
    QVector<LearnParameter> parameters;
    QVector<LearnSource> sources;
    QStringList related;
    QString markdown;

    bool valid() const { return !id.isEmpty(); }
};

using LearnValues = QHash<QString, QString>;

class LearnLibrary
{
public:
    static const LearnLibrary& instance();

    const QVector<LearnTopic>& topics() const { return topics_; }
    LearnTopic topic(const QString& id) const;  // invalid topic when the id is unknown

    // Example source with the "@param" lines changed to the given values (missing values keep the default).
    static QString cppExample(const LearnTopic& topic, const LearnValues& values = {});
    static QString pythonExample(const LearnTopic& topic, const LearnValues& values = {});
    // Values in the order the example expects them on the command line.
    static QStringList arguments(const LearnTopic& topic, const LearnValues& values);

    // The region of the source file, or an empty string when it does not exist.
    static QString sourceCode(const LearnSource& source);

    // Writes a project that can be built on its own: main.cpp, main.py, CMakeLists.txt and README.md.
    // Returns an error text, empty on success. Existing files are not overwritten.
    static QString exportProject(const LearnTopic& topic, const LearnValues& values, const QString& folder);

    static QString applyParameters(const QString& code, const LearnTopic& topic, const LearnValues& values);

private:
    LearnLibrary();
    QVector<LearnTopic> topics_;
};

}  // namespace daq_studio
