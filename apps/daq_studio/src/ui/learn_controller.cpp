#include "ui/learn_controller.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPainter>

#include "ui/theme.h"

namespace daq_studio
{

namespace
{

// Frame around the part of the window that a click would explain.
class HighlightOverlay : public QWidget
{
public:
    explicit HighlightOverlay(QWidget* window)
        : QWidget(window)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QColor fill = Theme::colors().accent;
        fill.setAlpha(36);
        p.setBrush(fill);
        p.setPen(QPen(Theme::colors().accent, 2));
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 6, 6);
    }
};

}  // namespace

LearnController::LearnController(QObject* parent)
    : QObject(parent)
{
    qApp->installEventFilter(this);
}

LearnController::~LearnController()
{
    if (explainMode_)
        QApplication::restoreOverrideCursor();
}

void LearnController::attach(QWidget* widget, Resolver resolver, MenuFiller filler)
{
    entries_.insert(widget, Entry{std::move(resolver), std::move(filler)});
    connect(widget, &QObject::destroyed, this, [this](QObject* object) { entries_.remove(object); });
}

void LearnController::attach(QWidget* widget, const QString& topic)
{
    attach(widget, [topic](const QPoint&) { return LearnRequest{topic, {}}; });
}

QWidget* LearnController::registeredWidget(QWidget* widget) const
{
    for (auto* w = widget; w; w = w->parentWidget())
    {
        if (entries_.contains(w))
            return w;
        if (w->isWindow())
            break;  // a dialog does not inherit the topic of the window behind it
    }
    return nullptr;
}

bool LearnController::isExcluded(QWidget* widget) const
{
    for (auto* w = widget; w; w = w->parentWidget())
    {
        if (excluded_.contains(QPointer<QWidget>(w)) || qobject_cast<QMenuBar*>(w) || qobject_cast<QMenu*>(w))
            return true;
        if (w->isWindow())
            break;
    }
    return false;
}

LearnRequest LearnController::requestAt(QWidget* widget, const QPoint& globalPos) const
{
    auto* registered = registeredWidget(widget);
    if (!registered)
        return {};
    return entries_[registered].resolver(registered->mapFromGlobal(globalPos));
}

bool LearnController::buildMenu(QMenu& menu, QWidget* widget, const QPoint& globalPos)
{
    auto* registered = registeredWidget(widget);
    if (!registered)
        return false;
    const Entry entry = entries_[registered];
    const auto pos = registered->mapFromGlobal(globalPos);

    const auto request = entry.resolver(pos);
    const auto topic = LearnLibrary::instance().topic(request.topic);
    if (entry.filler)
        entry.filler(menu, pos);
    if (topic.valid())
    {
        if (!menu.isEmpty())
            menu.addSeparator();
        menu.addAction(Theme::icon(QStringLiteral("code")), tr("說明：%1").arg(topic.title), this,
                       [this, request] { Q_EMIT explainRequested(request.topic, request.values); });
    }
    return !menu.isEmpty();
}

void LearnController::setExplainMode(bool on)
{
    if (on == explainMode_)
        return;
    explainMode_ = on;
    if (on)
        QApplication::setOverrideCursor(Qt::WhatsThisCursor);
    else
    {
        QApplication::restoreOverrideCursor();
        if (overlay_)
            overlay_->deleteLater();
        overlay_ = nullptr;
    }
    Q_EMIT explainModeChanged(on);
}

void LearnController::highlight(QWidget* widget)
{
    if (!widget)
    {
        if (overlay_)
            overlay_->hide();
        return;
    }
    auto* window = widget->window();
    if (!overlay_ || overlay_->parentWidget() != window)
    {
        if (overlay_)
            overlay_->deleteLater();
        overlay_ = new HighlightOverlay(window);
    }
    overlay_->setGeometry(QRect(widget->mapTo(window, QPoint(0, 0)), widget->size()));
    overlay_->show();
    overlay_->raise();
}

bool LearnController::eventFilter(QObject* watched, QEvent* event)
{
    const auto type = event->type();
    if (type != QEvent::ContextMenu && !explainMode_)
        return false;
    auto* widget = qobject_cast<QWidget*>(watched);
    if (!widget)
        return false;

    if (type == QEvent::ContextMenu)
    {
        // Text fields keep their own menu (copy, paste)
        if (isExcluded(widget) || (qobject_cast<QLineEdit*>(widget) && !entries_.contains(widget)))
            return false;
        const auto pos = static_cast<QContextMenuEvent*>(event)->globalPos();
        QMenu menu;
        if (!buildMenu(menu, widget, pos))
            return false;
        menu.exec(pos);
        return true;
    }

    switch (type)
    {
        case QEvent::KeyPress:
            if (static_cast<QKeyEvent*>(event)->key() != Qt::Key_Escape)
                return false;
            setExplainMode(false);
            return true;
        case QEvent::MouseMove:
        case QEvent::Enter:
        case QEvent::HoverMove:
        {
            auto* target = QApplication::widgetAt(QCursor::pos());
            highlight(target && !isExcluded(target) ? registeredWidget(target) : nullptr);
            return false;
        }
        case QEvent::MouseButtonPress:
        {
            if (isExcluded(widget) || widget->property("explainToggle").toBool())
                return false;
            const auto* mouse = static_cast<QMouseEvent*>(event);
            const auto request = requestAt(widget, mouse->globalPosition().toPoint());
            if (!request.topic.isEmpty())
                Q_EMIT explainRequested(request.topic, request.values);
            return true;  // the button or cell that was clicked must not react
        }
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
            return !isExcluded(widget) && !widget->property("explainToggle").toBool();
        default:
            return false;
    }
}

}  // namespace daq_studio
