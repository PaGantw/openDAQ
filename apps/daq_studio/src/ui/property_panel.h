#pragma once

#include <QPair>
#include <QString>
#include <QVector>
#include <QWidget>

class QLabel;
class QTableWidget;

namespace daq_studio
{

class DaqSession;
struct PropertyInfo;

// Information about the component selected in the device tree, and its openDAQ properties. The editors are
// created from the property descriptions, so every device shows its own settings without special code.
class PropertyPanel : public QWidget
{
    Q_OBJECT

public:
    using Info = QVector<QPair<QString, QString>>;

    explicit PropertyPanel(QWidget* parent = nullptr);
    void setSession(DaqSession* session) { session_ = session; }

    void showComponent(const QString& globalId, const Info& info);
    void clear();

    // Name and current value of the property under the mouse; empty name when there is none.
    QPair<QString, QString> propertyAt(const QPoint& pos) const;
    QString componentId() const { return globalId_; }

Q_SIGNALS:
    void message(const QString& text);

private:
    void rebuild();
    QWidget* createEditor(const PropertyInfo& property);
    void apply(const QString& name, const QVariant& value);

    DaqSession* session_ = nullptr;
    QString globalId_;
    Info info_;
    QTableWidget* table_ = nullptr;
    QLabel* hint_ = nullptr;
};

}  // namespace daq_studio
