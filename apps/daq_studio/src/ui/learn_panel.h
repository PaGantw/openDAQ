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

#include <functional>
#include <memory>

#include "learn/learn_library.h"

class QComboBox;
class QFormLayout;
class QLabel;
class QPlainTextEdit;
class QProcess;
class QPushButton;
class QTabWidget;
class QTemporaryDir;
class QTextBrowser;
class QToolButton;

namespace daq_studio
{

class CodeHighlighter;

// Help panel: explanation, an example program that can be changed, run and exported, and the source code of
// openDAQ Studio itself.
class LearnPanel : public QWidget
{
    Q_OBJECT

public:
    enum Tab
    {
        Explanation,
        Example,
        Source
    };

    explicit LearnPanel(QWidget* parent = nullptr);
    ~LearnPanel() override;

    void showTopic(const QString& id, const LearnValues& values = {});
    QString currentTopic() const { return topic_.id; }
    void showTab(Tab tab);

    // Connection strings of the connected devices, offered in the "connection" field.
    void setConnections(std::function<QStringList()> connections) { connections_ = std::move(connections); }

    void setPython(bool python);
    void setParameter(const QString& name, const QString& value);
    void runExample();
    bool running() const;
    QString code() const;
    QString output() const;

Q_SIGNALS:
    void exampleFinished(int exitCode);  // -1 when it could not be started or crashed

private:
    QWidget* createExampleTab();
    QWidget* createSourceTab();
    void rebuildParameters();
    void updateCode();
    void updateSource();
    void updateMarkdown();
    void updateRunButton();
    void exportExample();
    void goBack();
    void appendOutput(const QString& text);
    void fail(const QString& text);

    LearnTopic topic_;
    LearnValues values_;
    QStringList history_;
    std::function<QStringList()> connections_;

    QToolButton* back_ = nullptr;
    QComboBox* topics_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    QTextBrowser* text_ = nullptr;

    QPushButton* cppButton_ = nullptr;
    QPushButton* pythonButton_ = nullptr;
    QFormLayout* form_ = nullptr;
    QPlainTextEdit* code_ = nullptr;
    CodeHighlighter* codeHighlighter_ = nullptr;
    QPushButton* run_ = nullptr;
    QLabel* hint_ = nullptr;
    QPlainTextEdit* output_ = nullptr;

    QComboBox* sources_ = nullptr;
    QLabel* sourceFile_ = nullptr;
    QPlainTextEdit* source_ = nullptr;

    QProcess* process_ = nullptr;
    std::unique_ptr<QTemporaryDir> scriptFolder_;
    bool stoppedByUser_ = false;
};

}  // namespace daq_studio
