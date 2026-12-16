#include "ui/property_panel.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "core/daq_session.h"
#include "ui/theme.h"

namespace daq_studio
{

namespace
{

QString valueText(const PropertyInfo& property)
{
    return property.type == QLatin1String("float") ? QString::number(property.value.toDouble(), 'g', 10) : property.value.toString();
}

QString rangeText(const PropertyInfo& property)
{
    if (property.minValue.isValid() && property.maxValue.isValid())
        return QObject::tr("範圍 %1 到 %2").arg(property.minValue.toString(), property.maxValue.toString());
    if (property.minValue.isValid())
        return QObject::tr("最小 %1").arg(property.minValue.toString());
    if (property.maxValue.isValid())
        return QObject::tr("最大 %1").arg(property.maxValue.toString());
    return {};
}

}  // namespace

PropertyPanel::PropertyPanel(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    table_ = new QTableWidget(0, 2, this);
    table_->setHorizontalHeaderLabels({tr("屬性"), tr("值")});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->verticalHeader()->setDefaultSectionSize(30);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setShowGrid(false);
    layout->addWidget(table_, 1);
    hint_ = new QLabel(this);
    hint_->setWordWrap(true);
    hint_->setProperty("muted", true);
    hint_->setContentsMargins(10, 6, 10, 8);
    layout->addWidget(hint_);
    clear();
    connect(&Theme::instance(), &Theme::changed, this, &PropertyPanel::rebuild);
}

void PropertyPanel::clear()
{
    globalId_.clear();
    info_.clear();
    rebuild();
}

void PropertyPanel::showComponent(const QString& globalId, const Info& info)
{
    globalId_ = globalId;
    info_ = info;
    rebuild();
}

void PropertyPanel::rebuild()
{
    const auto properties = session_ && !globalId_.isEmpty() ? session_->properties(globalId_) : QVector<PropertyInfo>();

    table_->setRowCount(0);
    const auto addSection = [this](const QString& text)
    {
        const int row = table_->rowCount();
        table_->insertRow(row);
        auto* item = new QTableWidgetItem(text);
        QFont bold = font();
        bold.setBold(true);
        item->setFont(bold);
        item->setBackground(Theme::colors().raised);
        table_->setItem(row, 0, item);
        table_->setSpan(row, 0, 1, 2);
    };

    if (!properties.isEmpty())
        addSection(tr("可以調整的設定"));
    for (const auto& property : properties)
    {
        const int row = table_->rowCount();
        table_->insertRow(row);
        QStringList toolTip{property.description, rangeText(property)};
        toolTip.removeAll(QString());
        const QString label = property.unit.isEmpty() ? property.name : QStringLiteral("%1 [%2]").arg(property.name, property.unit);
        auto* name = new QTableWidgetItem(label);
        name->setToolTip(toolTip.join(QLatin1Char('\n')));
        name->setData(Qt::UserRole, property.name);
        name->setData(Qt::UserRole + 1, valueText(property));
        table_->setItem(row, 0, name);
        auto* editor = createEditor(property);
        editor->setObjectName(QStringLiteral("property_") + property.name);
        editor->setAccessibleName(property.name);
        editor->setToolTip(name->toolTip());
        table_->setCellWidget(row, 1, editor);
    }
    if (!info_.isEmpty())
        addSection(tr("基本資料"));
    for (const auto& line : info_)
    {
        if (line.second.isEmpty())
            continue;
        const int row = table_->rowCount();
        table_->insertRow(row);
        table_->setItem(row, 0, new QTableWidgetItem(line.first));
        auto* value = new QTableWidgetItem(line.second);
        value->setToolTip(line.second);
        table_->setItem(row, 1, value);
    }
    table_->resizeColumnToContents(0);
    table_->setColumnWidth(0, qBound(100, table_->columnWidth(0), 190));

    hint_->setVisible(properties.isEmpty());
    hint_->setText(globalId_.isEmpty() ? tr("在裝置清單選取一個項目，就會顯示它的設定。") : tr("這個項目沒有可以調整的設定。"));
}

QWidget* PropertyPanel::createEditor(const PropertyInfo& property)
{
    const QString name = property.name;
    if (property.type == QLatin1String("bool"))
    {
        auto* box = new QCheckBox(table_);
        box->setChecked(property.value.toBool());
        box->setEnabled(!property.readOnly);
        connect(box, &QCheckBox::toggled, this, [this, name](bool on) { apply(name, on); });
        return box;
    }
    if (property.type == QLatin1String("enum"))
    {
        auto* combo = new QComboBox(table_);
        for (int i = 0; i < property.choices.size(); ++i)
            combo->addItem(property.choices[i], property.choiceValues.value(i, i));
        combo->setCurrentIndex(combo->findData(property.value));
        combo->setEnabled(!property.readOnly);
        connect(combo, &QComboBox::activated, this, [this, combo, name] { apply(name, combo->currentData()); });
        return combo;
    }
    const bool editable = property.type == QLatin1String("int") || property.type == QLatin1String("float") || property.type == QLatin1String("string");
    if (property.readOnly || !editable)
    {
        auto* label = new QLabel(editable ? valueText(property) : tr("（進階類型）"), table_);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        label->setContentsMargins(4, 0, 0, 0);
        return label;
    }
    auto* edit = new QLineEdit(valueText(property), table_);
    const QString original = edit->text();
    const bool integer = property.type == QLatin1String("int");
    const bool number = integer || property.type == QLatin1String("float");
    connect(edit, &QLineEdit::editingFinished, this,
            [this, edit, name, original, integer, number]
            {
                const QString text = edit->text().trimmed();
                if (text == original)
                    return;
                bool ok = true;
                if (integer)
                    text.toLongLong(&ok);
                else if (number)
                    text.toDouble(&ok);
                if (!ok)
                {
                    edit->setText(original);
                    Q_EMIT message(tr("「%1」不是有效的數字，%2 維持 %3。").arg(text, name, original));
                    return;
                }
                apply(name, text);
            });
    return edit;
}

void PropertyPanel::apply(const QString& name, const QVariant& value)
{
    const QString error = session_ ? session_->setProperty(globalId_, name, value) : tr("尚未連線");
    if (error.isEmpty())
        Q_EMIT message(tr("%1 已改為 %2。").arg(name, value.toString()));
    else
        Q_EMIT message(tr("無法修改 %1：%2").arg(name, error));
    // The device may have limited the value, or shown and hidden other properties. Not right now: the editor
    // that called this function would be deleted.
    QTimer::singleShot(0, this, &PropertyPanel::rebuild);
}

QPair<QString, QString> PropertyPanel::propertyAt(const QPoint& pos) const
{
    const int row = table_->rowAt(table_->viewport()->mapFrom(this, pos).y());
    const auto* item = row >= 0 ? table_->item(row, 0) : nullptr;
    if (!item)
        return {};
    return {item->data(Qt::UserRole).toString(), item->data(Qt::UserRole + 1).toString()};
}

}  // namespace daq_studio
