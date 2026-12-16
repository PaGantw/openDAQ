#pragma once

#include <QColor>
#include <QFont>
#include <QIcon>
#include <QObject>
#include <QString>

namespace daq_studio
{

// Colors, style sheet and icons of the application. Widgets that paint themselves read the colors with
// Theme::colors() and repaint when changed() is emitted.
class Theme : public QObject
{
    Q_OBJECT

public:
    struct Colors
    {
        QColor window;     // behind the cards
        QColor surface;    // cards, tables, inputs
        QColor raised;     // headers, hovered buttons
        QColor border;
        QColor grid;       // plot grid
        QColor text;
        QColor textMuted;
        QColor accent;
        QColor onAccent;
        QColor selected;   // background of selected rows
        QColor good;
        QColor warning;
        QColor danger;
        bool dark = false;
    };

    static Theme& instance();
    static const Colors& colors() { return instance().colors_; }

    void apply(bool dark);  // sets palette, style sheet and font of the application
    bool dark() const { return colors_.dark; }

    static QFont monospace(int pointSize = 10);
    // Line icons drawn in the theme color. Unknown names give an empty icon.
    static QIcon icon(const QString& name, const QColor& color = {});

Q_SIGNALS:
    void changed();

private:
    Theme() = default;
    Colors colors_;
};

}  // namespace daq_studio
