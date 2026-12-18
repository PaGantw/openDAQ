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


#include "ui/app_options.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

namespace daq_studio
{

AppOptions& AppOptions::instance()
{
    static AppOptions options;
    return options;
}

AppOptions::AppOptions()
{
    QSettings s;
    showGaps_ = s.value(QStringLiteral("options/showGaps"), true).toBool();
    allPoints_ = s.value(QStringLiteral("options/allPoints"), false).toBool();
    maxPoints_ = s.value(QStringLiteral("options/maxPoints"), 500000).toInt();
    gapStatistics_ = s.value(QStringLiteral("options/gapStatistics"), true).toBool();
}

void AppOptions::save() const
{
    QSettings s;
    s.setValue(QStringLiteral("options/showGaps"), showGaps_);
    s.setValue(QStringLiteral("options/allPoints"), allPoints_);
    s.setValue(QStringLiteral("options/maxPoints"), maxPoints_);
    s.setValue(QStringLiteral("options/gapStatistics"), gapStatistics_);
}

void AppOptions::setShowGaps(bool on)
{
    showGaps_ = on;
    save();
    Q_EMIT changed();
}

void AppOptions::setAllPoints(bool on)
{
    allPoints_ = on;
    save();
    Q_EMIT changed();
}

void AppOptions::setMaxPoints(int points)
{
    maxPoints_ = std::max(1000, points);
    save();
    Q_EMIT changed();
}

void AppOptions::setGapStatistics(bool on)
{
    gapStatistics_ = on;
    save();
    Q_EMIT changed();
}

void showOptionsDialog(QWidget* parent)
{
    auto& o = AppOptions::instance();
    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("顯示選項"));
    auto* layout = new QVBoxLayout(&dlg);
    auto* form = new QFormLayout;
    layout->addLayout(form);

    auto* gaps = new QCheckBox(QObject::tr("在波形上標示缺漏區段（橘色底色，線條在缺漏處斷開）"), &dlg);
    gaps->setChecked(o.showGaps());
    auto* all = new QCheckBox(QObject::tr("繪製每一個取樣點（不降取樣）"), &dlg);
    all->setChecked(o.allPoints());
    all->setToolTip(QObject::tr("預設每個像素只畫最小值與最大值，速度快又不會漏掉尖峰。勾選後畫出全部點，資料量大時會變慢。"));
    auto* max = new QSpinBox(&dlg);
    max->setRange(1000, 20000000);
    max->setSingleStep(100000);
    max->setValue(o.maxPoints());
    max->setEnabled(all->isChecked());
    max->setToolTip(QObject::tr("畫面內超過這個點數時，仍會改用每像素最小／最大值"));
    auto* stats = new QCheckBox(QObject::tr("統計表與報表列出缺漏次數與缺漏時間"), &dlg);
    stats->setChecked(o.gapStatistics());
    form->addRow(gaps);
    form->addRow(all);
    form->addRow(QObject::tr("全部繪製的點數上限"), max);
    form->addRow(stats);
    QObject::connect(all, &QCheckBox::toggled, max, &QWidget::setEnabled);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted)
        return;
    o.setShowGaps(gaps->isChecked());
    o.setAllPoints(all->isChecked());
    o.setMaxPoints(max->value());
    o.setGapStatistics(stats->isChecked());
}

}  // namespace daq_studio
