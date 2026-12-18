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


#include "ui/sequence_panel.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "core/channel_registry.h"

namespace daq_studio
{

SequencePanel::SequencePanel(ChannelRegistry& registry, QWidget* parent) : QWidget(parent), registry_(registry), runner_(registry)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);

    auto* bar = new QHBoxLayout;
    auto* add = new QPushButton(tr("＋ 新增步驟"), this);
    auto* remove = new QPushButton(tr("刪除"), this);
    auto* up = new QPushButton(tr("上移"), this);
    auto* open = new QPushButton(tr("載入…"), this);
    auto* save = new QPushButton(tr("儲存…"), this);
    runButton_ = new QPushButton(tr("▶ 執行"), this);
    for (auto* b : {add, remove, up, open, save, runButton_})
        bar->addWidget(b);
    bar->addStretch();
    layout->addLayout(bar);

    table_ = new QTableWidget(0, 3, this);
    table_->setHorizontalHeaderLabels({tr("步驟"), tr("結果"), tr("說明")});
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->verticalHeader()->setVisible(false);
    layout->addWidget(table_, 1);
    summary_ = new QLabel(this);
    layout->addWidget(summary_);

    connect(add, &QPushButton::clicked, this, &SequencePanel::addStep);
    connect(remove, &QPushButton::clicked, this, &SequencePanel::removeStep);
    connect(up, &QPushButton::clicked, this, &SequencePanel::moveUp);
    connect(open, &QPushButton::clicked, this, &SequencePanel::load);
    connect(save, &QPushButton::clicked, this, &SequencePanel::save);
    connect(runButton_, &QPushButton::clicked, this, &SequencePanel::run);

    connect(&runner_, &SequenceRunner::stepStarted, this,
            [this](int i)
            {
                if (i >= 0 && i < table_->rowCount())
                {
                    table_->item(i, 1)->setText(tr("執行中…"));
                    table_->selectRow(i);
                }
            });
    connect(&runner_, &SequenceRunner::stepFinished, this,
            [this](int i, const StepResult& r)
            {
                if (i < 0 || i >= table_->rowCount())
                    return;
                table_->item(i, 1)->setText(r.passed ? tr("✔ 通過") : tr("✘ 失敗"));
                table_->item(i, 1)->setForeground(r.passed ? QColor(0x2c, 0x8a, 0x3c) : QColor(0xd6, 0x27, 0x28));
                table_->item(i, 2)->setText(r.detail);
            });
    connect(&runner_, &SequenceRunner::finished, this,
            [this](bool ok)
            {
                runButton_->setText(tr("▶ 執行"));
                summary_->setText(ok ? tr("<b style='color:#2c8a3c'>測試程序通過</b>") : tr("<b style='color:#d62728'>測試程序有失敗的步驟</b>"));
                Q_EMIT message(ok ? tr("測試程序通過") : tr("測試程序失敗"));
            });
}

void SequencePanel::setSteps(const std::vector<SequenceStep>& steps)
{
    steps_ = steps;
    rebuild();
}

void SequencePanel::rebuild()
{
    table_->setRowCount(0);
    for (const auto& s : steps_)
    {
        const int row = table_->rowCount();
        table_->insertRow(row);
        table_->setItem(row, 0, new QTableWidgetItem(QStringLiteral("%1. %2").arg(row + 1).arg(s.describe(&registry_))));
        table_->setItem(row, 1, new QTableWidgetItem());
        table_->setItem(row, 2, new QTableWidgetItem());
    }
    summary_->clear();
}

QStringList SequencePanel::resultLines() const
{
    QStringList lines;
    for (const auto& r : runner_.results())
        lines << QStringLiteral("%1  %2 - %3").arg(r.passed ? QStringLiteral("PASS") : QStringLiteral("FAIL"), r.text, r.detail);
    return lines;
}

void SequencePanel::addStep()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("新增測試步驟"));
    auto* form = new QFormLayout(&dlg);
    auto* type = new QComboBox(&dlg);
    type->addItem(tr("等待"), static_cast<int>(SequenceStep::Type::Wait));
    type->addItem(tr("檢查範圍（全部樣本都要在範圍內）"), static_cast<int>(SequenceStep::Type::CheckRange));
    type->addItem(tr("檢查平均值"), static_cast<int>(SequenceStep::Type::CheckMean));
    type->addItem(tr("錄製"), static_cast<int>(SequenceStep::Type::Record));
    auto* channel = new QComboBox(&dlg);
    for (const auto& c : registry_.channels())
        channel->addItem(c->name, c->id);
    auto spin = [&dlg](double lo, double hi, double v)
    {
        auto* s = new QDoubleSpinBox(&dlg);
        s->setRange(lo, hi);
        s->setDecimals(4);
        s->setValue(v);
        return s;
    };
    auto* seconds = spin(0.1, 86400, 5);
    seconds->setSuffix(tr(" 秒"));
    auto* min = spin(-1e12, 1e12, 0);
    auto* max = spin(-1e12, 1e12, 1);
    form->addRow(tr("類型"), type);
    form->addRow(tr("通道"), channel);
    form->addRow(tr("時間"), seconds);
    form->addRow(tr("下限"), min);
    form->addRow(tr("上限"), max);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    auto refresh = [&]
    {
        const auto t = static_cast<SequenceStep::Type>(type->currentData().toInt());
        const bool check = t == SequenceStep::Type::CheckRange || t == SequenceStep::Type::CheckMean;
        channel->setEnabled(check);
        min->setEnabled(check);
        max->setEnabled(check);
    };
    connect(type, &QComboBox::currentIndexChanged, &dlg, refresh);
    refresh();
    if (dlg.exec() != QDialog::Accepted)
        return;
    SequenceStep s;
    s.type = static_cast<SequenceStep::Type>(type->currentData().toInt());
    s.channelId = channel->currentData().toString();
    s.seconds = seconds->value();
    s.min = min->value();
    s.max = max->value();
    steps_.push_back(s);
    rebuild();
}

void SequencePanel::removeStep()
{
    const int row = table_->currentRow();
    if (row < 0 || row >= static_cast<int>(steps_.size()))
        return;
    steps_.erase(steps_.begin() + row);
    rebuild();
}

void SequencePanel::moveUp()
{
    const int row = table_->currentRow();
    if (row <= 0 || row >= static_cast<int>(steps_.size()))
        return;
    std::swap(steps_[static_cast<size_t>(row)], steps_[static_cast<size_t>(row - 1)]);
    rebuild();
    table_->selectRow(row - 1);
}

void SequencePanel::run()
{
    if (runner_.running())
    {
        runner_.stop();
        runButton_->setText(tr("▶ 執行"));
        summary_->setText(tr("已中止"));
        return;
    }
    if (steps_.empty())
    {
        Q_EMIT message(tr("測試程序是空的，請先新增步驟。"));
        return;
    }
    rebuild();
    runButton_->setText(tr("■ 中止"));
    runner_.start(steps_);
}

QString SequencePanel::saveToFile(const QString& path) const
{
    QJsonArray arr;
    for (const auto& s : steps_)
        arr.append(s.toJson());
    QJsonObject root;
    root[QStringLiteral("format")] = QStringLiteral("daq-studio-sequence");
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("steps")] = arr;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return tr("無法寫入檔案：%1").arg(path);
    f.write(QJsonDocument(root).toJson());
    return {};
}

QString SequencePanel::loadFromFile(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return tr("無法開啟檔案：%1").arg(path);
    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject() || doc.object()[QStringLiteral("format")].toString() != QLatin1String("daq-studio-sequence"))
        return tr("不是 openDAQ Studio 測試程序檔");
    std::vector<SequenceStep> steps;
    for (const auto& v : doc.object()[QStringLiteral("steps")].toArray())
        steps.push_back(SequenceStep::fromJson(v.toObject()));
    setSteps(steps);
    return {};
}

void SequencePanel::save()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("儲存測試程序"), QStringLiteral("sequence.daqseq"), tr("測試程序 (*.daqseq)"));
    if (path.isEmpty())
        return;
    const QString e = saveToFile(path);
    if (!e.isEmpty())
        Q_EMIT message(e);
}

void SequencePanel::load()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("載入測試程序"), QString(), tr("測試程序 (*.daqseq)"));
    if (path.isEmpty())
        return;
    const QString e = loadFromFile(path);
    if (!e.isEmpty())
        Q_EMIT message(e);
}

}  // namespace daq_studio
