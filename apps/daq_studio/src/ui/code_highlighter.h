#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

namespace daq_studio
{

// Syntax colors for C++ and Python in the current theme.
class CodeHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT

public:
    enum class Language
    {
        Cpp,
        Python
    };

    explicit CodeHighlighter(QTextDocument* document);
    void setLanguage(Language language);

protected:
    void highlightBlock(const QString& text) override;

private:
    void updateRules();

    struct Rule
    {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    QVector<Rule> rules_;
    QRegularExpression stringsAndComments_;
    QTextCharFormat stringFormat_;
    QTextCharFormat commentFormat_;
    Language language_ = Language::Cpp;
};

}  // namespace daq_studio
