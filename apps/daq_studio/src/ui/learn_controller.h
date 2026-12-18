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
#include <QObject>
#include <QPointer>
#include <QVector>

#include <functional>

#include "learn/learn_library.h"

class QMenu;
class QWidget;

namespace daq_studio
{

struct LearnRequest
{
    QString topic;
    LearnValues values;  // values of the clicked object, shown in the example (e.g. its connection string)
};

// Adds "explain" to the context menu of every part of the window, and provides the explain mode in which a
// click on any part opens its topic. Widgets are registered with attach(); for a widget that is not registered
// the closest registered parent is used.
class LearnController : public QObject
{
    Q_OBJECT

public:
    using Resolver = std::function<LearnRequest(const QPoint& pos)>;  // pos in widget coordinates
    using MenuFiller = std::function<void(QMenu& menu, const QPoint& pos)>;

    explicit LearnController(QObject* parent = nullptr);
    ~LearnController() override;

    void attach(QWidget* widget, Resolver resolver, MenuFiller filler = {});
    void attach(QWidget* widget, const QString& topic);
    // Clicks inside this widget keep working in explain mode (the help panel itself).
    void exclude(QWidget* widget) { excluded_.push_back(widget); }

    bool explainMode() const { return explainMode_; }
    void setExplainMode(bool on);

    LearnRequest requestAt(QWidget* widget, const QPoint& globalPos) const;
    // Builds the context menu of the widget; false when nothing is registered for it.
    bool buildMenu(QMenu& menu, QWidget* widget, const QPoint& globalPos);

Q_SIGNALS:
    void explainRequested(const QString& topic, const daq_studio::LearnValues& values);
    void explainModeChanged(bool on);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct Entry
    {
        Resolver resolver;
        MenuFiller filler;
    };
    QWidget* registeredWidget(QWidget* widget) const;
    bool isExcluded(QWidget* widget) const;
    void highlight(QWidget* widget);

    QHash<QObject*, Entry> entries_;
    QVector<QPointer<QWidget>> excluded_;
    QPointer<QWidget> overlay_;
    bool explainMode_ = false;
};

}  // namespace daq_studio
