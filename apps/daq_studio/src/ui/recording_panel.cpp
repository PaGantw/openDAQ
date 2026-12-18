#include "ui/recording_panel.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QStorageInfo>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include "core/acquisition_engine.h"
#include "core/channel_registry.h"
#include "core/hdf5_io.h"
#include "core/recorder.h"

namespace daq_studio
{

namespace
{
QString sizeText(qint64 bytes)
{
    if (bytes >= (1 << 20))
        return QStringLiteral("%1 MB").arg(static_cast<double>(bytes) / (1 << 20), 0, 'f', 1);
    return QStringLiteral("%1 KB").arg(static_cast<double>(bytes) / 1024.0, 0, 'f', 0);
}
}  // namespace

RecordingPanel::RecordingPanel(ChannelRegistry& registry, AcquisitionEngine& engine, Recorder& recorder, QWidget* parent)
    : QWidget(parent)
    , registry_(registry)
    , engine_(engine)
    , recorder_(recorder)
{
    auto* grid = new QGridLayout(this);
    int row = 0;

    folder_ = new QLineEdit(this);
    auto* browse = new QPushButton(tr("選擇…"), this);
    baseName_ = new QLineEdit(QStringLiteral("recording"), this);
    csv_ = new QCheckBox(tr("CSV"), this);
    tdms_ = new QCheckBox(tr("TDMS"), this);
    hdf5_ = new QCheckBox(tr("HDF5"), this);
    hdf5_->setToolTip(hdf5Supported() ? tr("HDF5（.h5），MATLAB 用 h5read、Python 用 h5py 讀取") : tr("這個版本未包含 HDF5 支援"));
    hdf5_->setEnabled(hdf5Supported());
    csv_->setChecked(true);
    duration_ = new QDoubleSpinBox(this);
    duration_->setRange(0.0, 1e7);
    duration_->setDecimals(1);
    duration_->setSuffix(tr(" 秒"));
    duration_->setSpecialValueText(tr("不限"));

    grid->addWidget(new QLabel(tr("資料夾"), this), row, 0);
    grid->addWidget(folder_, row, 1, 1, 3);
    grid->addWidget(browse, row, 4);
    ++row;
    grid->addWidget(new QLabel(tr("檔名"), this), row, 0);
    grid->addWidget(baseName_, row, 1);
    grid->addWidget(csv_, row, 2);
    grid->addWidget(tdms_, row, 3);
    grid->addWidget(hdf5_, row, 4);
    ++row;
    grid->addWidget(new QLabel(tr("錄製長度"), this), row, 0);
    grid->addWidget(duration_, row, 1);

    triggered_ = new QCheckBox(tr("觸發錄製"), this);
    triggerChannel_ = new QComboBox(this);
    level_ = new QDoubleSpinBox(this);
    level_->setRange(-1e9, 1e9);
    level_->setDecimals(4);
    edge_ = new QComboBox(this);
    edge_->addItem(tr("上升緣"), static_cast<int>(RecordSettings::Edge::Rising));
    edge_->addItem(tr("下降緣"), static_cast<int>(RecordSettings::Edge::Falling));
    edge_->addItem(tr("任一緣"), static_cast<int>(RecordSettings::Edge::Either));
    pre_ = new QDoubleSpinBox(this);
    post_ = new QDoubleSpinBox(this);
    for (auto* s : {pre_, post_})
    {
        s->setRange(0.0, 1e5);
        s->setDecimals(2);
        s->setSuffix(tr(" 秒"));
    }
    pre_->setValue(0.5);
    post_->setValue(2.0);
    ++row;
    grid->addWidget(triggered_, row, 0);
    grid->addWidget(triggerChannel_, row, 1);
    grid->addWidget(edge_, row, 2);
    grid->addWidget(level_, row, 3);
    ++row;
    grid->addWidget(new QLabel(tr("觸發前"), this), row, 0);
    grid->addWidget(pre_, row, 1);
    grid->addWidget(new QLabel(tr("觸發後"), this), row, 2);
    grid->addWidget(post_, row, 3);

    // long recordings and file contents (all optional, off or default-on as noted)
    splitSeconds_ = new QDoubleSpinBox(this);
    splitSeconds_->setRange(0.0, 1e7);
    splitSeconds_->setDecimals(0);
    splitSeconds_->setSuffix(tr(" 秒"));
    splitSeconds_->setSpecialValueText(tr("不分段"));
    splitSeconds_->setToolTip(tr("每隔這段時間就換一個新檔案（_part001、_part002…），長時間錄製時單一檔案不會太大"));
    splitMegabytes_ = new QDoubleSpinBox(this);
    splitMegabytes_->setRange(0.0, 1e6);
    splitMegabytes_->setDecimals(0);
    splitMegabytes_->setSuffix(tr(" MB"));
    splitMegabytes_->setSpecialValueText(tr("不分段"));
    splitMegabytes_->setToolTip(tr("檔案超過這個大小就換新檔案"));
    minFreeMegabytes_ = new QDoubleSpinBox(this);
    minFreeMegabytes_->setRange(0.0, 1e7);
    minFreeMegabytes_->setDecimals(0);
    minFreeMegabytes_->setSuffix(tr(" MB"));
    minFreeMegabytes_->setSpecialValueText(tr("不檢查"));
    minFreeMegabytes_->setToolTip(tr("硬碟剩餘空間低於這個值就自動停止錄製，避免寫滿硬碟"));
    writeInfo_ = new QCheckBox(tr("寫入測量資訊（設備、通道、縮放、Tare）"), this);
    writeInfo_->setChecked(true);
    writeInfo_->setToolTip(tr("另存 _info.json；HDF5 檔案內也會附上同樣的資訊"));
    freeSpace_ = new QLabel(this);
    ++row;
    grid->addWidget(new QLabel(tr("依時間分段"), this), row, 0);
    grid->addWidget(splitSeconds_, row, 1);
    grid->addWidget(new QLabel(tr("依大小分段"), this), row, 2);
    grid->addWidget(splitMegabytes_, row, 3);
    ++row;
    grid->addWidget(new QLabel(tr("剩餘空間下限"), this), row, 0);
    grid->addWidget(minFreeMegabytes_, row, 1);
    grid->addWidget(freeSpace_, row, 2, 1, 3);
    ++row;
    grid->addWidget(writeInfo_, row, 0, 1, 5);

    ++row;
    button_ = new QPushButton(tr("● 開始錄製"), this);
    status_ = new QLabel(tr("尚未錄製"), this);
    status_->setTextInteractionFlags(Qt::TextBrowserInteraction);
    status_->setWordWrap(true);
    grid->addWidget(button_, row, 0, 1, 2);
    grid->addWidget(status_, row, 2, 1, 3);
    grid->setRowStretch(row + 1, 1);
    grid->setColumnStretch(1, 1);

    connect(browse, &QPushButton::clicked, this, &RecordingPanel::chooseFolder);
    connect(button_, &QPushButton::clicked, this, &RecordingPanel::toggle);
    connect(triggered_, &QCheckBox::toggled, this, [this] { update(); });
    connect(&recorder_, &Recorder::stateChanged, this, [this] { update(); });
    connect(&recorder_, &Recorder::finished, this,
            [this](const QStringList& files)
            {
                lastFiles_ = files;
                saveSettings();
                Q_EMIT message(tr("錄製完成：%1").arg(files.join(QStringLiteral("；"))));
                update();
            });
    connect(&recorder_, &Recorder::errorOccurred, this, [this](const QString& e) { Q_EMIT message(tr("錄製錯誤：%1").arg(e)); });
    connect(&registry_, &ChannelRegistry::channelsChanged, this, [this] { refreshTriggerChannels(); });

    timer_ = new QTimer(this);
    connect(timer_, &QTimer::timeout, this, [this] { update(); });
    timer_->start(250);

    loadSettings();
    refreshTriggerChannels();
    update();
}

void RecordingPanel::loadSettings()
{
    const QSettings s;
    folder_->setText(s.value(QStringLiteral("recording/folder"),
                             QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath(QStringLiteral("openDAQ Studio")))
                         .toString());
    baseName_->setText(s.value(QStringLiteral("recording/name"), QStringLiteral("recording")).toString());
    csv_->setChecked(s.value(QStringLiteral("recording/csv"), true).toBool());
    tdms_->setChecked(s.value(QStringLiteral("recording/tdms"), false).toBool());
    hdf5_->setChecked(hdf5Supported() && s.value(QStringLiteral("recording/hdf5"), false).toBool());
    splitSeconds_->setValue(s.value(QStringLiteral("recording/splitSeconds"), 0.0).toDouble());
    splitMegabytes_->setValue(s.value(QStringLiteral("recording/splitMB"), 0.0).toDouble());
    minFreeMegabytes_->setValue(s.value(QStringLiteral("recording/minFreeMB"), 0.0).toDouble());
    writeInfo_->setChecked(s.value(QStringLiteral("recording/writeInfo"), true).toBool());
    duration_->setValue(s.value(QStringLiteral("recording/duration"), 0.0).toDouble());
    level_->setValue(s.value(QStringLiteral("recording/level"), 0.0).toDouble());
    pre_->setValue(s.value(QStringLiteral("recording/pre"), 0.5).toDouble());
    post_->setValue(s.value(QStringLiteral("recording/post"), 2.0).toDouble());
    edge_->setCurrentIndex(s.value(QStringLiteral("recording/edge"), 0).toInt());
}

void RecordingPanel::saveSettings() const
{
    QSettings s;
    s.setValue(QStringLiteral("recording/folder"), folder_->text());
    s.setValue(QStringLiteral("recording/name"), baseName_->text());
    s.setValue(QStringLiteral("recording/csv"), csv_->isChecked());
    s.setValue(QStringLiteral("recording/tdms"), tdms_->isChecked());
    s.setValue(QStringLiteral("recording/hdf5"), hdf5_->isChecked());
    s.setValue(QStringLiteral("recording/splitSeconds"), splitSeconds_->value());
    s.setValue(QStringLiteral("recording/splitMB"), splitMegabytes_->value());
    s.setValue(QStringLiteral("recording/minFreeMB"), minFreeMegabytes_->value());
    s.setValue(QStringLiteral("recording/writeInfo"), writeInfo_->isChecked());
    s.setValue(QStringLiteral("recording/duration"), duration_->value());
    s.setValue(QStringLiteral("recording/level"), level_->value());
    s.setValue(QStringLiteral("recording/pre"), pre_->value());
    s.setValue(QStringLiteral("recording/post"), post_->value());
    s.setValue(QStringLiteral("recording/edge"), edge_->currentIndex());
}

void RecordingPanel::refreshTriggerChannels()
{
    const QString current = triggerChannel_->currentData().toString();
    triggerChannel_->clear();
    for (const auto& c : registry_.enabledChannels())
        triggerChannel_->addItem(c->name, c->id);
    const int index = triggerChannel_->findData(current);
    if (index >= 0)
        triggerChannel_->setCurrentIndex(index);
}

void RecordingPanel::chooseFolder()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("選擇錄製資料夾"), folder_->text());
    if (!dir.isEmpty())
        folder_->setText(dir);
}

void RecordingPanel::toggle()
{
    if (recorder_.state() != Recorder::State::Idle)
    {
        recorder_.stop();
        return;
    }
    if (!engine_.running() && startAcquisition_)
        startAcquisition_();
    if (!engine_.running())
    {
        Q_EMIT message(tr("無法錄製：請先連線裝置並開始擷取。"));
        return;
    }
    RecordSettings s;
    s.folder = folder_->text();
    s.baseName = baseName_->text().trimmed().isEmpty() ? QStringLiteral("recording") : baseName_->text().trimmed();
    s.csv = csv_->isChecked();
    s.tdms = tdms_->isChecked();
    s.hdf5 = hdf5_->isChecked();
    s.splitSeconds = splitSeconds_->value();
    s.splitBytes = static_cast<qint64>(splitMegabytes_->value() * 1024.0 * 1024.0);
    s.minFreeBytes = static_cast<qint64>(minFreeMegabytes_->value() * 1024.0 * 1024.0);
    s.writeInfo = writeInfo_->isChecked();
    s.maxSeconds = duration_->value();
    s.triggered = triggered_->isChecked();
    s.triggerChannelId = triggerChannel_->currentData().toString();
    s.triggerLevel = level_->value();
    s.edge = static_cast<RecordSettings::Edge>(edge_->currentData().toInt());
    s.preSeconds = pre_->value();
    s.postSeconds = post_->value();
    saveSettings();
    const QString error = recorder_.start(registry_.enabledChannels(), s);
    if (!error.isEmpty())
    {
        Q_EMIT message(tr("無法開始錄製：%1").arg(error));
        return;
    }
    Q_EMIT message(s.triggered ? tr("等待觸發…") : tr("開始錄製到 %1").arg(s.folder));
}

QString RecordingPanel::folder() const
{
    return folder_->text();
}

QString RecordingPanel::startNow()
{
    if (recorder_.state() == Recorder::State::Idle)
        toggle();
    return recorder_.state() == Recorder::State::Idle ? tr("無法開始錄製（請確認已連線並開始擷取）") : QString();
}

void RecordingPanel::stopNow()
{
    if (recorder_.state() != Recorder::State::Idle)
        toggle();
}

void RecordingPanel::update()
{
    if (!freeSpaceClock_.isValid() || freeSpaceClock_.elapsed() > 2000)
    {
        freeSpaceClock_.restart();
        const QStorageInfo storage(folder_->text().isEmpty() ? QDir::homePath() : folder_->text());
        freeSpace_->setText(storage.isValid() ? tr("目前剩餘 %1 GB").arg(static_cast<double>(storage.bytesAvailable()) / 1073741824.0, 0, 'f', 1) : QString());
    }
    const auto state = recorder_.state();
    const bool idle = state == Recorder::State::Idle;
    for (QWidget* w : std::initializer_list<QWidget*>{folder_, baseName_, csv_, tdms_, hdf5_, splitSeconds_, splitMegabytes_, minFreeMegabytes_, writeInfo_, duration_, triggered_, triggerChannel_, level_, edge_, pre_, post_})
        w->setEnabled(idle);
    const bool trig = triggered_->isChecked();
    for (QWidget* w : std::initializer_list<QWidget*>{triggerChannel_, level_, edge_, pre_, post_})
        w->setEnabled(idle && trig);
    duration_->setEnabled(idle && !trig);
    button_->setText(idle ? (trig ? tr("● 等待觸發並錄製") : tr("● 開始錄製")) : tr("■ 停止錄製"));

    if (state == Recorder::State::Armed)
        status_->setText(tr("等待觸發…"));
    else if (state == Recorder::State::Recording)
        status_->setText(tr("錄製中 %1 秒，%2").arg(recorder_.recordedSeconds(), 0, 'f', 1).arg(sizeText(recorder_.bytesWritten())) +
                         (recorder_.missingSamples() > 0 ? tr("，缺漏 %1 筆").arg(recorder_.missingSamples()) : QString()));
    else if (!lastFiles_.isEmpty())
    {
        QStringList links;
        for (const auto& f : lastFiles_)
            links << QStringLiteral("<a href=\"%1\">%2</a>").arg(QUrl::fromLocalFile(QFileInfo(f).absolutePath()).toString(), QFileInfo(f).fileName().toHtmlEscaped());
        status_->setText(tr("上次錄製：") + links.join(QStringLiteral("、")) +
                         (recorder_.missingSamples() > 0 ? tr("（缺漏 %1 筆，檔案中留空）").arg(recorder_.missingSamples()) : QString()));
        status_->setOpenExternalLinks(true);
    }
    else
        status_->setText(tr("尚未錄製"));
}

}  // namespace daq_studio
