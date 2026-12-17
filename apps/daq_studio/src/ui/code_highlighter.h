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

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

namespace daq_studio
{

// Syntax colors for C++ and Python in the current theme.
class CodeHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT

public:
    enum class Language
    {
        Cpp,
        Python
    };

    explicit CodeHighlighter(QTextDocument* document);
    void setLanguage(Language language);

protected:
    void highlightBlock(const QString& text) override;

private:
    void updateRules();

    struct Rule
    {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    QVector<Rule> rules_;
    QRegularExpression stringsAndComments_;
    QTextCharFormat stringFormat_;
    QTextCharFormat commentFormat_;
    Language language_ = Language::Cpp;
};

}  // namespace daq_studio
