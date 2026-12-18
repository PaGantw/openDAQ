#include "ui/learn_panel.h"

#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QScrollBar>
#include <QSplitter>
#include <QStandardPaths>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextTable>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "ui/code_highlighter.h"
#include "ui/theme.h"

namespace daq_studio
{

namespace
{

QPlainTextEdit* createCodeView(QWidget* parent)
{
    auto* view = new QPlainTextEdit(parent);
    view->setProperty("code", true);
    view->setReadOnly(true);
    view->setLineWrapMode(QPlainTextEdit::NoWrap);
    view->setFont(Theme::monospace(10));
    return view;
}

QPushButton* createCopyButton(QPlainTextEdit* view, QWidget* parent)
{
    auto* button = new QPushButton(Theme::icon(QStringLiteral("copy")), QObject::tr("複製"), parent);
    QObject::connect(&Theme::instance(), &Theme::changed, button, [button] { button->setIcon(Theme::icon(QStringLiteral("copy"))); });
    QObject::connect(button, &QPushButton::clicked, button,
                     [view, button]
                     {
                         QApplication::clipboard()->setText(view->toPlainText());
                         button->setText(QObject::tr("已複製"));
                         QTimer::singleShot(1500, button, [button] { button->setText(QObject::tr("複製")); });
                     });
    return button;
}

QString exampleProgram(const QString& name)
{
#ifdef Q_OS_WIN
    const QString file = QStringLiteral("example_%1.exe").arg(name);
#else
    const QString file = QStringLiteral("example_%1").arg(name);
#endif
    return QDir(QCoreApplication::applicationDirPath()).filePath(file);
}

}  // namespace

LearnPanel::LearnPanel(QWidget* parent)
    : QWidget(parent)
    , process_(new QProcess(this))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 10);

    auto* header = new QHBoxLayout();
    back_ = new QToolButton(this);
    back_->setArrowType(Qt::LeftArrow);
    back_->setAutoRaise(true);
    back_->setToolTip(tr("回到上一個主題"));
    back_->setEnabled(false);
    header->addWidget(back_);
    topics_ = new QComboBox(this);
    topics_->setAccessibleName(tr("說明主題"));
    topics_->setMaxVisibleItems(20);
    for (const auto& topic : LearnLibrary::instance().topics())
        topics_->addItem(topic.title, topic.id);
    header->addWidget(topics_, 1);
    layout->addLayout(header);

    tabs_ = new QTabWidget(this);
    tabs_->setDocumentMode(true);
    tabs_->tabBar()->setDrawBase(false);
    text_ = new QTextBrowser(tabs_);
    text_->setOpenLinks(false);
    tabs_->addTab(text_, tr("說明"));
    tabs_->addTab(createExampleTab(), tr("範例"));
    tabs_->addTab(createSourceTab(), tr("openDAQ Studio 的寫法"));
    layout->addWidget(tabs_, 1);

    connect(back_, &QToolButton::clicked, this, &LearnPanel::goBack);
    connect(topics_, &QComboBox::activated, this, [this] { showTopic(topics_->currentData().toString()); });
    connect(text_, &QTextBrowser::anchorClicked, this,
            [this](const QUrl& url)
            {
                if (url.scheme() == QLatin1String("topic"))
                    showTopic(url.path());
            });
    connect(&Theme::instance(), &Theme::changed, this,
            [this]
            {
                updateMarkdown();
                updateRunButton();
            });

    process_->setProcessChannelMode(QProcess::MergedChannels);
    connect(process_, &QProcess::readyRead, this, [this] { appendOutput(QString::fromUtf8(process_->readAll())); });
    connect(process_, &QProcess::stateChanged, this, &LearnPanel::updateRunButton);
    connect(process_, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error)
            {
                if (error == QProcess::FailedToStart)
                    fail(tr("無法執行：%1\n").arg(process_->errorString()));
            });
    connect(process_, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus status)
            {
                appendOutput(QString::fromUtf8(process_->readAll()));
                if (stoppedByUser_)
                    appendOutput(tr("\n（已停止）\n"));
                else if (status == QProcess::CrashExit)
                    appendOutput(tr("\n（程式異常結束）\n"));
                else if (exitCode != 0 && output().contains(QLatin1String("No module named 'opendaq'")))
                    appendOutput(tr("\n這台電腦的 Python 還沒有安裝 openDAQ，請執行：pip install opendaq\n"));
                else
                    appendOutput(tr("\n（執行完成，結束代碼 %1）\n").arg(exitCode));
                Q_EMIT exampleFinished(status == QProcess::CrashExit ? -1 : exitCode);
            });

    showTopic(QStringLiteral("overview"));
}

LearnPanel::~LearnPanel()
{
    process_->disconnect(this);
    if (running())
    {
        process_->kill();
        process_->waitForFinished(2000);
    }
}

QWidget* LearnPanel::createExampleTab()
{
    auto* tab = new QWidget(this);
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(0, 8, 0, 0);

    auto* languages = new QHBoxLayout();
    cppButton_ = new QPushButton(QStringLiteral("C++"), tab);
    pythonButton_ = new QPushButton(QStringLiteral("Python"), tab);
    auto* group = new QButtonGroup(tab);
    for (auto* button : {cppButton_, pythonButton_})
    {
        button->setCheckable(true);
        group->addButton(button);
        languages->addWidget(button);
    }
    cppButton_->setChecked(true);
    languages->addStretch(1);
    layout->addLayout(languages);

    form_ = new QFormLayout();
    form_->setContentsMargins(0, 4, 0, 4);
    form_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    layout->addLayout(form_);

    auto* splitter = new QSplitter(Qt::Vertical, tab);
    auto* codeArea = new QWidget(splitter);
    auto* codeLayout = new QVBoxLayout(codeArea);
    codeLayout->setContentsMargins(0, 0, 0, 0);
    code_ = createCodeView(codeArea);
    codeHighlighter_ = new CodeHighlighter(code_->document());
    codeLayout->addWidget(code_, 1);

    auto* buttons = new QHBoxLayout();
    run_ = new QPushButton(codeArea);
    run_->setProperty("primary", true);
    auto* exportButton = new QPushButton(Theme::icon(QStringLiteral("save")), tr("匯出專案…"), codeArea);
    exportButton->setToolTip(tr("把範例存成可以自己編譯的專案（C++、Python 和 CMakeLists.txt）"));
    connect(&Theme::instance(), &Theme::changed, exportButton,
            [exportButton] { exportButton->setIcon(Theme::icon(QStringLiteral("save"))); });
    buttons->addWidget(run_);
    buttons->addWidget(createCopyButton(code_, codeArea));
    buttons->addWidget(exportButton);
    buttons->addStretch(1);
    codeLayout->addLayout(buttons);
    hint_ = new QLabel(codeArea);
    hint_->setWordWrap(true);
    hint_->setProperty("muted", true);
    codeLayout->addWidget(hint_);
    splitter->addWidget(codeArea);

    output_ = createCodeView(splitter);
    output_->setPlaceholderText(tr("按「執行」後，結果會顯示在這裡。"));
    output_->setMaximumBlockCount(5000);
    splitter->addWidget(output_);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    splitter->setChildrenCollapsible(false);
    layout->addWidget(splitter, 1);

    connect(cppButton_, &QPushButton::toggled, this, &LearnPanel::updateCode);
    connect(exportButton, &QPushButton::clicked, this, &LearnPanel::exportExample);
    connect(run_, &QPushButton::clicked, this,
            [this]
            {
                if (running())
                {
                    stoppedByUser_ = true;
                    process_->kill();
                }
                else
                    runExample();
            });
    return tab;
}

QWidget* LearnPanel::createSourceTab()
{
    auto* tab = new QWidget(this);
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(0, 8, 0, 0);
    sources_ = new QComboBox(tab);
    sources_->setAccessibleName(tr("程式片段"));
    layout->addWidget(sources_);
    sourceFile_ = new QLabel(tab);
    sourceFile_->setProperty("muted", true);
    sourceFile_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    sourceFile_->setWordWrap(true);
    layout->addWidget(sourceFile_);
    source_ = createCodeView(tab);
    new CodeHighlighter(source_->document());
    layout->addWidget(source_, 1);
    auto* buttons = new QHBoxLayout();
    buttons->addWidget(createCopyButton(source_, tab));
    buttons->addStretch(1);
    layout->addLayout(buttons);
    connect(sources_, &QComboBox::currentIndexChanged, this, &LearnPanel::updateSource);
    return tab;
}

void LearnPanel::showTopic(const QString& id, const LearnValues& values)
{
    const auto topic = LearnLibrary::instance().topic(id);
    if (!topic.valid())
        return;
    if (topic_.valid() && topic_.id != id)
        history_ << topic_.id;
    back_->setEnabled(!history_.isEmpty());
    topic_ = topic;
    values_ = values;
    topics_->setCurrentIndex(topics_->findData(id));

    updateMarkdown();
    text_->verticalScrollBar()->setValue(0);
    rebuildParameters();
    if (!running())
        output_->clear();
    updateCode();

    {
        const QSignalBlocker blocker(sources_);
        sources_->clear();
        for (const auto& source : topic_.sources)
            sources_->addItem(source.label);
    }
    updateSource();
    tabs_->setTabVisible(Example, !topic_.example.isEmpty());
    tabs_->setTabVisible(Source, !topic_.sources.isEmpty());
}

void LearnPanel::goBack()
{
    if (history_.isEmpty())
        return;
    const QString id = history_.takeLast();
    topic_ = {};  // do not add the current topic to the history
    showTopic(id);
}

void LearnPanel::updateMarkdown()
{
    QString markdown = QStringLiteral("# %1\n\n").arg(topic_.title) + topic_.markdown;
    if (!topic_.related.isEmpty())
    {
        markdown += tr("\n\n## 相關主題\n\n");
        for (const auto& id : topic_.related)
            markdown += QStringLiteral("- [%1](topic:%2)\n").arg(LearnLibrary::instance().topic(id).title, id);
    }
    text_->document()->setDocumentMargin(12);
    text_->setMarkdown(markdown);

    // Markdown import has no styles for code and tables
    const auto& colors = Theme::colors();
    auto* document = text_->document();
    for (auto block = document->begin(); block.isValid(); block = block.next())
    {
        const bool codeBlock = block.blockFormat().hasProperty(QTextFormat::BlockCodeFence);
        const int heading = block.blockFormat().headingLevel();
        QVector<QPair<int, int>> codeRanges;
        for (auto it = block.begin(); !it.atEnd(); ++it)
        {
            const auto fragment = it.fragment();
            if (codeBlock || fragment.charFormat().fontFixedPitch())
                codeRanges.push_back({fragment.position(), fragment.length()});
        }

        QTextCursor cursor(block);
        QTextBlockFormat format = block.blockFormat();
        if (codeBlock)
            format.setBackground(colors.raised);
        else
            format.setLineHeight(135, QTextBlockFormat::ProportionalHeight);
        if (heading > 0)
        {
            format.setTopMargin(heading == 1 ? 4 : 16);
            format.setBottomMargin(6);
        }
        cursor.setBlockFormat(format);
        for (const auto& range : codeRanges)
        {
            cursor.setPosition(range.first);
            cursor.setPosition(range.first + range.second, QTextCursor::KeepAnchor);
            QTextCharFormat code;
            code.setFontFamilies(Theme::monospace().families());
            code.setFontPointSize(9.5);
            code.setBackground(colors.raised);
            cursor.mergeCharFormat(code);
        }
    }
    for (auto* frame : document->rootFrame()->childFrames())
    {
        if (auto* table = qobject_cast<QTextTable*>(frame))
        {
            auto format = table->format();
            format.setCellPadding(6);
            format.setCellSpacing(0);
            format.setBorderCollapse(true);
            format.setBorder(1);
            format.setBorderBrush(colors.border);
            format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
            table->setFormat(format);
        }
    }
}

void LearnPanel::rebuildParameters()
{
    while (form_->rowCount() > 0)
        form_->removeRow(0);
    for (const auto& parameter : topic_.parameters)
    {
        const QString name = parameter.name;
        const QString value = values_.value(name, parameter.defaultValue);
        values_[name] = value;
        const auto changed = [this, name](const QString& text)
        {
            values_[name] = text.trimmed();
            updateCode();
        };
        QWidget* field = nullptr;
        if (name == QLatin1String("connection"))
        {
            auto* combo = new QComboBox(this);
            combo->setEditable(true);
            combo->setInsertPolicy(QComboBox::NoInsert);
            QStringList choices{QStringLiteral("daqref://device0"), QStringLiteral("daqref://device1")};
            if (connections_)
                choices << connections_();
            choices << value;
            choices.removeDuplicates();
            combo->addItems(choices);
            combo->setCurrentText(value);
            connect(combo, &QComboBox::currentTextChanged, this, changed);
            field = combo;
        }
        else
        {
            auto* edit = new QLineEdit(value, this);
            connect(edit, &QLineEdit::textChanged, this, changed);
            field = edit;
        }
        field->setObjectName(QStringLiteral("parameter_") + name);
        field->setAccessibleName(parameter.label);
        form_->addRow(parameter.label, field);
    }
}

void LearnPanel::setParameter(const QString& name, const QString& value)
{
    const QString objectName = QStringLiteral("parameter_") + name;
    if (auto* edit = findChild<QLineEdit*>(objectName))
        edit->setText(value);
    else if (auto* combo = findChild<QComboBox*>(objectName))
        combo->setCurrentText(value);
}

void LearnPanel::updateCode()
{
    const bool python = pythonButton_->isChecked();
    codeHighlighter_->setLanguage(python ? CodeHighlighter::Language::Python : CodeHighlighter::Language::Cpp);
    const int scroll = code_->verticalScrollBar()->value();
    code_->setPlainText(python ? LearnLibrary::pythonExample(topic_, values_) : LearnLibrary::cppExample(topic_, values_));
    code_->verticalScrollBar()->setValue(scroll);
    updateRunButton();
}

void LearnPanel::updateSource()
{
    const int index = sources_->currentIndex();
    if (index < 0 || index >= topic_.sources.size())
    {
        source_->clear();
        sourceFile_->clear();
        return;
    }
    const auto& source = topic_.sources[index];
    sourceFile_->setText(source.file.startsWith(QLatin1String("src/")) ? QStringLiteral("apps/daq_studio/") + source.file : source.file);
    source_->setPlainText(LearnLibrary::sourceCode(source));
}

void LearnPanel::updateRunButton()
{
    const bool isRunning = running();
    run_->setText(isRunning ? tr("停止") : tr("執行"));
    run_->setIcon(Theme::icon(isRunning ? QStringLiteral("stop") : QStringLiteral("play"), Theme::colors().onAccent));

    // The HBK BMX60 and similar devices serve one streaming client only, and that is this program right now
    const QString connection = values_.value(QStringLiteral("connection"));
    const bool busy = connection.startsWith(QLatin1String("daq.lt://")) && connections_ && connections_().contains(connection);
    hint_->setVisible(busy);
    if (busy)
        hint_->setText(tr("openDAQ Studio 正連著這台裝置。如果它同時只允許一個連線（例如 BMX60），請先在裝置清單移除它，再執行範例。"));
}

bool LearnPanel::running() const
{
    return process_->state() != QProcess::NotRunning;
}

QString LearnPanel::output() const
{
    return output_->toPlainText();
}

QString LearnPanel::code() const
{
    return code_->toPlainText();
}

void LearnPanel::setPython(bool python)
{
    (python ? pythonButton_ : cppButton_)->setChecked(true);
}

void LearnPanel::showTab(Tab tab)
{
    tabs_->setCurrentIndex(tab);
}

void LearnPanel::appendOutput(const QString& text)
{
    QTextCursor cursor(output_->document());
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(text);
    output_->verticalScrollBar()->setValue(output_->verticalScrollBar()->maximum());
}

void LearnPanel::fail(const QString& text)
{
    appendOutput(text);
    Q_EMIT exampleFinished(-1);
}

void LearnPanel::runExample()
{
    if (running() || topic_.example.isEmpty())
        return;
    output_->clear();
    stoppedByUser_ = false;

    auto environment = QProcessEnvironment::systemEnvironment();
    QString program;
    QStringList arguments = LearnLibrary::arguments(topic_, values_);
    if (cppButton_->isChecked())
    {
        program = exampleProgram(topic_.example);
        if (!QFileInfo::exists(program))
            return fail(tr("找不到範例程式：%1\n請重新編譯整個專案。\n").arg(QDir::toNativeSeparators(program)));
        environment.insert(QStringLiteral("OPENDAQ_MODULES_PATH"), QCoreApplication::applicationDirPath());
    }
    else
    {
#ifdef Q_OS_WIN
        program = QStandardPaths::findExecutable(QStringLiteral("python"));
#else
        program = QStandardPaths::findExecutable(QStringLiteral("python3"));
#endif
        if (program.isEmpty())
            return fail(tr("這台電腦找不到 Python。安裝 Python 後，再執行：pip install opendaq\n"));
        if (!scriptFolder_)
            scriptFolder_ = std::make_unique<QTemporaryDir>();
        const QString script = scriptFolder_->filePath(QStringLiteral("example.py"));
        QFile file(script);
        if (!file.open(QIODevice::WriteOnly) || file.write(LearnLibrary::pythonExample(topic_, values_).toUtf8()) < 0)
            return fail(tr("無法建立暫存檔：%1\n").arg(file.errorString()));
        file.close();
        arguments.prepend(script);
        environment.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
        environment.insert(QStringLiteral("PYTHONUNBUFFERED"), QStringLiteral("1"));
    }
    process_->setProcessEnvironment(environment);
    process_->setWorkingDirectory(QDir::tempPath());  // openDAQ writes its log file to the working directory
    process_->start(program, arguments, QIODevice::ReadOnly);
}

void LearnPanel::exportExample()
{
    const QString parent = QFileDialog::getExistingDirectory(this, tr("選擇要放專案的資料夾"),
                                                             QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    if (parent.isEmpty())
        return;
    const QString folder = QDir(parent).filePath(QStringLiteral("opendaq_") + topic_.example);
    const QString error = LearnLibrary::exportProject(topic_, values_, folder);
    if (error.isEmpty())
        QMessageBox::information(this, tr("已匯出"), tr("專案已存到：\n%1\n\n編譯方法寫在 README.md。").arg(QDir::toNativeSeparators(folder)));
    else
        QMessageBox::warning(this, tr("無法匯出"), error);
}

}  // namespace daq_studio
