#include "ui/math_dialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "core/channel_registry.h"
#include "core/math_engine.h"

namespace daq_studio
{

MathDialog::MathDialog(ChannelRegistry& registry, QWidget* parent)
    : QDialog(parent)
    , registry_(registry)
{
    setWindowTitle(tr("新增數學通道"));
    setMinimumWidth(460);
    auto* form = new QFormLayout(this);

    name_ = new QLineEdit(tr("數學通道"), this);
    unit_ = new QLineEdit(this);
    unit_->setPlaceholderText(tr("例如 W、Nm"));
    form->addRow(tr("名稱"), name_);
    form->addRow(tr("單位"), unit_);

    inputs_ = new QListWidget(this);
    inputs_->setMaximumHeight(120);
    for (const auto& c : registry_.channels())
    {
        auto* item = new QListWidgetItem(c->name + (c->unit.isEmpty() ? QString() : QStringLiteral(" [%1]").arg(c->unit)), inputs_);
        item->setData(Qt::UserRole, c->id);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
    }
    form->addRow(tr("輸入通道\n（依勾選順序\n對應 a、b、c…）"), inputs_);

    expression_ = new QLineEdit(QStringLiteral("a"), this);
    expression_->setPlaceholderText(tr("例如 a * 2 + b，可用 sin cos sqrt abs min max pow ln…"));
    form->addRow(tr("公式"), expression_);

    filter_ = new QComboBox(this);
    filter_->addItem(tr("不濾波"), QString());
    filter_->addItem(tr("低通 (Butterworth)"), QStringLiteral("lowpass"));
    filter_->addItem(tr("高通 (Butterworth)"), QStringLiteral("highpass"));
    filter_->addItem(tr("帶通 (Butterworth)"), QStringLiteral("bandpass"));
    filter_->addItem(tr("移動平均"), QStringLiteral("movavg"));
    filter_->addItem(tr("積分"), QStringLiteral("integral"));
    filter_->addItem(tr("微分"), QStringLiteral("derivative"));
    form->addRow(tr("濾波／運算"), filter_);

    cutoff_ = new QDoubleSpinBox(this);
    cutoff2_ = new QDoubleSpinBox(this);
    for (auto* s : {cutoff_, cutoff2_})
    {
        s->setRange(0.001, 1e6);
        s->setDecimals(3);
        s->setSuffix(tr(" Hz"));
    }
    cutoff_->setValue(100.0);
    cutoff2_->setValue(200.0);
    order_ = new QSpinBox(this);
    order_->setRange(2, 8);
    order_->setSingleStep(2);
    order_->setValue(4);
    window_ = new QSpinBox(this);
    window_->setRange(1, 1000000);
    window_->setValue(10);
    window_->setSuffix(tr(" 點"));
    form->addRow(tr("截止頻率（帶通為下限）"), cutoff_);
    form->addRow(tr("帶通上限頻率"), cutoff2_);
    form->addRow(tr("階數"), order_);
    form->addRow(tr("移動平均長度"), window_);

    message_ = new QLabel(this);
    message_->setWordWrap(true);
    form->addRow(message_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    ok_ = buttons->button(QDialogButtonBox::Ok);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    connect(expression_, &QLineEdit::textChanged, this, [this] { updateState(); });
    connect(filter_, &QComboBox::currentIndexChanged, this, [this] { updateState(); });
    connect(inputs_, &QListWidget::itemChanged, this, [this] { updateState(); });
    updateState();
}

namespace
{
// Inputs in list order: the first checked channel is variable a, the next b, and so on.
QStringList checkedInputs(const QListWidget* list)
{
    QStringList ids;
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->checkState() == Qt::Checked)
            ids << list->item(i)->data(Qt::UserRole).toString();
    return ids;
}
}  // namespace

void MathDialog::updateState()
{
    const QString type = filter_->currentData().toString();
    cutoff_->setEnabled(type == QLatin1String("lowpass") || type == QLatin1String("highpass") || type == QLatin1String("bandpass"));
    cutoff2_->setEnabled(type == QLatin1String("bandpass"));
    order_->setEnabled(cutoff_->isEnabled());
    window_->setEnabled(type == QLatin1String("movavg"));

    Channel probe;
    probe.mathInputs = checkedInputs(inputs_);
    probe.mathExpression = expression_->text();
    const QString error = MathEngine::validate(probe);
    QStringList letters;
    for (int i = 0; i < probe.mathInputs.size(); ++i)
    {
        const auto c = registry_.find(probe.mathInputs[i]);
        letters << QStringLiteral("%1 = %2").arg(QChar('a' + i), c ? c->name : probe.mathInputs[i]);
    }
    if (error.isEmpty())
        message_->setText(letters.join(QStringLiteral("，")));
    else
        message_->setText(QStringLiteral("<span style='color:#d33'>%1</span>").arg(error.toHtmlEscaped()));
    ok_->setEnabled(error.isEmpty());
}

void MathDialog::accept()
{
    const auto channel = registry_.addMathChannel(name_->text().trimmed().isEmpty() ? tr("數學通道") : name_->text().trimmed());
    channel->unit = unit_->text();
    channel->mathInputs = checkedInputs(inputs_);
    channel->mathExpression = expression_->text().trimmed().isEmpty() ? QStringLiteral("a") : expression_->text().trimmed();
    channel->mathFilterType = filter_->currentData().toString();
    channel->mathFilterCutoff = cutoff_->value();
    channel->mathFilterCutoff2 = cutoff2_->value();
    channel->mathFilterOrder = order_->value();
    channel->mathWindow = window_->value();
    if (const auto first = registry_.find(channel->mathInputs.value(0)))
        channel->sampleRate = first->sampleRate;
    registry_.notifyChanged();
    QDialog::accept();
}

}  // namespace daq_studio
