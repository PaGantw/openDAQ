#include "ui/panels_extra.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "core/acquisition_engine.h"
#include "core/channel_registry.h"
#include "core/dsp.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif

namespace daq_studio
{

namespace
{

QString num(double v)
{
    const double a = std::fabs(v);
    if (a != 0 && (a >= 1e6 || a < 1e-3))
        return QString::number(v, 'g', 5);
    return QString::number(v, 'f', a >= 1000 ? 1 : (a >= 100 ? 2 : (a >= 10 ? 3 : 4)));
}

// Dialog that asks for a value range.
bool askRange(QWidget* parent, double& min, double& max)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QObject::tr("設定顯示範圍"));
    auto* form = new QFormLayout(&dialog);
    auto* lo = new QDoubleSpinBox(&dialog);
    auto* hi = new QDoubleSpinBox(&dialog);
    for (auto* s : {lo, hi})
    {
        s->setRange(-1e12, 1e12);
        s->setDecimals(6);
    }
    lo->setValue(min);
    hi->setValue(max);
    form->addRow(QObject::tr("最小值"), lo);
    form->addRow(QObject::tr("最大值"), hi);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || hi->value() <= lo->value())
        return false;
    min = lo->value();
    max = hi->value();
    return true;
}

}  // namespace

// ================================================================= gauge

class GaugePanel::Canvas : public QWidget
{
public:
    struct Item
    {
        QString name, unit;
        QColor color;
        double value = 0.0;
        bool valid = false;
    };
    std::vector<Item> items;
    double min = -10, max = 10;

    QSize minimumSizeHint() const override { return {200, 170}; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (items.empty())
        {
            p.setPen(palette().color(QPalette::PlaceholderText));
            p.drawText(rect(), Qt::AlignCenter, tr("請按 ⚙ 選擇通道"));
            return;
        }
        const int n = static_cast<int>(items.size());
        const int cols = std::min(n, std::max(1, width() / 190));
        const int rows = (n + cols - 1) / cols;
        const double cw = static_cast<double>(width()) / cols;
        const double ch = static_cast<double>(height()) / rows;
        for (int i = 0; i < n; ++i)
            drawGauge(p, QRectF((i % cols) * cw, (i / cols) * ch, cw, ch).adjusted(6, 6, -6, -6), items[static_cast<size_t>(i)]);
    }

public:
    // Every row keeps enough height to be readable; the page scrolls when there is not enough room
    void updateHeight()
    {
        const int n = std::max(1, static_cast<int>(items.size()));
        const int cols = std::min(n, std::max(1, width() / 190));
        setMinimumHeight(std::max(170, (n + cols - 1) / cols * 150));
    }

private:
    void drawGauge(QPainter& p, const QRectF& r, const Item& it)
    {
        const double rad = std::max(20.0, std::min(r.width() * 0.45, (r.height() - 40) * 0.58));
        const QPointF c(r.center().x(), r.top() + 10 + rad);
        const QRectF arc(c.x() - rad, c.y() - rad, 2 * rad, 2 * rad);
        const double startDeg = 210.0, spanDeg = -240.0;  // clockwise from lower left to lower right
        QPen track(palette().color(QPalette::Mid), rad * 0.16, Qt::SolidLine, Qt::FlatCap);
        p.setPen(track);
        p.drawArc(arc, static_cast<int>(startDeg * 16), static_cast<int>(spanDeg * 16));
        const double frac = std::clamp((it.value - min) / (max - min), 0.0, 1.0);
        if (it.valid)
        {
            QPen value(it.color, rad * 0.16, Qt::SolidLine, Qt::FlatCap);
            p.setPen(value);
            p.drawArc(arc, static_cast<int>(startDeg * 16), static_cast<int>(spanDeg * frac * 16));
            // needle
            const double ang = (startDeg + spanDeg * frac) * M_PI / 180.0;
            p.setPen(QPen(palette().color(QPalette::WindowText), 2));
            p.drawLine(c, QPointF(c.x() + std::cos(ang) * rad * 0.78, c.y() - std::sin(ang) * rad * 0.78));
            p.setBrush(palette().color(QPalette::WindowText));
            p.drawEllipse(c, 4, 4);
        }
        p.setPen(palette().color(QPalette::WindowText));
        QFont f = font();
        f.setPointSizeF(std::max(8.0, rad * 0.16));
        p.setFont(f);
        p.drawText(QRectF(c.x() - rad, c.y() + rad * 0.15, 2 * rad, rad * 0.4), Qt::AlignCenter,
                   it.valid ? num(it.value) + QLatin1Char(' ') + it.unit : QStringLiteral("—"));
        QFont s = font();
        s.setPointSizeF(std::max(7.0, rad * 0.11));
        p.setFont(s);
        p.setPen(palette().color(QPalette::PlaceholderText));
        const double labelHeight = QFontMetricsF(s).height();
        p.drawText(QRectF(c.x() - rad * 1.15, c.y() + rad * 0.6, rad * 1.1, labelHeight), Qt::AlignLeft, num(min));
        p.drawText(QRectF(c.x() + rad * 0.05, c.y() + rad * 0.6, rad * 1.1, labelHeight), Qt::AlignRight, num(max));
        p.setPen(it.color);
        s.setBold(true);
        p.setFont(s);
        p.drawText(QRectF(r.left(), r.bottom() - 22, r.width(), 20), Qt::AlignCenter, it.name);
    }
};

GaugePanel::GaugePanel(const AppContext& context, QWidget* parent)
    : DashboardPanel(context, parent)
{
    setTitle(typeName());
    canvas_ = new Canvas;
    setBody(canvas_);
}

void GaugePanel::refresh()
{
    canvas_->min = min_;
    canvas_->max = max_;
    canvas_->items.clear();
    for (const auto& c : channels())
    {
        Canvas::Item it;
        it.name = c->name;
        it.unit = c->unit;
        it.color = c->color;
        double t;
        it.valid = c->buffer->latest(t, it.value);
        canvas_->items.push_back(it);
    }
    canvas_->updateHeight();
    canvas_->update();
}

void GaugePanel::configure()
{
    DashboardPanel::configure();
    askRange(this, min_, max_);
}

QJsonObject GaugePanel::save() const
{
    auto o = DashboardPanel::save();
    o[QStringLiteral("min")] = min_;
    o[QStringLiteral("max")] = max_;
    return o;
}

void GaugePanel::load(const QJsonObject& json)
{
    DashboardPanel::load(json);
    min_ = json[QStringLiteral("min")].toDouble(min_);
    max_ = json[QStringLiteral("max")].toDouble(max_);
}

// ================================================================= bar

class BarPanel::Canvas : public QWidget
{
public:
    struct Item
    {
        QString name, unit;
        QColor color;
        double value = 0.0;
        bool valid = false;
        bool alarm = false;
        double low = 0, high = 0;
    };
    std::vector<Item> items;
    double min = -10, max = 10;
    QSize minimumSizeHint() const override { return {200, 180}; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (items.empty())
        {
            p.setPen(palette().color(QPalette::PlaceholderText));
            p.drawText(rect(), Qt::AlignCenter, tr("請按 ⚙ 選擇通道"));
            return;
        }
        const QRectF plot(46, 10, width() - 56, height() - 52);
        const auto yOf = [&](double v) { return plot.bottom() - (std::clamp(v, min, max) - min) / (max - min) * plot.height(); };
        p.setPen(QPen(palette().color(QPalette::Mid), 1));
        QFont s = font();
        s.setPointSizeF(8);
        p.setFont(s);
        for (int i = 0; i <= 4; ++i)
        {
            const double v = min + (max - min) * i / 4.0;
            const double y = yOf(v);
            p.setPen(QPen(palette().color(QPalette::Midlight), 1));
            p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
            p.setPen(palette().color(QPalette::WindowText));
            p.drawText(QRectF(0, y - 8, 42, 16), Qt::AlignRight | Qt::AlignVCenter, num(v));
        }
        const int n = static_cast<int>(items.size());
        const double slot = plot.width() / n;
        const double barW = std::min(70.0, slot * 0.6);
        for (int i = 0; i < n; ++i)
        {
            const auto& it = items[static_cast<size_t>(i)];
            const double cx = plot.left() + slot * (i + 0.5);
            if (it.valid)
            {
                const double y0 = yOf(std::clamp(0.0, min, max));
                const double y1 = yOf(it.value);
                p.setPen(Qt::NoPen);
                p.setBrush(it.alarm ? QColor(220, 50, 47) : it.color);
                p.drawRoundedRect(QRectF(cx - barW / 2, std::min(y0, y1), barW, std::max(2.0, std::fabs(y1 - y0))), 3, 3);
            }
            if (it.alarm || (it.low != it.high))
            {
                p.setPen(QPen(QColor(220, 50, 47), 1, Qt::DashLine));
                if (it.low != it.high)
                {
                    p.drawLine(QPointF(cx - barW / 2 - 4, yOf(it.low)), QPointF(cx + barW / 2 + 4, yOf(it.low)));
                    p.drawLine(QPointF(cx - barW / 2 - 4, yOf(it.high)), QPointF(cx + barW / 2 + 4, yOf(it.high)));
                }
            }
            p.setPen(palette().color(QPalette::WindowText));
            p.drawText(QRectF(cx - slot / 2, plot.bottom() + 4, slot, 16), Qt::AlignCenter, it.valid ? num(it.value) + QLatin1Char(' ') + it.unit : QStringLiteral("—"));
            p.setPen(it.color);
            p.drawText(QRectF(cx - slot / 2, plot.bottom() + 20, slot, 16), Qt::AlignCenter, it.name);
        }
    }
};

BarPanel::BarPanel(const AppContext& context, QWidget* parent)
    : DashboardPanel(context, parent)
{
    setTitle(typeName());
    canvas_ = new Canvas;
    setBody(canvas_);
}

void BarPanel::refresh()
{
    canvas_->min = min_;
    canvas_->max = max_;
    canvas_->items.clear();
    for (const auto& c : channels())
    {
        Canvas::Item it;
        it.name = c->name;
        it.unit = c->unit;
        it.color = c->color;
        double t;
        it.valid = c->buffer->latest(t, it.value);
        if (c->alarmEnabled)
        {
            it.low = c->alarmLow;
            it.high = c->alarmHigh;
            it.alarm = it.valid && (it.value < it.low || it.value > it.high);
        }
        canvas_->items.push_back(it);
    }
    canvas_->update();
}

void BarPanel::configure()
{
    DashboardPanel::configure();
    askRange(this, min_, max_);
}

QJsonObject BarPanel::save() const
{
    auto o = DashboardPanel::save();
    o[QStringLiteral("min")] = min_;
    o[QStringLiteral("max")] = max_;
    return o;
}

void BarPanel::load(const QJsonObject& json)
{
    DashboardPanel::load(json);
    min_ = json[QStringLiteral("min")].toDouble(min_);
    max_ = json[QStringLiteral("max")].toDouble(max_);
}

// ================================================================= X-Y

class XyPanel::Canvas : public QWidget
{
public:
    struct Series
    {
        QString name;
        QColor color;
        std::vector<QPointF> points;
    };
    std::vector<Series> series;
    QString xName, xUnit, yUnit;
    QSize minimumSizeHint() const override { return {240, 200}; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF plot(56, 10, width() - 70, height() - 44);
        p.setPen(palette().color(QPalette::Mid));
        p.drawRect(plot);
        bool any = false;
        double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
        for (const auto& s : series)
            for (const auto& pt : s.points)
            {
                any = true;
                x0 = std::min(x0, pt.x());
                x1 = std::max(x1, pt.x());
                y0 = std::min(y0, pt.y());
                y1 = std::max(y1, pt.y());
            }
        if (!any)
        {
            p.setPen(palette().color(QPalette::PlaceholderText));
            p.drawText(plot, Qt::AlignCenter, tr("請按 ⚙ 選擇通道（第 1 個為 X 軸，其餘為 Y 軸）"));
            return;
        }
        if (x1 - x0 < 1e-12)
        {
            x0 -= 1;
            x1 += 1;
        }
        if (y1 - y0 < 1e-12)
        {
            y0 -= 1;
            y1 += 1;
        }
        const double padY = (y1 - y0) * 0.05;
        y0 -= padY;
        y1 += padY;
        const auto px = [&](double x) { return plot.left() + (x - x0) / (x1 - x0) * plot.width(); };
        const auto py = [&](double y) { return plot.bottom() - (y - y0) / (y1 - y0) * plot.height(); };
        QFont s = font();
        s.setPointSizeF(8);
        p.setFont(s);
        for (int i = 0; i <= 4; ++i)
        {
            const double gx = x0 + (x1 - x0) * i / 4.0;
            const double gy = y0 + (y1 - y0) * i / 4.0;
            p.setPen(QPen(palette().color(QPalette::Midlight), 1));
            p.drawLine(QPointF(px(gx), plot.top()), QPointF(px(gx), plot.bottom()));
            p.drawLine(QPointF(plot.left(), py(gy)), QPointF(plot.right(), py(gy)));
            p.setPen(palette().color(QPalette::WindowText));
            p.drawText(QRectF(px(gx) - 30, plot.bottom() + 2, 60, 14), Qt::AlignCenter, num(gx));
            p.drawText(QRectF(0, py(gy) - 8, 52, 16), Qt::AlignRight | Qt::AlignVCenter, num(gy));
        }
        p.drawText(QRectF(plot.left(), plot.bottom() + 16, plot.width(), 16), Qt::AlignCenter, xName + (xUnit.isEmpty() ? QString() : QStringLiteral(" [%1]").arg(xUnit)));
        p.setClipRect(plot);
        for (const auto& se : series)
        {
            p.setPen(QPen(se.color, 1.4));
            QPainterPath path;
            bool first = true;
            for (const auto& pt : se.points)
            {
                const QPointF q(px(pt.x()), py(pt.y()));
                if (first)
                    path.moveTo(q);
                else
                    path.lineTo(q);
                first = false;
            }
            p.drawPath(path);
            if (!se.points.empty())
            {
                p.setBrush(se.color);
                p.drawEllipse(QPointF(px(se.points.back().x()), py(se.points.back().y())), 3.5, 3.5);
            }
        }
    }
};

XyPanel::XyPanel(const AppContext& context, QWidget* parent)
    : DashboardPanel(context, parent)
{
    setTitle(typeName());
    auto* body = new QWidget;
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* bar = new QHBoxLayout;
    bar->addWidget(new QLabel(tr("顯示最近")));
    windowCombo_ = new QComboBox;
    for (double s : {1.0, 2.0, 5.0, 10.0, 30.0})
        windowCombo_->addItem(tr("%1 秒").arg(s), s);
    windowCombo_->setCurrentIndex(2);
    bar->addWidget(windowCombo_);
    bar->addStretch(1);
    layout->addLayout(bar);
    canvas_ = new Canvas;
    layout->addWidget(canvas_, 1);
    setBody(body);
}

void XyPanel::refresh()
{
    const auto list = channels();
    canvas_->series.clear();
    if (list.size() < 2)
    {
        canvas_->update();
        return;
    }
    const double span = windowCombo_->currentData().toDouble();
    const auto& x = list[0];
    canvas_->xName = x->name;
    canvas_->xUnit = x->unit;
    double tEnd, tmp;
    if (!x->buffer->latest(tEnd, tmp))
        return;
    for (size_t i = 1; i < list.size(); ++i)
    {
        Canvas::Series s;
        s.name = list[i]->name;
        s.color = list[i]->color;
        std::vector<double> tx, vx;
        x->buffer->copyRange(tEnd - span, tEnd, tx, vx, 2000);
        for (size_t k = 0; k < tx.size(); ++k)
        {
            double vy;
            if (list[i]->buffer->valueAt(tx[k], vy))
                s.points.emplace_back(vx[k], vy);
        }
        canvas_->series.push_back(std::move(s));
    }
    canvas_->update();
}

QJsonObject XyPanel::save() const
{
    auto o = DashboardPanel::save();
    o[QStringLiteral("window")] = windowCombo_->currentIndex();
    return o;
}

void XyPanel::load(const QJsonObject& json)
{
    DashboardPanel::load(json);
    windowCombo_->setCurrentIndex(json[QStringLiteral("window")].toInt(2));
}

// ================================================================= FFT

class FftPanel::Canvas : public QWidget
{
public:
    struct Series
    {
        QString name;
        QColor color;
        std::vector<double> amp;  // single-sided amplitudes
    };
    std::vector<Series> series;
    double binHz = 1.0;
    bool logScale = false;
    QString unit;
    QSize minimumSizeHint() const override { return {240, 200}; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF plot(60, 10, width() - 74, height() - 44);
        p.setPen(palette().color(QPalette::Mid));
        p.drawRect(plot);
        size_t bins = 0;
        double top = 0.0;
        for (const auto& s : series)
        {
            bins = std::max(bins, s.amp.size());
            for (size_t k = 1; k < s.amp.size(); ++k)
                top = std::max(top, s.amp[k]);
        }
        if (bins < 2)
        {
            p.setPen(palette().color(QPalette::PlaceholderText));
            p.drawText(plot, Qt::AlignCenter, tr("等待資料…（請按 ⚙ 選擇通道並開始擷取）"));
            return;
        }
        const double fMax = binHz * static_cast<double>(bins - 1);
        if (top <= 0)
            top = 1;
        double yTop, yBottom;
        if (logScale)
        {
            yTop = std::pow(10.0, std::ceil(std::log10(top)));
            yBottom = yTop / 1e6;
        }
        else
        {
            yTop = top * 1.1;
            yBottom = 0.0;
        }
        const auto px = [&](double f) { return plot.left() + f / fMax * plot.width(); };
        const auto py = [&](double a)
        {
            if (logScale)
                return plot.bottom() - (std::log10(std::max(a, yBottom)) - std::log10(yBottom)) / (std::log10(yTop) - std::log10(yBottom)) * plot.height();
            return plot.bottom() - a / yTop * plot.height();
        };
        QFont s = font();
        s.setPointSizeF(8);
        p.setFont(s);
        for (int i = 0; i <= 5; ++i)
        {
            const double f = fMax * i / 5.0;
            p.setPen(QPen(palette().color(QPalette::Midlight), 1));
            p.drawLine(QPointF(px(f), plot.top()), QPointF(px(f), plot.bottom()));
            p.setPen(palette().color(QPalette::WindowText));
            p.drawText(QRectF(px(f) - 30, plot.bottom() + 2, 60, 14), Qt::AlignCenter, num(f));
        }
        p.drawText(QRectF(plot.left(), plot.bottom() + 16, plot.width(), 16), Qt::AlignCenter, tr("頻率 [Hz]"));
        for (int i = 0; i <= 4; ++i)
        {
            const double a = logScale ? yBottom * std::pow(yTop / yBottom, i / 4.0) : yTop * i / 4.0;
            p.setPen(QPen(palette().color(QPalette::Midlight), 1));
            p.drawLine(QPointF(plot.left(), py(a)), QPointF(plot.right(), py(a)));
            p.setPen(palette().color(QPalette::WindowText));
            p.drawText(QRectF(0, py(a) - 8, 56, 16), Qt::AlignRight | Qt::AlignVCenter, num(a));
        }
        p.setClipRect(plot);
        for (const auto& se : series)
        {
            p.setPen(QPen(se.color, 1.3));
            QPainterPath path;
            for (size_t k = 0; k < se.amp.size(); ++k)
            {
                const QPointF q(px(static_cast<double>(k) * binHz), py(se.amp[k]));
                if (k == 0)
                    path.moveTo(q);
                else
                    path.lineTo(q);
            }
            p.drawPath(path);
        }
    }
};

FftPanel::FftPanel(const AppContext& context, QWidget* parent)
    : DashboardPanel(context, parent)
{
    setTitle(typeName());
    auto* body = new QWidget;
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* bar = new QHBoxLayout;
    sizeCombo_ = new QComboBox;
    for (int n : {1024, 2048, 4096, 8192, 16384, 32768})
        sizeCombo_->addItem(tr("%1 點").arg(n), n);
    sizeCombo_->setCurrentIndex(2);
    windowCombo_ = new QComboBox;
    windowCombo_->addItem(tr("Hann"), QStringLiteral("hann"));
    windowCombo_->addItem(tr("Hamming"), QStringLiteral("hamming"));
    windowCombo_->addItem(tr("Blackman"), QStringLiteral("blackman"));
    windowCombo_->addItem(tr("Flat top"), QStringLiteral("flattop"));
    windowCombo_->addItem(tr("矩形"), QStringLiteral("rect"));
    scaleCombo_ = new QComboBox;
    scaleCombo_->addItem(tr("線性"), false);
    scaleCombo_->addItem(tr("對數"), true);
    peakLabel_ = new QLabel;
    bar->addWidget(new QLabel(tr("點數")));
    bar->addWidget(sizeCombo_);
    bar->addWidget(new QLabel(tr("窗函數")));
    bar->addWidget(windowCombo_);
    bar->addWidget(new QLabel(tr("刻度")));
    bar->addWidget(scaleCombo_);
    bar->addStretch(1);
    bar->addWidget(peakLabel_);
    layout->addLayout(bar);
    canvas_ = new Canvas;
    layout->addWidget(canvas_, 1);
    setBody(body);
}

void FftPanel::refresh()
{
    // The spectrum is expensive and changes slowly: update about 5 times per second.
    if (++tick_ % 4 != 0)
        return;
    canvas_->series.clear();
    canvas_->logScale = scaleCombo_->currentData().toBool();
    QStringList peaks;
    const size_t want = static_cast<size_t>(sizeCombo_->currentData().toInt());
    const FftWindow window = fftWindowFromString(windowCombo_->currentData().toString());
    for (const auto& c : channels())
    {
        const double rate = c->sampleRate;
        double tEnd, tmp;
        if (rate <= 0 || !c->buffer->latest(tEnd, tmp))
            continue;
        std::vector<double> t, v;
        c->buffer->copyRange(tEnd - static_cast<double>(want) / rate, tEnd, t, v);
        const size_t n = largestPowerOfTwoAtMost(std::min(v.size(), want));
        if (n < 16)
            continue;
        const auto amp = amplitudeSpectrum(v.data() + (v.size() - n), n, window);
        Canvas::Series s;
        s.name = c->name;
        s.color = c->color;
        s.amp = amp;
        canvas_->binHz = rate / static_cast<double>(n);
        canvas_->unit = c->unit;
        size_t peak = 1;
        for (size_t k = 2; k < amp.size(); ++k)
            if (amp[k] > amp[peak])
                peak = k;
        peaks << tr("%1：%2 Hz，%3 %4").arg(c->name).arg(static_cast<double>(peak) * canvas_->binHz, 0, 'f', 2).arg(num(amp[peak]), c->unit);
        canvas_->series.push_back(std::move(s));
    }
    peakLabel_->setText(peaks.isEmpty() ? QString() : tr("峰值 ") + peaks.join(QStringLiteral("；")));
    canvas_->update();
}

QJsonObject FftPanel::save() const
{
    auto o = DashboardPanel::save();
    o[QStringLiteral("size")] = sizeCombo_->currentIndex();
    o[QStringLiteral("window")] = windowCombo_->currentIndex();
    o[QStringLiteral("scale")] = scaleCombo_->currentIndex();
    return o;
}

void FftPanel::load(const QJsonObject& json)
{
    DashboardPanel::load(json);
    sizeCombo_->setCurrentIndex(json[QStringLiteral("size")].toInt(2));
    windowCombo_->setCurrentIndex(json[QStringLiteral("window")].toInt(0));
    scaleCombo_->setCurrentIndex(json[QStringLiteral("scale")].toInt(0));
}

}  // namespace daq_studio
