#include "learn/learn_library.h"
#include <QObject>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

namespace daq_studio
{

namespace
{

QString readText(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    auto text = QString::fromUtf8(file.readAll());
    text.remove(QLatin1Char('\r'));
    return text;
}

LearnTopic parseTopic(const QString& id, const QString& text)
{
    LearnTopic topic;
    const auto separator = text.indexOf(QLatin1String("\n---\n"));
    if (separator < 0)
        return topic;
    topic.id = id;
    topic.markdown = text.mid(separator + 5).trimmed();
    for (const auto& line : text.left(separator).split(QLatin1Char('\n')))
    {
        const auto colon = line.indexOf(QLatin1Char(':'));
        if (colon < 0)
            continue;
        const QString key = line.left(colon).trimmed();
        const QString value = line.mid(colon + 1).trimmed();
        QStringList fields = value.split(QLatin1Char('|'));
        for (auto& field : fields)
            field = field.trimmed();

        if (key == QLatin1String("title"))
            topic.title = value;
        else if (key == QLatin1String("order"))
            topic.order = value.toInt();
        else if (key == QLatin1String("example"))
            topic.example = value;
        else if (key == QLatin1String("param"))
            topic.parameters.push_back({fields.value(0), fields.value(1), fields.value(2)});
        else if (key == QLatin1String("source"))
            topic.sources.push_back({fields[0].section(QLatin1Char('#'), 0, 0), fields[0].section(QLatin1Char('#'), 1), fields.value(1)});
        else if (key == QLatin1String("related"))
        {
            for (const auto& other : value.split(QLatin1Char(',')))
                topic.related << other.trimmed();
        }
    }
    return topic;
}

// Removes the indentation that all lines have in common.
QString unindent(QStringList lines)
{
    qsizetype common = -1;
    for (const auto& line : lines)
    {
        if (line.trimmed().isEmpty())
            continue;
        qsizetype spaces = 0;
        while (spaces < line.size() && line[spaces] == QLatin1Char(' '))
            ++spaces;
        common = common < 0 ? spaces : std::min(common, spaces);
    }
    for (auto& line : lines)
        line = line.mid(std::max<qsizetype>(common, 0));
    while (!lines.isEmpty() && lines.last().trimmed().isEmpty())
        lines.removeLast();
    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

QString escaped(QString text)
{
    return text.replace(QLatin1Char('\\'), QLatin1String("\\\\")).replace(QLatin1Char('"'), QLatin1String("\\\""));
}

}  // namespace

const LearnLibrary& LearnLibrary::instance()
{
    static const LearnLibrary library;
    return library;
}

LearnLibrary::LearnLibrary()
{
    const QDir dir(QStringLiteral(":/learn/topics"));
    for (const auto& file : dir.entryInfoList({QStringLiteral("*.md")}, QDir::Files))
    {
        const auto topic = parseTopic(file.completeBaseName(), readText(file.filePath()));
        if (topic.valid())
            topics_.push_back(topic);
    }
    std::sort(topics_.begin(), topics_.end(), [](const LearnTopic& a, const LearnTopic& b) { return a.order < b.order; });
}

LearnTopic LearnLibrary::topic(const QString& id) const
{
    for (const auto& topic : topics_)
        if (topic.id == id)
            return topic;
    return {};
}

QString LearnLibrary::applyParameters(const QString& code, const LearnTopic& topic, const LearnValues& values)
{
    // C++:    const double x = argc > 2 ? std::stod(argv[2]) : 2;  // @param name
    // Python: x = float(sys.argv[2]) if len(sys.argv) > 2 else 2  # @param name
    static const QRegularExpression cpp(QStringLiteral(R"(^(.* : )(.*)(;)\s*// @param (\w+)$)"));
    static const QRegularExpression python(QStringLiteral(R"(^(.* else )(.*)()\s*# @param (\w+)$)"));
    QStringList lines = code.split(QLatin1Char('\n'));
    for (auto& line : lines)
    {
        auto match = cpp.match(line);
        if (!match.hasMatch())
            match = python.match(line);
        if (!match.hasMatch())
            continue;
        QString literal = match.captured(2).trimmed();
        const QString name = match.captured(4);
        for (const auto& parameter : topic.parameters)
        {
            if (parameter.name != name)
                continue;
            const QString value = values.value(name, parameter.defaultValue);
            if (literal.startsWith(QLatin1Char('"')))
                literal = QLatin1Char('"') + escaped(value) + QLatin1Char('"');
            else
            {
                bool number = false;
                value.toDouble(&number);
                if (number)  // anything else would not compile
                    literal = value;
            }
        }
        line = match.captured(1) + literal + match.captured(3);
    }
    return lines.join(QLatin1Char('\n'));
}

QString LearnLibrary::cppExample(const LearnTopic& topic, const LearnValues& values)
{
    if (topic.example.isEmpty())
        return {};
    return applyParameters(readText(QStringLiteral(":/learn/examples/cpp/%1.cpp").arg(topic.example)), topic, values);
}

QString LearnLibrary::pythonExample(const LearnTopic& topic, const LearnValues& values)
{
    if (topic.example.isEmpty())
        return {};
    return applyParameters(readText(QStringLiteral(":/learn/examples/python/%1.py").arg(topic.example)), topic, values);
}

QStringList LearnLibrary::arguments(const LearnTopic& topic, const LearnValues& values)
{
    QStringList result;
    for (const auto& parameter : topic.parameters)
        result << values.value(parameter.name, parameter.defaultValue);
    return result;
}

QString LearnLibrary::sourceCode(const LearnSource& source)
{
    const QString text = readText(QStringLiteral(":/learn/source/") + source.file);
    if (text.isEmpty() || source.fragment.isEmpty())
        return text;
    const QStringList lines = text.split(QLatin1Char('\n'));
    QStringList region;

    if (source.fragment.contains(QLatin1String("::")))
    {
        // A function: from the line with "Class::function(" to the closing brace in the first column
        for (qsizetype i = 0; i < lines.size(); ++i)
        {
            if (!lines[i].contains(source.fragment + QLatin1Char('(')) || lines[i].startsWith(QLatin1Char(' ')))
                continue;
            for (; i < lines.size(); ++i)
            {
                region << lines[i];
                if (lines[i] == QLatin1String("}"))
                    return unindent(region);
            }
        }
        return {};
    }

    const QString begin = QStringLiteral("// [learn:%1]").arg(source.fragment);
    const QString end = QStringLiteral("// [/learn:%1]").arg(source.fragment);
    bool inside = false;
    for (const auto& line : lines)
    {
        const QString trimmed = line.trimmed();
        if (trimmed == begin)
        {
            if (!region.isEmpty())
                region << QString() << QStringLiteral("// ...") << QString();  // the region continues further down
            inside = true;
        }
        else if (trimmed == end)
            inside = false;
        else if (inside && !trimmed.startsWith(QLatin1String("// [learn:")) && !trimmed.startsWith(QLatin1String("// [/learn:")))
            region << line;  // markers of nested regions are left out
    }
    return region.isEmpty() ? QString() : unindent(region);
}

QString LearnLibrary::exportProject(const LearnTopic& topic, const LearnValues& values, const QString& folder)
{
    if (topic.example.isEmpty())
        return QObject::tr("這個主題沒有範例程式。");

    const QVector<QPair<QString, QString>> files = {
        {QStringLiteral("main.cpp"), cppExample(topic, values)},
        {QStringLiteral("main.py"), pythonExample(topic, values)},
        {QStringLiteral("CMakeLists.txt"), readText(QStringLiteral(":/learn/template/CMakeLists.txt"))},
        {QStringLiteral("utf8_console.cpp"), readText(QStringLiteral(":/learn/template/utf8_console.cpp"))},
        {QStringLiteral("README.md"), readText(QStringLiteral(":/learn/template/README.md")).arg(topic.title)},
    };

    const QDir dir(folder);
    if (!dir.mkpath(QStringLiteral(".")))
        return QObject::tr("無法建立資料夾：%1").arg(QDir::toNativeSeparators(folder));
    for (const auto& file : files)
        if (dir.exists(file.first))
            return QObject::tr("資料夾裡已經有 %1，請選擇其他資料夾。").arg(file.first);
    for (const auto& file : files)
    {
        QFile out(dir.filePath(file.first));
        if (!out.open(QIODevice::WriteOnly) || out.write(file.second.toUtf8()) < 0)
            return QObject::tr("無法寫入 %1：%2").arg(QDir::toNativeSeparators(out.fileName()), out.errorString());
    }
    return {};
}

}  // namespace daq_studio
