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


#include "core/report_writer.h"

#include <QDateTime>
#include <QFile>
#include <QFont>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <vector>
#include <QPdfWriter>

namespace daq_studio
{

namespace
{
// Simple top-to-bottom layout helper that starts new pages when the page is full.
class Flow
{
public:
    Flow(QPdfWriter& pdf, QPainter& p) : pdf_(pdf), p_(p)
    {
        w_ = pdf.width();
        h_ = pdf.height();
        margin_ = pdf.logicalDpiX() * 0.7;  // ~18 mm
        y_ = margin_;
    }
    double width() const { return w_ - 2 * margin_; }
    double left() const { return margin_; }
    void ensure(double height)
    {
        if (y_ + height > h_ - margin_)
        {
            pdf_.newPage();
            y_ = margin_;
        }
    }
    void space(double s) { y_ += s; }
    double y() const { return y_; }

    void heading(const QString& text, int pt, const QColor& color)
    {
        QFont f = p_.font();
        f.setPointSize(pt);
        f.setBold(true);
        p_.setFont(f);
        p_.setPen(color);
        const QRectF r = p_.boundingRect(QRectF(left(), 0, width(), 10000), Qt::TextWordWrap, text);
        ensure(r.height() + 20);
        p_.drawText(QRectF(left(), y_, width(), r.height()), Qt::TextWordWrap, text);
        y_ += r.height() + 14;
    }
    void text(const QString& text, int pt = 10, const QColor& color = Qt::black)
    {
        QFont f = p_.font();
        f.setPointSize(pt);
        f.setBold(false);
        p_.setFont(f);
        p_.setPen(color);
        const QRectF r = p_.boundingRect(QRectF(left(), 0, width(), 100000), Qt::TextWordWrap, text);
        ensure(r.height());
        p_.drawText(QRectF(left(), y_, width(), r.height()), Qt::TextWordWrap, text);
        y_ += r.height() + 6;
    }
    void table(const QStringList& header, const std::vector<QStringList>& rows)
    {
        if (header.isEmpty())
            return;
        QFont f = p_.font();
        f.setPointSize(8);
        f.setBold(false);
        p_.setFont(f);
        const double colW = width() / header.size();
        const double rowH = p_.fontMetrics().height() * 1.5;
        auto drawRow = [&](const QStringList& cells, bool head)
        {
            ensure(rowH);
            if (head)
                p_.fillRect(QRectF(left(), y_, width(), rowH), QColor(0x2b, 0x57, 0x9a));
            else
                p_.setPen(QColor(0xdd, 0xdd, 0xdd)), p_.drawLine(QPointF(left(), y_ + rowH), QPointF(left() + width(), y_ + rowH));
            p_.setPen(head ? Qt::white : Qt::black);
            for (int c = 0; c < cells.size() && c < header.size(); ++c)
                p_.drawText(QRectF(left() + c * colW + 4, y_, colW - 8, rowH), Qt::AlignVCenter | Qt::AlignLeft, cells[c]);
            y_ += rowH;
        };
        drawRow(header, true);
        for (const auto& r : rows)
            drawRow(r, false);
        y_ += 10;
    }
    // The logos in one row, as high as given (in pixels), centered
    void logos(const QStringList& paths, double height)
    {
        std::vector<QImage> images;
        double total = 0.0;
        for (const auto& path : paths)
        {
            QImage img(path);
            if (img.isNull())
                continue;
            total += height * img.width() / img.height();
            images.push_back(img);
        }
        if (images.empty())
            return;
        const double gap = 36.0;
        total += gap * (images.size() - 1);
        ensure(height);
        double x = left() + (width() - total) / 2;
        for (const auto& img : images)
        {
            const double w = height * img.width() / img.height();
            p_.drawImage(QRectF(x, y_, w, height), img);
            x += w + gap;
        }
        y_ += height + 18;
    }
    void image(const QImage& img)
    {
        // as wide as the page, but never higher than one page
        const double maxHeight = h_ - 2 * margin_;
        double w = width();
        double h = w * img.height() / std::max(1, img.width());
        if (h > maxHeight)
        {
            w *= maxHeight / h;
            h = maxHeight;
        }
        ensure(h);
        p_.drawImage(QRectF(left() + (width() - w) / 2, y_, w, h), img);
        y_ += h + 10;
    }

private:
    QPdfWriter& pdf_;
    QPainter& p_;
    double w_ = 0, h_ = 0, margin_ = 0, y_ = 0;
};
}  // namespace

QString writeReportPdf(const QString& path, const ReportData& d)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return QObject::tr("無法寫入檔案：%1").arg(path);

    QPdfWriter pdf(&file);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setResolution(150);
    pdf.setTitle(d.title);
    pdf.setCreator(QStringLiteral("openDAQ Studio"));
    QPainter p(&pdf);
    if (!p.isActive())
        return QObject::tr("無法建立 PDF");

    Flow flow(pdf, p);
    const QColor accent(0x2b, 0x57, 0x9a);
    flow.logos({QStringLiteral(":/logos/hbk.png"), QStringLiteral(":/logos/tolsolution.png"), QStringLiteral(":/logos/opendaq.png")}, 70);
    flow.heading(d.title.isEmpty() ? QObject::tr("量測報表") : d.title, 22, accent);
    flow.text(QObject::tr("日期：%1").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));
    if (!d.operatorName.isEmpty())
        flow.text(QObject::tr("操作人員：%1").arg(d.operatorName));
    if (!d.sourceFile.isEmpty())
        flow.text(QObject::tr("資料檔：%1").arg(d.sourceFile));
    flow.space(10);

    if (!d.notes.isEmpty())
    {
        flow.heading(QObject::tr("備註"), 13, accent);
        flow.text(d.notes);
    }
    if (!d.plot.isNull())
    {
        flow.heading(QObject::tr("波形"), 13, accent);
        flow.image(d.plot);
    }
    if (!d.statRows.empty())
    {
        flow.heading(QObject::tr("統計"), 13, accent);
        flow.table(d.statHeader, d.statRows);
    }
    if (d.hasSequence)
    {
        flow.heading(QObject::tr("測試程序：%1").arg(d.sequencePassed ? QObject::tr("通過") : QObject::tr("失敗")), 13,
                     d.sequencePassed ? QColor(0x2c, 0x8a, 0x3c) : QColor(0xd6, 0x27, 0x28));
        for (const auto& line : d.sequenceLines)
            flow.text(line, 9, line.startsWith(QStringLiteral("FAIL")) ? QColor(0xd6, 0x27, 0x28) : Qt::black);
    }
    flow.heading(QObject::tr("警報紀錄"), 13, accent);
    if (d.alarmLines.isEmpty())
        flow.text(QObject::tr("沒有警報事件"));
    for (const auto& line : d.alarmLines)
        flow.text(line, 9);

    p.end();
    file.close();
    return QString();
}

}  // namespace daq_studio
