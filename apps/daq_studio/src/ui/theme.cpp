#include "ui/theme.h"

#include <QApplication>
#include <QDir>
#include <QFontDatabase>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QStyleFactory>
#include <QTemporaryDir>

#include <cmath>

namespace daq_studio
{

namespace
{

Theme::Colors makeColors(bool dark)
{
    Theme::Colors c;
    c.dark = dark;
    if (dark)
    {
        c.window = QColor("#0f141a");
        c.surface = QColor("#171e26");
        c.raised = QColor("#212b36");
        c.border = QColor("#2d3946");
        c.grid = QColor("#26313d");
        c.text = QColor("#e4eaf0");
        c.textMuted = QColor("#93a1b0");
        c.accent = QColor("#4c9aff");
        c.onAccent = QColor("#08131f");
        c.selected = QColor("#21405f");
        c.good = QColor("#3fb96b");
        c.warning = QColor("#e0a030");
        c.danger = QColor("#f2645a");
    }
    else
    {
        c.window = QColor("#eef2f6");
        c.surface = QColor("#ffffff");
        c.raised = QColor("#f3f6f9");
        c.border = QColor("#d5dde5");
        c.grid = QColor("#e6ebf0");
        c.text = QColor("#17212b");
        c.textMuted = QColor("#5c6b7a");
        c.accent = QColor("#0b5fa5");
        c.onAccent = QColor("#ffffff");
        c.selected = QColor("#d6e7f6");
        c.good = QColor("#1f8a4c");
        c.warning = QColor("#a86500");
        c.danger = QColor("#c93a30");
    }
    return c;
}

// %1 window %2 surface %3 raised %4 border %5 text %6 muted %7 accent %8 onAccent %9 selected, {icons} folder with images
const char* const kStyleSheet = R"(
QMainWindow, QDialog { background: %1; }
QWidget { color: %5; }
QToolTip { background: %2; color: %5; border: 1px solid %4; padding: 4px 6px; }

QMenuBar { background: %2; border-bottom: 1px solid %4; padding: 2px 6px; }
QMenuBar::item { padding: 5px 10px; border-radius: 4px; background: transparent; }
QMenuBar::item:selected { background: %3; }
QMenu { background: %2; border: 1px solid %4; padding: 5px; }
QMenu::item { padding: 6px 26px 6px 10px; border-radius: 4px; }
QMenu::item:selected { background: %7; color: %8; }
QMenu::item:disabled { color: %6; }
QMenu::separator { height: 1px; background: %4; margin: 5px 6px; }
QMenu::icon { padding-left: 8px; }

QToolBar { background: %2; border: none; border-bottom: 1px solid %4; padding: 5px 8px; spacing: 4px; }
QToolBar::separator { width: 1px; background: %4; margin: 5px 6px; }
QToolBar QToolButton { padding: 5px 10px; border-radius: 6px; border: 1px solid transparent; }
QToolBar QToolButton:hover { background: %3; border-color: %4; }
QToolBar QToolButton:pressed, QToolBar QToolButton:checked { background: %3; border-color: %7; }
QToolBar QToolButton:disabled { color: %6; }

QStatusBar { background: %2; border-top: 1px solid %4; }
QStatusBar::item { border: none; }

QDockWidget { font-weight: 600; titlebar-close-icon: url({icons}/close.png); titlebar-normal-icon: url({icons}/float.png); }
QDockWidget::title { background: %2; border: 1px solid %4; border-bottom: none; padding: 7px 10px; text-align: left; }
QDockWidget > QWidget { border: 1px solid %4; background: %2; font-weight: normal; }
QMainWindow::separator { background: %1; width: 6px; height: 6px; }
QMainWindow::separator:hover { background: %7; }
QSplitter::handle { background: %1; }

QTabWidget::pane { border: none; }
QTabBar::tab { padding: 7px 14px; border: none; border-bottom: 2px solid transparent; color: %6; background: transparent; }
QTabBar::tab:selected { color: %7; border-bottom-color: %7; font-weight: 600; }
QTabBar::tab:hover:!selected { color: %5; }

QPushButton { background: %2; border: 1px solid %4; border-radius: 6px; padding: 5px 12px; }
QPushButton:hover { background: %3; border-color: %7; }
QPushButton:pressed { background: %4; }
QPushButton:checked { background: %7; color: %8; border-color: %7; }
QPushButton:disabled { color: %6; background: %3; }
QPushButton:focus, QToolButton:focus { border-color: %7; }
QPushButton[primary="true"] { background: %7; color: %8; border-color: %7; font-weight: 600; }
QPushButton[primary="true"]:hover { background: %5; border-color: %5; color: %2; }
QPushButton[primary="true"]:disabled { background: %3; color: %6; border-color: %4; }
QPushButton[compact="true"] { padding: 2px 8px; margin: 2px 4px; border-radius: 4px; }
QPushButton[link="true"] { background: transparent; border: none; color: %7; padding: 3px 6px; text-align: left; }
QPushButton[link="true"]:hover { text-decoration: underline; }

QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox {
    background: %2; border: 1px solid %4; border-radius: 6px; padding: 4px 8px; selection-background-color: %7; selection-color: %8; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border-color: %7; }
QLineEdit:disabled, QComboBox:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled { background: %3; color: %6; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox::down-arrow { image: url({icons}/down.png); width: 12px; height: 12px; }
QSpinBox::up-button, QDoubleSpinBox::up-button { subcontrol-origin: border; subcontrol-position: top right; border: none; width: 22px; }
QSpinBox::down-button, QDoubleSpinBox::down-button { subcontrol-origin: border; subcontrol-position: bottom right; border: none; width: 22px; }
QSpinBox::up-arrow, QDoubleSpinBox::up-arrow { image: url({icons}/up.png); width: 10px; height: 10px; }
QSpinBox::down-arrow, QDoubleSpinBox::down-arrow { image: url({icons}/down.png); width: 10px; height: 10px; }
QCheckBox::indicator, QAbstractItemView::indicator { width: 15px; height: 15px; border: 1px solid %6; border-radius: 4px; background: %2; }
QCheckBox::indicator:hover, QAbstractItemView::indicator:hover { border-color: %7; }
QCheckBox::indicator:checked, QAbstractItemView::indicator:checked { background: %7; border-color: %7; image: url({icons}/check.png); }
QComboBox QAbstractItemView { background: %2; border: 1px solid %4; selection-background-color: %7; selection-color: %8; outline: none; }
QTableView QLineEdit, QTreeView QLineEdit { border-radius: 0; padding: 0 3px; }
QTableView QComboBox { border-radius: 0; border: none; padding: 0 6px; }

QTableView, QTreeView, QListView { background: %2; border: none; gridline-color: %4; alternate-background-color: %3;
    selection-background-color: %9; selection-color: %5; outline: none; }
QAbstractScrollArea::corner { background: transparent; border: none; }
QTreeView::item, QListView::item { padding: 4px 2px; }
QHeaderView { background: %3; border: none; }
QHeaderView::section { background: %3; color: %6; border: none; border-bottom: 1px solid %4; border-right: 1px solid %4; padding: 5px 8px; }
QTableCornerButton::section { background: %3; border: none; }

QPlainTextEdit, QTextBrowser { background: %2; border: none; selection-background-color: %7; selection-color: %8; }
QPlainTextEdit[code="true"] { background: %3; border: 1px solid %4; border-radius: 6px; padding: 4px; }

QScrollArea { background: transparent; border: none; }
QScrollBar:vertical { background: transparent; width: 11px; margin: 0; }
QScrollBar:horizontal { background: transparent; height: 11px; margin: 0; }
QScrollBar::handle { background: %4; border-radius: 4px; margin: 2px; min-height: 28px; min-width: 28px; }
QScrollBar::handle:hover { background: %6; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

QFrame[card="true"] { background: %2; border: 1px solid %4; border-radius: 8px; }
QFrame[tile="true"] { background: %3; border: 1px solid %4; border-radius: 8px; }
QLabel[muted="true"] { color: %6; }
QLabel[heading="true"] { font-size: 15pt; font-weight: 600; }
QLabel[cardTitle="true"] { font-weight: 600; }
QFrame[card="true"] QToolButton { border: none; border-radius: 4px; padding: 4px; }
QFrame[card="true"] QToolButton:hover { background: %3; }
)";

using Draw = void (*)(QPainter&);

// Icons are drawn on a 24 x 24 grid.
Draw iconPainter(const QString& name)
{
    static const QHash<QString, Draw> icons = {
        {QStringLiteral("add"), [](QPainter& p) {
             p.drawRoundedRect(QRectF(3.5, 3.5, 17, 17), 4, 4);
             p.drawLine(QPointF(12, 8), QPointF(12, 16));
             p.drawLine(QPointF(8, 12), QPointF(16, 12)); }},
        {QStringLiteral("simulate"), [](QPainter& p) {
             p.drawRoundedRect(QRectF(3, 5, 18, 14), 3, 3);
             QPainterPath path(QPointF(6, 12));
             path.cubicTo(8, 5, 10, 5, 12, 12);
             path.cubicTo(14, 19, 16, 19, 18, 12);
             p.drawPath(path); }},
        {QStringLiteral("remove"), [](QPainter& p) {
             p.drawLine(QPointF(5, 7), QPointF(19, 7));
             p.drawPolyline(QPolygonF({{9, 7}, {9, 4}, {15, 4}, {15, 7}}));
             p.drawPolyline(QPolygonF({{7, 7}, {8, 20}, {16, 20}, {17, 7}}));
             p.drawLine(QPointF(12, 11), QPointF(12, 16)); }},
        {QStringLiteral("refresh"), [](QPainter& p) {
             p.drawArc(QRectF(4.5, 4.5, 15, 15), 40 * 16, 290 * 16);
             p.drawPolyline(QPolygonF({{19.5, 3.5}, {18.5, 8}, {14, 7.5}})); }},
        {QStringLiteral("play"), [](QPainter& p) {
             p.setBrush(p.pen().color());
             p.drawPolygon(QPolygonF({{7.5, 5}, {18.5, 12}, {7.5, 19}})); }},
        {QStringLiteral("stop"), [](QPainter& p) {
             p.setBrush(p.pen().color());
             p.drawRoundedRect(QRectF(6.5, 6.5, 11, 11), 1.5, 1.5); }},
        {QStringLiteral("pause"), [](QPainter& p) {
             p.setBrush(p.pen().color());
             p.drawRect(QRectF(7, 6, 2.5, 12));
             p.drawRect(QRectF(14.5, 6, 2.5, 12)); }},
        {QStringLiteral("explain"), [](QPainter& p) {
             p.drawEllipse(QPointF(12, 12), 9, 9);
             p.drawArc(QRectF(9, 6.5, 6, 6), -60 * 16, 240 * 16);
             p.drawLine(QPointF(12, 12.8), QPointF(12, 14));
             p.drawPoint(QPointF(12, 17)); }},
        {QStringLiteral("code"), [](QPainter& p) {
             p.drawPolyline(QPolygonF({{8, 7}, {3, 12}, {8, 17}}));
             p.drawPolyline(QPolygonF({{16, 7}, {21, 12}, {16, 17}}));
             p.drawLine(QPointF(13.5, 5), QPointF(10.5, 19)); }},
        {QStringLiteral("theme"), [](QPainter& p) {
             p.drawEllipse(QPointF(12, 12), 8.5, 8.5);
             QPainterPath half;
             half.moveTo(12, 3.5);
             half.arcTo(QRectF(3.5, 3.5, 17, 17), 90, -180);
             half.closeSubpath();
             p.fillPath(half, p.pen().color()); }},
        {QStringLiteral("settings"), [](QPainter& p) {
             for (int i = 0; i < 3; ++i)
             {
                 const double y = 6 + i * 6;
                 const double x = i == 1 ? 15 : 9;
                 p.drawLine(QPointF(4, y), QPointF(x - 2.2, y));
                 p.drawLine(QPointF(x + 2.2, y), QPointF(20, y));
                 p.drawEllipse(QPointF(x, y), 2.2, 2.2);
             } }},
        {QStringLiteral("close"), [](QPainter& p) {
             p.drawLine(QPointF(7, 7), QPointF(17, 17));
             p.drawLine(QPointF(17, 7), QPointF(7, 17)); }},
        {QStringLiteral("down"), [](QPainter& p) { p.drawPolyline(QPolygonF({{6, 9}, {12, 15}, {18, 9}})); }},
        {QStringLiteral("up"), [](QPainter& p) { p.drawPolyline(QPolygonF({{6, 15}, {12, 9}, {18, 15}})); }},
        {QStringLiteral("check"), [](QPainter& p) {
             p.setPen(QPen(p.pen().color(), 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
             p.drawPolyline(QPolygonF({{5.5, 12.5}, {10, 17}, {18.5, 7.5}})); }},
        {QStringLiteral("float"), [](QPainter& p) {
             p.drawRect(QRectF(8.5, 4.5, 11, 11));
             p.drawPolyline(QPolygonF({{5, 9}, {5, 19}, {15, 19}})); }},
        {QStringLiteral("copy"), [](QPainter& p) {
             p.drawRoundedRect(QRectF(8.5, 8.5, 11, 11), 2, 2);
             p.drawPolyline(QPolygonF({{15.5, 5}, {5, 5}, {5, 15.5}})); }},
        {QStringLiteral("save"), [](QPainter& p) {
             p.drawLine(QPointF(12, 4), QPointF(12, 15));
             p.drawPolyline(QPolygonF({{7.5, 10.5}, {12, 15}, {16.5, 10.5}}));
             p.drawPolyline(QPolygonF({{4, 16}, {4, 20}, {20, 20}, {20, 16}})); }},
        {QStringLiteral("device"), [](QPainter& p) {
             p.drawRoundedRect(QRectF(3, 6, 18, 12), 2, 2);
             p.drawEllipse(QPointF(8, 12), 2, 2);
             p.drawLine(QPointF(13, 10), QPointF(18, 10));
             p.drawLine(QPointF(13, 14), QPointF(18, 14)); }},
        {QStringLiteral("channel"), [](QPainter& p) {
             p.drawEllipse(QPointF(5, 12), 2, 2);
             p.drawLine(QPointF(7, 12), QPointF(21, 12));
             p.drawPolyline(QPolygonF({{17, 8}, {21, 12}, {17, 16}})); }},
        {QStringLiteral("signal"), [](QPainter& p) {
             p.drawPolyline(QPolygonF({{3, 12}, {7, 12}, {10, 5}, {14, 19}, {17, 12}, {21, 12}})); }},
        {QStringLiteral("function"), [](QPainter& p) {
             p.drawRoundedRect(QRectF(6, 6, 12, 12), 2, 2);
             p.drawLine(QPointF(2, 12), QPointF(6, 12));
             p.drawLine(QPointF(18, 12), QPointF(22, 12)); }},
    };
    return icons.value(name, nullptr);
}

}  // namespace

Theme& Theme::instance()
{
    static Theme theme;
    return theme;
}

void Theme::apply(bool dark)
{
    colors_ = makeColors(dark);
    const auto& c = colors_;

    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette p;
    p.setColor(QPalette::Window, c.window);
    p.setColor(QPalette::WindowText, c.text);
    p.setColor(QPalette::Base, c.surface);
    p.setColor(QPalette::AlternateBase, c.raised);
    p.setColor(QPalette::Text, c.text);
    p.setColor(QPalette::Button, c.surface);
    p.setColor(QPalette::ButtonText, c.text);
    p.setColor(QPalette::ToolTipBase, c.surface);
    p.setColor(QPalette::ToolTipText, c.text);
    p.setColor(QPalette::PlaceholderText, c.textMuted);
    p.setColor(QPalette::Highlight, c.accent);
    p.setColor(QPalette::HighlightedText, c.onAccent);
    p.setColor(QPalette::Link, c.accent);
    p.setColor(QPalette::LinkVisited, c.accent);
    p.setColor(QPalette::Mid, c.border);
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, c.textMuted);
    QApplication::setPalette(p);

#ifdef Q_OS_WIN
    QFont font(QStringLiteral("Segoe UI"), 10);
    font.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Microsoft JhengHei UI")});
    QApplication::setFont(font);
#endif

    // Style sheets can show images from files only. The folder exists as long as the program runs.
    static const QTemporaryDir folder;
    const QString icons = folder.filePath(dark ? QStringLiteral("dark") : QStringLiteral("light"));
    QDir().mkpath(icons);
    for (const auto& image : {std::pair(QStringLiteral("close"), c.textMuted), std::pair(QStringLiteral("float"), c.textMuted),
                              std::pair(QStringLiteral("down"), c.textMuted), std::pair(QStringLiteral("up"), c.textMuted), std::pair(QStringLiteral("check"), c.onAccent)})
        icon(image.first, image.second).pixmap(72, 72).save(QStringLiteral("%1/%2.png").arg(icons, image.first));

    qApp->setStyleSheet(QString::fromLatin1(kStyleSheet).replace(QLatin1String("{icons}"), icons)
                            .arg(c.window.name(), c.surface.name(), c.raised.name(), c.border.name(), c.text.name(), c.textMuted.name(),
                                 c.accent.name(), c.onAccent.name(), c.selected.name()));
    Q_EMIT changed();
}

QFont Theme::monospace(int pointSize)
{
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
#ifdef Q_OS_WIN
    font.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas"), QStringLiteral("Microsoft JhengHei UI")});
#endif
    font.setPointSize(pointSize);
    return font;
}

QIcon Theme::icon(const QString& name, const QColor& color)
{
    const auto draw = iconPainter(name);
    if (!draw)
        return {};
    const auto render = [&](const QColor& pen)
    {
        constexpr int kSize = 72;  // 24 units at 3x, sharp on high-DPI screens
        QPixmap pixmap(kSize, kSize);
        pixmap.fill(Qt::transparent);
        QPainter p(&pixmap);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(kSize / 24.0, kSize / 24.0);
        p.setPen(QPen(pen, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        draw(p);
        return pixmap;
    };
    QIcon icon(render(color.isValid() ? color : colors().text));
    QColor disabled = colors().textMuted;
    disabled.setAlpha(120);
    icon.addPixmap(render(disabled), QIcon::Disabled);
    return icon;
}

}  // namespace daq_studio
