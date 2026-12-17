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


#include "ui/logo_strip.h"

#include <algorithm>

#include <QPainter>
#include <QPixmap>

namespace daq_studio
{

namespace
{
const char* const kLogos[] = {":/logos/hbk.png", ":/logos/tolsolution.png", ":/logos/opendaq.png"};
constexpr int kPad = 12;
constexpr int kGap = 28;

QPixmap load(const char* path, int height)
{
    return QPixmap(QString::fromLatin1(path)).scaledToHeight(height, Qt::SmoothTransformation);
}
}  // namespace

LogoStrip::LogoStrip(int logoHeight, QWidget* parent) : QWidget(parent), logoHeight_(logoHeight)
{
    setAccessibleName(tr("HBK、Tolsolution、openDAQ 標誌"));
}

QSize LogoStrip::sizeHint() const
{
    int width = 2 * kPad;
    for (const char* path : kLogos)
        width += load(path, logoHeight_).width() + kGap;
    return {width - kGap, logoHeight_ + 2 * kPad};
}

void LogoStrip::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    p.drawRoundedRect(rect(), 10, 10);
    int total = 0;
    QPixmap logos[3];
    for (int i = 0; i < 3; ++i)
    {
        logos[i] = load(kLogos[i], logoHeight_);
        total += logos[i].width();
    }
    // Spread the logos over the strip, with equal gaps
    const double gap = (width() - 2.0 * kPad - total) / 2.0;
    double x = kPad;
    for (const auto& logo : logos)
    {
        p.drawPixmap(QPointF(x, (height() - logo.height()) / 2.0), logo);
        x += logo.width() + std::max(gap, 0.0);
    }
}

}  // namespace daq_studio
