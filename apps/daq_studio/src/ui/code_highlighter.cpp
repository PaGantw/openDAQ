#include "ui/code_highlighter.h"

#include "ui/theme.h"

namespace daq_studio
{

CodeHighlighter::CodeHighlighter(QTextDocument* document)
    : QSyntaxHighlighter(document)
{
    updateRules();
    connect(&Theme::instance(), &Theme::changed, this,
            [this]
            {
                updateRules();
                rehighlight();
            });
}

void CodeHighlighter::setLanguage(Language language)
{
    if (language == language_)
        return;
    language_ = language;
    updateRules();
    rehighlight();
}

void CodeHighlighter::updateRules()
{
    const bool dark = Theme::colors().dark;
    const auto format = [](const char* color, bool bold = false)
    {
        QTextCharFormat f;
        f.setForeground(QColor(QLatin1String(color)));
        if (bold)
            f.setFontWeight(QFont::DemiBold);
        return f;
    };
    const auto keyword = format(dark ? "#c99af5" : "#7a2fb5", true);
    const auto type = format(dark ? "#5fd0d0" : "#00696e", true);
    stringFormat_ = format(dark ? "#8fd19e" : "#1c6b3a");
    commentFormat_ = format(dark ? "#8b9aa9" : "#5f7080");

    rules_.clear();
    const auto add = [this](const char* pattern, const QTextCharFormat& f)
    { rules_.push_back({QRegularExpression(QString::fromLatin1(pattern)), f}); };

    add(R"re(\b\d[\d'.]*(?:[eE][-+]?\d+)?[fuUlL]*\b)re", format(dark ? "#e3b36b" : "#8a5200"));
    add(R"re(\b\w+(?=\())re", format(dark ? "#82b7ff" : "#0b5fa5"));
    if (language_ == Language::Cpp)
    {
        add(R"re((?<=daq::)\w+)re", type);
        add(R"re(\b(?:auto|bool|break|case|catch|char|class|const|constexpr|continue|default|delete|do|double|else|enum|false|float|for|if|int|int64_t|uint64_t|namespace|new|nullptr|override|private|protected|public|return|size_t|static|static_cast|struct|switch|this|throw|true|try|using|void|while)\b)re",
            keyword);
        add(R"re(^\s*#\s*\w+)re", keyword);
        stringsAndComments_.setPattern(QString::fromLatin1(R"re("(?:[^"\\]|\\.)*"|//.*$)re"));
    }
    else
    {
        add(R"re((?<=daq\.)\w+)re", type);
        add(R"re(\b(?:and|as|break|continue|def|elif|else|except|False|finally|for|from|if|import|in|is|lambda|None|not|or|pass|raise|return|True|try|while|with|yield)\b)re",
            keyword);
        stringsAndComments_.setPattern(QString::fromLatin1(R"re(""".*?"""|"(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*'|#.*$)re"));
    }
}

void CodeHighlighter::highlightBlock(const QString& text)
{
    for (const auto& rule : rules_)
    {
        auto it = rule.pattern.globalMatch(text);
        while (it.hasNext())
        {
            const auto match = it.next();
            setFormat(static_cast<int>(match.capturedStart()), static_cast<int>(match.capturedLength()), rule.format);
        }
    }
    // Strings and comments win over everything inside them
    auto it = stringsAndComments_.globalMatch(text);
    while (it.hasNext())
    {
        const auto match = it.next();
        const QChar first = text.at(match.capturedStart());
        const bool comment = first == QLatin1Char('/') || first == QLatin1Char('#');
        setFormat(static_cast<int>(match.capturedStart()), static_cast<int>(match.capturedLength()), comment ? commentFormat_ : stringFormat_);
    }
}

}  // namespace daq_studio
